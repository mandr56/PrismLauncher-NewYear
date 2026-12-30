// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QVector>
#include <memory>

class IcicleSoundPlayer : public QObject {
    Q_OBJECT

   public:
    static IcicleSoundPlayer* instance();

    void playSnap();
    void playShatter();
    void playCandySnap();
    void playCandyShatter();
    void playFreeze();

   private:
    explicit IcicleSoundPlayer(QObject* parent = nullptr);
    ~IcicleSoundPlayer() override;

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
