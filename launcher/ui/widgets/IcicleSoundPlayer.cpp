// SPDX-License-Identifier: GPL-3.0-only
#include "IcicleSoundPlayer.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QRandomGenerator>
#include <QtEndian>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#ifdef Q_OS_WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace {
std::vector<qint16> extractWavSamples(const QString& resourcePath)
{
    QFile f(resourcePath);
    if (!f.open(QIODevice::ReadOnly))
        return {};

    const QByteArray data = f.readAll();
    if (data.size() < 44 || data.left(4) != "RIFF")
        return {};

    int pos = 12;
    while (pos + 8 <= data.size()) {
        const QByteArray chunkId = data.mid(pos, 4);
        const quint32 chunkSize = qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(data.constData() + pos + 4));
        pos += 8;
        if (chunkId == "data" && pos + static_cast<int>(chunkSize) <= data.size()) {
            const int sampleCount = static_cast<int>(chunkSize / sizeof(qint16));
            std::vector<qint16> out(sampleCount);
            std::memcpy(out.data(), data.constData() + pos, sampleCount * sizeof(qint16));
            return out;
        }
        pos += static_cast<int>(chunkSize);
    }
    return {};
}
}  // namespace

struct IcicleSoundPlayer::Impl {
    std::vector<std::vector<qint16>> snapSounds;
    std::vector<std::vector<qint16>> shatterSounds;
    std::vector<std::vector<qint16>> candySnapSounds;
    std::vector<std::vector<qint16>> candyShatterSounds;
    std::vector<std::vector<qint16>> freezeSounds;
    bool loaded = false;

    struct ActiveVoice {
        const std::vector<qint16>* samples = nullptr;
        size_t cursor = 0;
    };

    std::mutex mutex;
    std::condition_variable cv;
    std::vector<ActiveVoice> voices;
    std::atomic<bool> stopping{ false };
    std::thread worker;
    QElapsedTimer rateTimer;
    qint64 lastSnapMs = -1000;
    qint64 lastShatterMs = -1000;
    qint64 lastFreezeMs = -1000;

    void ensureLoaded()
    {
        if (loaded)
            return;
        loaded = true;
        rateTimer.start();

        for (const QString& p : { QStringLiteral(":/sounds/icicle_snap_1.wav"), QStringLiteral(":/sounds/icicle_snap_2.wav") }) {
            auto s = extractWavSamples(p);
            if (!s.empty())
                snapSounds.push_back(std::move(s));
        }
        for (const QString& p : { QStringLiteral(":/sounds/icicle_shatter_1.wav"), QStringLiteral(":/sounds/icicle_shatter_2.wav") }) {
            auto s = extractWavSamples(p);
            if (!s.empty())
                shatterSounds.push_back(std::move(s));
        }
        if (auto s = extractWavSamples(QStringLiteral(":/sounds/candy_snap.wav")); !s.empty()) {
            candySnapSounds.push_back(std::move(s));
        }
        if (auto s = extractWavSamples(QStringLiteral(":/sounds/candy_shatter.wav")); !s.empty()) {
            candyShatterSounds.push_back(std::move(s));
        }
        if (auto s = extractWavSamples(QStringLiteral(":/sounds/freeze_crack.wav")); !s.empty()) {
            freezeSounds.push_back(std::move(s));
        }

#ifdef Q_OS_WIN32
        worker = std::thread([this]() { mixerLoop(); });
#endif
    }

    enum class SoundKind { Snap, Shatter, Freeze };

    void enqueue(const std::vector<qint16>* clip, SoundKind kind)
    {
        if (!clip || clip->empty())
            return;

        const qint64 now = rateTimer.elapsed();
        if (kind == SoundKind::Snap) {
            if (now - lastSnapMs < 22)
                return;
            lastSnapMs = now;
        } else if (kind == SoundKind::Shatter) {
            if (now - lastShatterMs < 28)
                return;
            lastShatterMs = now;
        } else {
            if (now - lastFreezeMs < 45)
                return;
            lastFreezeMs = now;
        }

        {
            std::lock_guard<std::mutex> lock(mutex);
            if (voices.size() >= 12) {
                voices.erase(voices.begin());
            }
            voices.push_back({ clip, 0 });
        }
        cv.notify_one();
    }

#ifdef Q_OS_WIN32
    void mixerLoop()
    {
        constexpr int kFramesPerBuf = 512;  // ~11.6ms at 44.1kHz
        constexpr int kNumBufs = 3;

        HWAVEOUT hOut = nullptr;
        WAVEFORMATEX wfx{};
        wfx.wFormatTag = WAVE_FORMAT_PCM;
        wfx.nChannels = 1;
        wfx.nSamplesPerSec = 44100;
        wfx.wBitsPerSample = 16;
        wfx.nBlockAlign = 2;
        wfx.nAvgBytesPerSec = 44100 * 2;

        HANDLE doneEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (waveOutOpen(&hOut, WAVE_MAPPER, &wfx, reinterpret_cast<DWORD_PTR>(doneEvent), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            if (doneEvent)
                CloseHandle(doneEvent);
            return;
        }

        std::vector<std::vector<qint16>> buffers(kNumBufs, std::vector<qint16>(kFramesPerBuf, 0));
        std::vector<WAVEHDR> headers(kNumBufs);
        for (int b = 0; b < kNumBufs; ++b) {
            headers[b] = WAVEHDR{};
            headers[b].lpData = reinterpret_cast<LPSTR>(buffers[b].data());
            headers[b].dwBufferLength = kFramesPerBuf * sizeof(qint16);
            headers[b].dwFlags = WHDR_DONE;
        }

        while (!stopping.load(std::memory_order_relaxed)) {
            {
                std::unique_lock<std::mutex> lock(mutex);
                cv.wait(lock, [this]() { return stopping.load(std::memory_order_relaxed) || !voices.empty(); });
                if (stopping.load(std::memory_order_relaxed))
                    break;
            }

            // Stream until all active voices finish
            while (!stopping.load(std::memory_order_relaxed)) {
                bool submittedAny = false;
                bool hasVoices = false;

                for (int b = 0; b < kNumBufs; ++b) {
                    if (headers[b].dwFlags & WHDR_PREPARED) {
                        if (!(headers[b].dwFlags & WHDR_DONE))
                            continue;
                        waveOutUnprepareHeader(hOut, &headers[b], sizeof(WAVEHDR));
                    }

                    std::vector<qint32> mix(kFramesPerBuf, 0);
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        hasVoices = !voices.empty();
                        if (!hasVoices)
                            break;

                        for (auto it = voices.begin(); it != voices.end();) {
                            const auto& s = *it->samples;
                            const size_t avail = s.size() - it->cursor;
                            const size_t n = std::min<size_t>(kFramesPerBuf, avail);
                            for (size_t i = 0; i < n; ++i) {
                                mix[i] += s[it->cursor + i];
                            }
                            it->cursor += n;
                            if (it->cursor >= s.size()) {
                                it = voices.erase(it);
                            } else {
                                ++it;
                            }
                        }
                    }

                    for (int i = 0; i < kFramesPerBuf; ++i) {
                        buffers[b][i] = static_cast<qint16>(std::clamp(mix[i], -32767, 32767));
                    }

                    headers[b] = WAVEHDR{};
                    headers[b].lpData = reinterpret_cast<LPSTR>(buffers[b].data());
                    headers[b].dwBufferLength = kFramesPerBuf * sizeof(qint16);
                    if (waveOutPrepareHeader(hOut, &headers[b], sizeof(WAVEHDR)) == MMSYSERR_NOERROR) {
                        waveOutWrite(hOut, &headers[b], sizeof(WAVEHDR));
                        submittedAny = true;
                    }
                }

                bool allDone = true;
                for (int b = 0; b < kNumBufs; ++b) {
                    if ((headers[b].dwFlags & WHDR_PREPARED) && !(headers[b].dwFlags & WHDR_DONE)) {
                        allDone = false;
                        break;
                    }
                }

                if (!hasVoices && allDone)
                    break;

                if (!submittedAny || !hasVoices) {
                    WaitForSingleObject(doneEvent, 15);
                }
            }
        }

        waveOutReset(hOut);
        for (int b = 0; b < kNumBufs; ++b) {
            if (headers[b].dwFlags & WHDR_PREPARED) {
                waveOutUnprepareHeader(hOut, &headers[b], sizeof(WAVEHDR));
            }
        }
        waveOutClose(hOut);
        if (doneEvent)
            CloseHandle(doneEvent);
    }
#endif

    ~Impl()
    {
        stopping.store(true, std::memory_order_relaxed);
        cv.notify_all();
        if (worker.joinable()) {
            worker.join();
        }
    }
};

IcicleSoundPlayer* IcicleSoundPlayer::instance()
{
    static IcicleSoundPlayer* s_inst = new IcicleSoundPlayer(qApp);
    return s_inst;
}

IcicleSoundPlayer::IcicleSoundPlayer(QObject* parent) : QObject(parent), m_impl(std::make_unique<Impl>()) {}

IcicleSoundPlayer::~IcicleSoundPlayer() = default;

void IcicleSoundPlayer::playSnap()
{
    m_impl->ensureLoaded();
    if (m_impl->snapSounds.empty())
        return;
    const size_t idx = QRandomGenerator::global()->bounded(static_cast<quint32>(m_impl->snapSounds.size()));
    m_impl->enqueue(&m_impl->snapSounds[idx], Impl::SoundKind::Snap);
}

void IcicleSoundPlayer::playShatter()
{
    m_impl->ensureLoaded();
    if (m_impl->shatterSounds.empty())
        return;
    const size_t idx = QRandomGenerator::global()->bounded(static_cast<quint32>(m_impl->shatterSounds.size()));
    m_impl->enqueue(&m_impl->shatterSounds[idx], Impl::SoundKind::Shatter);
}

void IcicleSoundPlayer::playCandySnap()
{
    m_impl->ensureLoaded();
    if (m_impl->candySnapSounds.empty()) {
        playSnap();
        return;
    }
    m_impl->enqueue(&m_impl->candySnapSounds[0], Impl::SoundKind::Snap);
}

void IcicleSoundPlayer::playCandyShatter()
{
    m_impl->ensureLoaded();
    if (m_impl->candyShatterSounds.empty()) {
        playShatter();
        return;
    }
    m_impl->enqueue(&m_impl->candyShatterSounds[0], Impl::SoundKind::Shatter);
}

void IcicleSoundPlayer::playFreeze()
{
    m_impl->ensureLoaded();
    if (m_impl->freezeSounds.empty()) {
        playSnap();
        return;
    }
    m_impl->enqueue(&m_impl->freezeSounds[0], Impl::SoundKind::Freeze);
}
