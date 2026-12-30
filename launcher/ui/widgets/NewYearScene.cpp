// SPDX-License-Identifier: GPL-3.0-only
#include "NewYearScene.h"
#include "IcicleSoundPlayer.h"

#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QtMath>
#include <algorithm>
#include <climits>

namespace {
constexpr qreal kTickSeconds = 0.016;
constexpr int kMaxShards = 160;
constexpr int kSnowColStep = 2;
constexpr int kIconSnowCols = 22;  // 22 * 2px = 44px across the 48px icon

QRect iconRectFromCard(const QRect& cardRect)
{
    constexpr int kIconSize = 48;
    const int left = cardRect.left() + (cardRect.width() - kIconSize) / 2;
    const int top = cardRect.top() + 3;
    return QRect(left, top, kIconSize, kIconSize);
}

QColor bulbPalette(int idx)
{
    static const QColor kColors[] = {
        QColor("#FF4D5E"),  // festive ruby
        QColor("#FFD166"),  // warm gold
        QColor("#6CE8FF"),  // ice cyan
        QColor("#5BE34B"),  // pine emerald
        QColor("#FF7AE6"),  // berry magenta
    };
    return kColors[idx % 5];
}
}  // namespace

NewYearScene::NewYearScene(QObject* parent) : QObject(parent)
{
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, &NewYearScene::tick);
    if (m_enabled) {
        m_timer.start();
    }
}

void NewYearScene::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    if (m_enabled) {
        m_timer.start();
    } else {
        m_timer.stop();
        m_shards.clear();
        m_falling.clear();
        m_popups.clear();
        m_impacts.clear();
        m_hoveredIcicle = -1;
    }
    emit requestRepaint();
}

void NewYearScene::setViewportSize(const QSize& size)
{
    if (size.width() <= 0 || size.height() <= 0)
        return;

    const bool widthChanged = (m_viewportSize.width() != size.width());
    m_viewportSize = size;

    if (widthChanged || m_icicles.isEmpty()) {
        rebuildLayout(size.width());
        rebuildEavesCache(size.width());
    }
    const int floorCols = qMax(1, (size.width() + kSnowColStep - 1) / kSnowColStep);
    if (m_floorSnow.size() != floorCols) {
        QVector<qreal> newFloor(floorCols, 0.0);
        const int copyN = qMin(m_floorSnow.size(), floorCols);
        for (int i = 0; i < copyN; ++i) {
            newFloor[i] = m_floorSnow[i];
        }
        m_floorSnow = std::move(newFloor);
    }
    ensureSnowflakes(size);
}

void NewYearScene::setInstanceTargets(const QVector<InstanceCardTarget>& targets)
{
    m_instanceTargets = targets;
    for (const auto& t : targets) {
        if (!m_instanceSnow.contains(t.id)) {
            m_instanceSnow.insert(t.id, QVector<qreal>(kIconSnowCols, 0.0));
        }
    }
}

void NewYearScene::rebuildEavesCache(int width)
{
    if (width <= 0) {
        m_eavesCache = QPixmap();
        return;
    }
    QPixmap cache(width, 20);
    cache.fill(Qt::transparent);

    QPainter painter(&cache);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Only the waving dark-green garland cord — completely transparent background
    // so icicles hang uninterrupted straight out from behind the top viewport edge.
    QPainterPath wire;
    for (int gx = 0; gx <= width; gx += 2) {
        const qreal gy = 7.0 + qSin(gx * 0.065) * 4.0;
        if (gx == 0) {
            wire.moveTo(gx, gy);
        } else {
            wire.lineTo(gx, gy);
        }
    }
    painter.setPen(QPen(QColor("#236B3B"), 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(wire);

    m_eavesCache = cache;
}

void NewYearScene::rebuildLayout(int width)
{
    QVector<Icicle> old = m_icicles;
    m_icicles.clear();
    m_bulbs.clear();

    if (width < 40)
        return;

    const int bulbStep = 34;
    int bulbIdx = 0;
    for (int bx = 16; bx < width - 16; bx += bulbStep) {
        const qreal wave = qSin(bx * 0.065);
        GarlandBulb bulb;
        bulb.x = bx;
        bulb.y = qRound(7.0 + wave * 4.0);
        bulb.color = bulbPalette(bulbIdx);
        bulb.phase = bulbIdx * 0.85;
        m_bulbs.append(bulb);
        bulbIdx++;
    }

    auto* rng = QRandomGenerator::global();
    int x = 18;
    int idx = 0;
    while (x < width - 18) {
        Icicle ic;
        ic.x = x;
        const int pattern = (idx * 37 + 11) % 10;
        if (pattern <= 2) {
            ic.baseWidthBlocks = 2;
            ic.lengthBlocks = 7 + (idx * 3) % 4;
        } else if (pattern <= 7) {
            ic.baseWidthBlocks = 3;
            ic.lengthBlocks = 9 + (idx * 5) % 5;
        } else {
            ic.baseWidthBlocks = 4;
            ic.lengthBlocks = 12 + (idx * 7) % 4;
        }
        ic.seed = idx * 131 + 17;
        ic.regrowDelay = 3.0 + rng->bounded(250) / 100.0;
        ic.isCandyCane = (rng->bounded(100) < 5);
        if (ic.isCandyCane) {
            ic.baseWidthBlocks = 5;
            ic.lengthBlocks = 9;
        }

        if (idx < old.size()) {
            ic.broken = old[idx].broken;
            ic.regrow = old[idx].regrow;
            ic.brokenElapsed = old[idx].brokenElapsed;
            ic.isCandyCane = old[idx].isCandyCane;
        }

        m_icicles.append(ic);
        const int spacing = 22 + ((idx * 19 + 7) % 14);
        x += spacing;
        idx++;
    }
}

int NewYearScene::spawnFlakeX(int width) const
{
    auto* rng = QRandomGenerator::global();
    const int w = qMax(1, width);
    // Non-uniform snowfall: 60% clustered around 2 wandering flurry bands, 40% anywhere
    if (rng->bounded(100) < 60) {
        const qreal band1 = w * (0.28 + 0.22 * qSin(m_time * 0.23));
        const qreal band2 = w * (0.72 + 0.22 * qCos(m_time * 0.19));
        const qreal center = (rng->bounded(2) == 0) ? band1 : band2;
        const int spread = qMax(24, w / 5);
        const int offset = rng->bounded(spread) + rng->bounded(spread) - spread;
        return std::clamp(qRound(center) + offset, 0, w - 1);
    }
    return rng->bounded(w);
}

void NewYearScene::ensureSnowflakes(const QSize& size)
{
    const int targetCount = std::clamp((size.width() * size.height()) / 12000, 42, 95);
    auto* rng = QRandomGenerator::global();

    while (m_snowflakes.size() < targetCount) {
        Snowflake f;
        f.x = spawnFlakeX(size.width());
        f.y = rng->bounded(qMax(1, size.height()));
        const int layer = rng->bounded(3);
        f.radius = (layer == 0) ? 1.1 : (layer == 1 ? 1.7 : 2.3);
        f.speedY = 18.0 + layer * 14.0 + rng->bounded(12);
        f.windBias = (rng->bounded(100) - 50) / 10.0;
        f.driftPhase = rng->bounded(628) / 100.0;
        f.driftAmp = 6.0 + layer * 5.0;
        f.alpha = 45 + layer * 28;
        f.softGlow = (layer == 2 && rng->bounded(3) == 0);
        m_snowflakes.append(f);
    }
    if (m_snowflakes.size() > targetCount) {
        m_snowflakes.resize(targetCount);
    }
}

QRect NewYearScene::Icicle::hitRect(int pixelSize, int) const
{
    const int anchorY = isCandyCane ? -3 : -2;
    const int fullH = lengthBlocks * pixelSize;
    const int drawY = broken ? (anchorY - qRound((1.0 - regrow) * (fullH + 4))) : anchorY;
    const int topY = qMax(0, drawY);
    const int bottomY = drawY + fullH;
    if (bottomY <= 0)
        return QRect();
    const int cols = isCandyCane ? 6 : baseWidthBlocks;
    const int w = cols * pixelSize + 10;
    return QRect(x - w / 2, topY, w, bottomY - topY + 2);
}

int NewYearScene::icicleAt(const QPoint& pos) const
{
    int bestIdx = -1;
    int bestDist = INT_MAX;
    for (int i = 0; i < m_icicles.size(); ++i) {
        const auto& ic = m_icicles[i];
        if (ic.broken && ic.regrow < 0.15)
            continue;
        QPoint testPos = pos;
        if (qAbs(ic.swayAngle) > 0.01) {
            const qreal rad = qDegreesToRadians(-ic.swayAngle);
            const qreal dx = pos.x() - ic.x;
            const qreal dy = pos.y() + 2;
            testPos.setX(qRound(ic.x + dx * qCos(rad) - dy * qSin(rad)));
            testPos.setY(qRound(-2 + dx * qSin(rad) + dy * qCos(rad)));
        }
        if (ic.hitRect(m_pixelSize, m_eavesBottomY).contains(testPos)) {
            const int dist = qAbs(testPos.x() - ic.x);
            if (dist < bestDist) {
                bestDist = dist;
                bestIdx = i;
            }
        }
    }
    return bestIdx;
}

void NewYearScene::breakIcicle(int index, qreal impactVx)
{
    if (index < 0 || index >= m_icicles.size())
        return;

    auto& ic = m_icicles[index];
    if (ic.broken && ic.regrow < 0.15)
        return;

    const qreal currentScale = ic.broken ? ic.regrow : 1.0;
    const int effLength = qMax(3, qRound(ic.lengthBlocks * currentScale));

    ic.broken = true;
    ic.regrow = 0.0;
    ic.brokenElapsed = 0.0;
    ic.hoverGlow = 0.0;
    ic.swayVel = 0.0;
    ic.swayAngle = 0.0;

    if (m_soundsEnabled) {
        if (ic.isCandyCane) {
            IcicleSoundPlayer::instance()->playCandySnap();
        } else {
            IcicleSoundPlayer::instance()->playSnap();
        }
    }

    auto* rng = QRandomGenerator::global();

    for (int delta : { -1, 1 }) {
        const int ni = index + delta;
        if (ni >= 0 && ni < m_icicles.size() && !m_icicles[ni].broken) {
            m_icicles[ni].swayVel += delta * 14.0;
        }
    }

    FallingIcicle chunk;
    chunk.x = ic.x;
    chunk.y = 0;
    chunk.vx = impactVx * 0.16 + (rng->bounded(36) - 18);
    chunk.vy = 60.0 + rng->bounded(40);
    chunk.angle = 0.0;
    chunk.angVel = (rng->bounded(2) == 0 ? 1.0 : -1.0) * (90.0 + rng->bounded(130));
    chunk.baseWidthBlocks = ic.baseWidthBlocks;
    chunk.lengthBlocks = qMax(3, effLength - 1);
    chunk.seed = ic.seed;
    chunk.isCandyCane = ic.isCandyCane;
    chunk.alpha = 1.0;
    m_falling.append(chunk);

    if (m_shards.size() < kMaxShards) {
        for (int s = 0; s < 3; ++s) {
            IceShard dust;
            dust.x = ic.x + (rng->bounded(10) - 5);
            dust.y = 4;
            dust.vx = impactVx * 0.15 + (rng->bounded(44) - 22);
            dust.vy = -12.0 + rng->bounded(40);
            dust.size = 2;
            dust.life = 0.7;
            dust.decay = 1.7;
            dust.color = ic.isCandyCane && (s % 2 == 0) ? QColor("#FF5C6D") : QColor("#E6F7FF");
            m_shards.append(dust);
        }
    }
}

void NewYearScene::shatterAtBottom(qreal x, qreal floorY, int baseWidthBlocks, int lengthBlocks, qreal impactVx, bool isCandyCane)
{
    if (m_soundsEnabled) {
        if (isCandyCane) {
            IcicleSoundPlayer::instance()->playCandyShatter();
        } else {
            IcicleSoundPlayer::instance()->playShatter();
        }
    }
    auto* rng = QRandomGenerator::global();

    static const QColor kIceShardColors[] = {
        QColor("#FFFFFF"),
        QColor("#DDF6FF"),
        QColor("#92DCFF"),
        QColor("#5EB5EA"),
        QColor("#3D87C4"),
    };
    static const QColor kCandyShardColors[] = {
        QColor("#FFFFFF"),
        QColor("#FFE6E9"),
        QColor("#FF5C6D"),
        QColor("#E32638"),
        QColor("#B81424"),
    };

    const int shardCount = qMin(14, 10 + baseWidthBlocks + lengthBlocks / 4);
    // Keep m_shards bounded so mass-breaking never causes frame drops
    while (m_shards.size() + shardCount > kMaxShards && !m_shards.isEmpty()) {
        m_shards.removeFirst();
    }

    for (int s = 0; s < shardCount; ++s) {
        IceShard sh;
        sh.x = x + (rng->bounded(14) - 7);
        sh.y = floorY - rng->bounded(4);
        sh.vx = impactVx * 0.35 + (rng->bounded(310) - 155);
        sh.vy = -115.0 - rng->bounded(165);
        sh.size = (rng->bounded(3) == 0) ? (m_pixelSize + 1) : m_pixelSize;
        sh.life = 1.0;
        sh.decay = 0.85 + rng->bounded(55) / 100.0;
        sh.color = isCandyCane ? kCandyShardColors[rng->bounded(5)] : kIceShardColors[rng->bounded(5)];
        m_shards.append(sh);
    }

    if (m_impacts.size() < 12) {
        ImpactRing ring;
        ring.x = x;
        ring.y = floorY;
        ring.radius = 4.0;
        ring.life = 1.0;
        m_impacts.append(ring);
    }

    if (m_popups.size() < 12) {
        FloatingPopup pop;
        pop.x = x;
        pop.y = floorY - 12;
        pop.life = 1.0;
        pop.text = isCandyCane ? QStringLiteral("✦") : QStringLiteral("❄");
        m_popups.append(pop);
    }
}

void NewYearScene::regrowAllIcicles()
{
    for (int i = 0; i < m_icicles.size(); ++i) {
        auto& ic = m_icicles[i];
        if (ic.broken) {
            ic.brokenElapsed = ic.regrowDelay - (i * 0.03);
        }
    }
    emit requestRepaint();
}

bool NewYearScene::handleMousePress(const QPoint& pos, Qt::MouseButton button)
{
    if (!m_enabled)
        return false;

    m_lastMousePos = pos;

    if (button == Qt::LeftButton) {
        const int hit = icicleAt(pos);
        if (hit >= 0) {
            m_swiping = true;
            breakIcicle(hit, 0.0);
            emit requestRepaint();
            return true;
        }
    } else if (button == Qt::RightButton && pos.y() <= m_eavesBottomY + 32) {
        regrowAllIcicles();
        return true;
    }

    return false;
}

bool NewYearScene::handleMouseMove(const QPoint& pos, Qt::MouseButtons buttons)
{
    if (!m_enabled)
        return false;

    const qreal dx = pos.x() - m_lastMousePos.x();
    m_lastMousePos = pos;

    const int hit = icicleAt(pos);
    if ((buttons & Qt::LeftButton) && (m_swiping || hit >= 0)) {
        if (hit >= 0) {
            m_swiping = true;
            breakIcicle(hit, std::clamp(dx * 12.0, -240.0, 240.0));
            emit requestRepaint();
            return true;
        }
    }

    if (hit != m_hoveredIcicle) {
        m_hoveredIcicle = hit;
        if (hit >= 0) {
            m_icicles[hit].swayVel += std::clamp(dx * 1.4, -18.0, 18.0);
        }
        emit requestRepaint();
    }

    return (hit >= 0);
}

bool NewYearScene::handleMouseRelease(const QPoint&, Qt::MouseButton button)
{
    if (button == Qt::LeftButton && m_swiping) {
        m_swiping = false;
        return true;
    }
    return false;
}

void NewYearScene::handleLeave()
{
    m_swiping = false;
    if (m_hoveredIcicle >= 0) {
        m_hoveredIcicle = -1;
        emit requestRepaint();
    }
}

void NewYearScene::tick()
{
    if (!m_enabled)
        return;

    m_time += kTickSeconds;

    const int w = qMax(1, m_viewportSize.width());
    const int h = qMax(1, m_viewportSize.height());
    auto* rng = QRandomGenerator::global();

    // Gentle oscillating global wind gusts so flakes fall in varied spots
    const qreal globalWindX = 12.0 * qSin(m_time * 0.42) + 7.0 * qSin(m_time * 1.13);

    for (auto& f : m_snowflakes) {
        const qreal prevY = f.y;
        f.y += f.speedY * kTickSeconds;
        f.x += (globalWindX + f.windBias) * kTickSeconds;
        f.driftPhase += 1.6 * kTickSeconds;

        if (f.x < 0.0)
            f.x += w;
        else if (f.x >= w)
            f.x -= w;

        bool landed = false;
        const qreal drawX = f.x + qSin(f.driftPhase) * f.driftAmp;
        for (const auto& card : m_instanceTargets) {
            const QRect iconRect = iconRectFromCard(card.rect);
            if (drawX >= iconRect.left() + 2 && drawX <= iconRect.right() - 2 && prevY <= iconRect.top() + 5 &&
                f.y >= iconRect.top() + 1 && f.y <= iconRect.top() + 8) {
                auto& cols = m_instanceSnow[card.id];
                if (cols.size() != kIconSnowCols) {
                    cols.fill(0.0, kIconSnowCols);
                }
                const int localX = qRound(drawX) - (iconRect.left() + 2);
                const int col = std::clamp(localX / kSnowColStep, 0, kIconSnowCols - 1);
                cols[col] = qMin(1.0, cols[col] + 0.22);
                if (col > 0)
                    cols[col - 1] = qMin(1.0, cols[col - 1] + 0.11);
                if (col + 1 < kIconSnowCols)
                    cols[col + 1] = qMin(1.0, cols[col + 1] + 0.11);

                f.y = -6.0;
                f.x = spawnFlakeX(w);
                landed = true;
                break;
            }
        }

        if (!landed && f.y > h - 4) {
            if (!m_floorSnow.isEmpty()) {
                const int col = std::clamp(qRound(drawX) / kSnowColStep, 0, static_cast<int>(m_floorSnow.size()) - 1);
                m_floorSnow[col] = qMin(1.0, m_floorSnow[col] + 0.26);
                for (int d : { -1, 1 }) {
                    const int nc = col + d;
                    if (nc >= 0 && nc < m_floorSnow.size()) {
                        m_floorSnow[nc] = qMin(1.0, m_floorSnow[nc] + 0.14);
                    }
                }
                for (int d : { -2, 2 }) {
                    const int nc = col + d;
                    if (nc >= 0 && nc < m_floorSnow.size()) {
                        m_floorSnow[nc] = qMin(1.0, m_floorSnow[nc] + 0.05);
                    }
                }
            }
            f.y = -6.0;
            f.x = spawnFlakeX(w);
        }
    }

    // Update icicles (spring sway, hover glow, faster regrow + 5% candy cane roll)
    for (int i = 0; i < m_icicles.size(); ++i) {
        auto& ic = m_icicles[i];
        const qreal targetHover = (i == m_hoveredIcicle && !ic.broken) ? 1.0 : 0.0;
        ic.hoverGlow += (targetHover - ic.hoverGlow) * 0.22;

        const qreal springForce = -42.0 * ic.swayAngle - 6.5 * ic.swayVel;
        ic.swayVel += springForce * kTickSeconds;
        ic.swayAngle += ic.swayVel * kTickSeconds;
        if (qAbs(ic.swayAngle) < 0.01 && qAbs(ic.swayVel) < 0.05) {
            ic.swayAngle = 0.0;
            ic.swayVel = 0.0;
        }

        if (ic.broken) {
            const qreal prevElapsed = ic.brokenElapsed;
            ic.brokenElapsed += kTickSeconds;
            if (prevElapsed < ic.regrowDelay && ic.brokenElapsed >= ic.regrowDelay && ic.regrow == 0.0) {
                ic.isCandyCane = (rng->bounded(100) < 5);
                if (ic.isCandyCane) {
                    ic.baseWidthBlocks = 5;
                    ic.lengthBlocks = 9;
                } else {
                    const int pattern = (i * 37 + 11) % 10;
                    ic.baseWidthBlocks = (pattern <= 2) ? 2 : (pattern <= 7 ? 3 : 4);
                    ic.lengthBlocks = (pattern <= 2) ? (7 + (i * 3) % 4) : (pattern <= 7 ? (9 + (i * 5) % 5) : (12 + (i * 7) % 4));
                }
            }
            if (ic.brokenElapsed >= ic.regrowDelay) {
                ic.regrow = qMin(1.0, ic.regrow + kTickSeconds * 0.95);
                if (ic.regrow >= 1.0) {
                    ic.broken = false;
                    ic.brokenElapsed = 0.0;
                }
            }
        }
    }

    const qreal floorY = qMax(40.0, qreal(h) - 4.0);

    for (int i = m_shards.size() - 1; i >= 0; --i) {
        auto& sh = m_shards[i];
        sh.vy += 760.0 * kTickSeconds;
        sh.vx *= 0.99;
        sh.x += sh.vx * kTickSeconds;
        sh.y += sh.vy * kTickSeconds;
        if (sh.y >= floorY && sh.vy > 0.0) {
            sh.y = floorY;
            sh.vy = -sh.vy * 0.36;
            sh.vx *= 0.72;
            if (qAbs(sh.vy) < 40.0) {
                sh.vy = 0.0;
                sh.vx *= 0.82;
            }
        }
        sh.life -= sh.decay * kTickSeconds;
        if (sh.life <= 0.0 || sh.x < -20 || sh.x > w + 20) {
            m_shards.removeAt(i);
        }
    }

    for (int i = m_falling.size() - 1; i >= 0; --i) {
        auto& ch = m_falling[i];
        ch.vy += 980.0 * kTickSeconds;
        ch.x += ch.vx * kTickSeconds;
        ch.y += ch.vy * kTickSeconds;
        ch.angle += ch.angVel * kTickSeconds;
        if (ch.y + ch.lengthBlocks * m_pixelSize * 0.45 >= floorY) {
            shatterAtBottom(ch.x, floorY, ch.baseWidthBlocks, ch.lengthBlocks, ch.vx, ch.isCandyCane);
            m_falling.removeAt(i);
        }
    }

    for (int i = m_impacts.size() - 1; i >= 0; --i) {
        auto& imp = m_impacts[i];
        imp.radius += 110.0 * kTickSeconds;
        imp.life -= 2.6 * kTickSeconds;
        if (imp.life <= 0.0) {
            m_impacts.removeAt(i);
        }
    }

    for (int i = m_popups.size() - 1; i >= 0; --i) {
        auto& pop = m_popups[i];
        pop.y -= 28.0 * kTickSeconds;
        pop.life -= 1.5 * kTickSeconds;
        if (pop.life <= 0.0) {
            m_popups.removeAt(i);
        }
    }

    emit requestRepaint();
}

void NewYearScene::paintBackground(QPainter* painter, const QRect& viewportRect)
{
    if (!m_enabled)
        return;

    painter->save();

    QLinearGradient skyGrad(0, 0, 0, viewportRect.height());
    skyGrad.setColorAt(0.0, QColor(14, 29, 52, 110));
    skyGrad.setColorAt(0.35, QColor(10, 19, 34, 45));
    skyGrad.setColorAt(1.0, QColor(8, 14, 24, 0));
    painter->fillRect(viewportRect, skyGrad);

    // Finer, softer snowflakes (anti-aliased circles instead of chunky squares)
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    for (const auto& f : m_snowflakes) {
        const qreal drawX = f.x + qSin(f.driftPhase) * f.driftAmp;
        const qreal drawY = f.y;
        if (f.softGlow) {
            painter->setBrush(QColor(220, 242, 255, f.alpha / 3));
            painter->drawEllipse(QPointF(drawX, drawY), f.radius * 1.7, f.radius * 1.7);
        }
        painter->setBrush(QColor(236, 247, 255, f.alpha));
        painter->drawEllipse(QPointF(drawX, drawY), f.radius, f.radius);
    }

    painter->restore();
}

void NewYearScene::drawIciclePixels(QPainter* painter,
                                    int cx,
                                    int baseY,
                                    int baseWidthBlocks,
                                    int lengthBlocks,
                                    qreal regrowFraction,
                                    int seed,
                                    qreal hoverGlow,
                                    qreal alpha) const
{
    const int p = m_pixelSize;
    const int totalRows = qMax(1, qRound(lengthBlocks * regrowFraction));
    const int shineRow = hoverGlow > 0.05 ? qRound(std::fmod(m_time * 16.0, lengthBlocks + 4)) - 2 : -10;

    auto applyAlpha = [alpha](QColor c) {
        c.setAlphaF(c.alphaF() * alpha);
        return c;
    };

    const QColor cSpec = applyAlpha(QColor("#FFFFFF"));
    const QColor cLight = applyAlpha(QColor("#BEEFFF"));
    const QColor cMid = applyAlpha(QColor("#78C7F5"));
    const QColor cDark = applyAlpha(QColor("#3E86C2"));
    const QColor cTip = applyAlpha(QColor("#AEE8FF"));

    for (int row = 0; row < totalRows; ++row) {
        const qreal t = qreal(row) / qMax(1, lengthBlocks - 1);
        int widthBlocks = qMax(1, qRound(baseWidthBlocks * (1.0 - t * 0.85)));
        if (row >= lengthBlocks - 2)
            widthBlocks = 1;

        const int leftX = cx - (widthBlocks * p) / 2;
        const int y = baseY + row * p;

        for (int col = 0; col < widthBlocks; ++col) {
            QColor blockCol;
            if (row == totalRows - 1) {
                blockCol = cTip;
            } else if (col == 0) {
                blockCol = (row % 3 == 0) ? cSpec : cLight;
            } else if (col == widthBlocks - 1 && widthBlocks > 1) {
                blockCol = cDark;
            } else {
                blockCol = ((row + col + seed) % 4 == 0) ? cLight : cMid;
            }

            if (hoverGlow > 0.05) {
                const int mixBoost = (qAbs(row - shineRow) <= 1) ? qRound(hoverGlow * 130) : qRound(hoverGlow * 45);
                blockCol = blockCol.lighter(100 + mixBoost / 2);
            }

            painter->fillRect(leftX + col * p, y, p, p, blockCol);
        }
    }
}

void NewYearScene::drawCandyCanePixels(QPainter* painter,
                                       int cx,
                                       int baseY,
                                       qreal regrowFraction,
                                       qreal hoverGlow,
                                       qreal alpha) const
{
    static const char* kMask[9] = {
        ".##...",
        ".##...",
        ".##...",
        ".##...",
        ".##...",
        ".##.##",
        ".##.##",
        ".####.",
        "..##..",
    };

    const int p = m_pixelSize;
    const int totalRows = qMax(1, qRound(9 * regrowFraction));
    const int leftX = cx - (6 * p) / 2;

    auto applyAlpha = [alpha](QColor c) {
        c.setAlphaF(c.alphaF() * alpha);
        return c;
    };

    const QColor cRed = applyAlpha(QColor("#E32638"));
    const QColor cRedBright = applyAlpha(QColor("#FF6876"));
    const QColor cRedDark = applyAlpha(QColor("#9C1422"));
    const QColor cWhite = applyAlpha(QColor("#FFFFFF"));
    const QColor cWhiteShade = applyAlpha(QColor("#D2E2F2"));

    for (int r = 0; r < totalRows; ++r) {
        for (int c = 0; c < 6; ++c) {
            if (kMask[r][c] != '#')
                continue;

            const bool isRedStripe = ((r + c) % 4) < 2;
            QColor col;
            if (isRedStripe) {
                col = (c == 1 || r == 7) ? cRedBright : (c >= 4 ? cRedDark : cRed);
            } else {
                col = (c >= 4 || r == 8) ? cWhiteShade : cWhite;
            }
            if (hoverGlow > 0.05) {
                col = col.lighter(100 + qRound(hoverGlow * 35));
            }
            painter->fillRect(leftX + c * p, baseY + r * p, p, p, col);
        }
    }
}

void NewYearScene::paintInstanceSnowCap(QPainter* painter, const QRect& cardRect, const QString& instanceId) const
{
    if (!m_enabled || cardRect.width() < 20)
        return;

    const auto it = m_instanceSnow.constFind(instanceId);
    if (it == m_instanceSnow.constEnd())
        return;

    const QVector<qreal>& cols = it.value();
    if (cols.isEmpty())
        return;

    bool anySnow = false;
    for (qreal v : cols) {
        if (v > 0.03) {
            anySnow = true;
            break;
        }
    }
    if (!anySnow)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect iconRect = iconRectFromCard(cardRect);
    const qreal startX = iconRect.left() + 2;
    const qreal baseY = iconRect.top() + 5;

    // Smooth fine snow curve across the icon (2px columns, 1px-smooth heights)
    QPainterPath snowPath;
    snowPath.moveTo(startX, baseY);
    for (int c = 0; c < cols.size(); ++c) {
        const qreal val = std::clamp(cols[c], 0.0, 1.0);
        const qreal h = val * 7.5;
        snowPath.lineTo(startX + c * kSnowColStep + kSnowColStep * 0.5, baseY - h);
    }
    snowPath.lineTo(startX + cols.size() * kSnowColStep, baseY);
    snowPath.closeSubpath();

    QLinearGradient grad(startX, baseY - 7.5, startX, baseY + 1.0);
    grad.setColorAt(0.0, QColor("#FFFFFF"));
    grad.setColorAt(0.65, QColor("#E5F4FF"));
    grad.setColorAt(1.0, QColor("#B9DCF7"));

    painter->setPen(Qt::NoPen);
    painter->setBrush(grad);
    painter->drawPath(snowPath);

    // Soft bright top highlight curve
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(QColor(255, 255, 255, 210), 1.1));
    QPainterPath topLine;
    bool started = false;
    for (int c = 0; c < cols.size(); ++c) {
        const qreal val = std::clamp(cols[c], 0.0, 1.0);
        if (val > 0.05) {
            const QPointF pt(startX + c * kSnowColStep + kSnowColStep * 0.5, baseY - val * 7.5);
            if (!started) {
                topLine.moveTo(pt);
                started = true;
            } else {
                topLine.lineTo(pt);
            }
        } else {
            started = false;
        }
    }
    painter->drawPath(topLine);

    painter->restore();
}

void NewYearScene::paintForeground(QPainter* painter, const QRect& viewportRect)
{
    if (!m_enabled)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    // 1. Dark-green waving garland cord
    if (!m_eavesCache.isNull()) {
        painter->drawPixmap(0, 0, m_eavesCache);
    }

    // 2. Twinkling garland bulbs centered right on the dark-green wire
    for (const auto& bulb : m_bulbs) {
        const qreal pulse = 0.55 + 0.45 * qSin(m_time * 3.2 + bulb.phase);
        QColor glow = bulb.color;
        glow.setAlpha(qRound(70 + pulse * 100));
        painter->fillRect(bulb.x - 4, bulb.y - 4, 9, 9, glow);

        QColor core = bulb.color.lighter(qRound(100 + pulse * 45));
        painter->fillRect(bulb.x - 2, bulb.y - 2, 5, 5, core);
        painter->fillRect(bulb.x - 1, bulb.y - 1, 2, 2, QColor(255, 255, 255, qRound(150 + pulse * 100)));
    }

    // 3. Hanging icicles & 5% pixel candy canes drawn ON TOP of the garland,
    //    originating right behind the top viewport edge with no visible spawn dots/stumps.
    const int p = m_pixelSize;
    painter->save();
    painter->setClipRect(viewportRect);
    for (int i = 0; i < m_icicles.size(); ++i) {
        const auto& ic = m_icicles[i];
        if (ic.broken && ic.regrow < 0.02)
            continue;

        const qreal frac = ic.broken ? ic.regrow : 1.0;
        const int anchorY = ic.isCandyCane ? -3 : -2;
        const int totalHeightPx = ic.lengthBlocks * p;
        // Slide the full tapered shape smoothly downward out from behind the top viewport edge
        const int drawY = ic.broken ? (anchorY - qRound((1.0 - frac) * (totalHeightPx + 4))) : anchorY;

        painter->save();
        if (qAbs(ic.swayAngle) > 0.01) {
            painter->translate(ic.x, -2);
            painter->rotate(ic.swayAngle);
            painter->translate(-ic.x, 2);
        }
        if (ic.isCandyCane) {
            drawCandyCanePixels(painter, ic.x, drawY, 1.0, ic.hoverGlow, 1.0);
        } else {
            drawIciclePixels(painter, ic.x, drawY, ic.baseWidthBlocks, ic.lengthBlocks, 1.0, ic.seed, ic.hoverGlow, 1.0);
        }
        painter->restore();
    }

    // 4. Falling snapped icicle / candy cane chunks
    for (const auto& ch : m_falling) {
        painter->save();
        painter->translate(ch.x, ch.y);
        painter->rotate(ch.angle);
        if (ch.isCandyCane) {
            drawCandyCanePixels(painter, 0, 0, 1.0, 0.2, std::clamp(ch.alpha, 0.0, 1.0));
        } else {
            drawIciclePixels(painter, 0, 0, ch.baseWidthBlocks, ch.lengthBlocks, 1.0, ch.seed, 0.2, std::clamp(ch.alpha, 0.0, 1.0));
        }
        painter->restore();
    }
    painter->restore();

    // 4b. Smooth, uneven accumulated snow drift along the bottom floor
    if (!m_floorSnow.isEmpty()) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        const qreal floorBaseY = viewportRect.height();
        const qreal startX = 0.0;

        QPainterPath drift;
        drift.moveTo(0.0, floorBaseY);
        for (int c = 0; c < m_floorSnow.size(); ++c) {
            const qreal hPx = std::clamp(m_floorSnow[c], 0.0, 1.0) * 11.0;
            drift.lineTo(startX + c * kSnowColStep + kSnowColStep * 0.5, floorBaseY - hPx);
        }
        drift.lineTo(startX + m_floorSnow.size() * kSnowColStep, floorBaseY);
        drift.closeSubpath();

        QLinearGradient grad(0, floorBaseY - 11.0, 0, floorBaseY + 2.0);
        grad.setColorAt(0.0, QColor("#FFFFFF"));
        grad.setColorAt(0.55, QColor("#E2F2FF"));
        grad.setColorAt(1.0, QColor("#B4D9F7"));

        painter->setPen(Qt::NoPen);
        painter->setBrush(grad);
        painter->drawPath(drift);
        painter->restore();
    }

    // 5. Ice & peppermint shards
    for (const auto& sh : m_shards) {
        QColor c = sh.color;
        c.setAlphaF(std::clamp(sh.life, 0.0, 1.0));
        painter->fillRect(qRound(sh.x), qRound(sh.y), sh.size, sh.size, c);
    }

    // 5b. Bottom impact shockwave sparks
    for (const auto& imp : m_impacts) {
        const int a = qRound(std::clamp(imp.life, 0.0, 1.0) * 230);
        const int r = qRound(imp.radius);
        const int ix = qRound(imp.x);
        const int iy = qRound(imp.y);
        painter->fillRect(ix - r, iy - 2, 4, 3, QColor(220, 248, 255, a));
        painter->fillRect(ix + r - 4, iy - 2, 4, 3, QColor(220, 248, 255, a));
        painter->fillRect(ix - r / 2, iy - 1, r, 2, QColor(140, 224, 255, a / 2));
    }

    // 6. Floating popups
    if (!m_popups.isEmpty()) {
        QFont f = painter->font();
        f.setBold(true);
        painter->setFont(f);
        for (const auto& pop : m_popups) {
            QColor c(215, 246, 255, qRound(std::clamp(pop.life, 0.0, 1.0) * 255));
            painter->setPen(c);
            painter->drawText(QRect(qRound(pop.x) - 16, qRound(pop.y) - 12, 32, 20), Qt::AlignCenter, pop.text);
        }
    }

    painter->restore();
}
