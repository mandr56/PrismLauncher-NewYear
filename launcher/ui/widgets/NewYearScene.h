// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVector>

class QPainter;
class QWidget;

class NewYearScene : public QObject {
    Q_OBJECT

   public:
    explicit NewYearScene(QObject* parent = nullptr);

    static constexpr int EavesReserveHeight = 56;

    struct InstanceCardTarget {
        QString id;
        QRect rect;
    };

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    void setSoundsEnabled(bool enabled) { m_soundsEnabled = enabled; }
    bool soundsEnabled() const { return m_soundsEnabled; }

    void setViewportSize(const QSize& size);
    void setInstanceTargets(const QVector<InstanceCardTarget>& targets);

    void paintBackground(QPainter* painter, const QRect& viewportRect);
    void paintInstanceSnowCap(QPainter* painter, const QRect& cardRect, const QString& instanceId) const;
    void paintForeground(QPainter* painter, const QRect& viewportRect);

    // Returns true if the mouse event hit an interactive icicle/candy cane
    bool handleMousePress(const QPoint& pos, Qt::MouseButton button);
    bool handleMouseMove(const QPoint& pos, Qt::MouseButtons buttons);
    bool handleMouseRelease(const QPoint& pos, Qt::MouseButton button);
    void handleLeave();

    bool isHoveringInteractive() const { return m_hoveredIcicle >= 0; }

    void regrowAllIcicles();

   signals:
    void requestRepaint();

   private slots:
    void tick();

   private:
    struct Icicle {
        int x = 0;
        int baseWidthBlocks = 3;
        int lengthBlocks = 8;
        int seed = 0;
        bool isCandyCane = false;
        bool broken = false;
        qreal regrow = 1.0;
        qreal brokenElapsed = 0.0;
        qreal regrowDelay = 4.0;
        qreal swayAngle = 0.0;
        qreal swayVel = 0.0;
        qreal hoverGlow = 0.0;

        QRect hitRect(int pixelSize, int baseY) const;
    };

    struct IceShard {
        qreal x = 0;
        qreal y = 0;
        qreal vx = 0;
        qreal vy = 0;
        int size = 3;
        qreal life = 1.0;
        qreal decay = 1.4;
        QColor color;
    };

    struct FallingIcicle {
        qreal x = 0;
        qreal y = 0;
        qreal vx = 0;
        qreal vy = 0;
        qreal angle = 0;
        qreal angVel = 0;
        int baseWidthBlocks = 3;
        int lengthBlocks = 8;
        int seed = 0;
        bool isCandyCane = false;
        qreal alpha = 1.0;
    };

    struct FloatingPopup {
        qreal x = 0;
        qreal y = 0;
        qreal life = 1.0;
        QString text;
    };

    struct ImpactRing {
        qreal x = 0;
        qreal y = 0;
        qreal radius = 0;
        qreal life = 1.0;
    };

    struct Snowflake {
        qreal x = 0;
        qreal y = 0;
        qreal speedY = 20.0;
        qreal windBias = 0.0;
        qreal driftPhase = 0.0;
        qreal driftAmp = 10.0;
        qreal radius = 1.6;
        int alpha = 80;
        bool softGlow = false;
    };

    struct GarlandBulb {
        int x = 0;
        int y = 0;
        QColor color;
        qreal phase = 0.0;
    };

    void rebuildLayout(int width);
    void rebuildEavesCache(int width);
    void ensureSnowflakes(const QSize& size);
    int spawnFlakeX(int width) const;
    int icicleAt(const QPoint& pos) const;
    void breakIcicle(int index, qreal impactVx = 0.0);
    void shatterAtBottom(qreal x, qreal floorY, int baseWidthBlocks, int lengthBlocks, qreal impactVx, bool isCandyCane);
    void drawIciclePixels(QPainter* painter,
                          int cx,
                          int baseY,
                          int baseWidthBlocks,
                          int lengthBlocks,
                          qreal regrowFraction,
                          int seed,
                          qreal hoverGlow,
                          qreal alpha = 1.0) const;
    void drawCandyCanePixels(QPainter* painter,
                             int cx,
                             int baseY,
                             qreal regrowFraction,
                             qreal hoverGlow,
                             qreal alpha = 1.0) const;

    bool m_enabled = true;
    bool m_soundsEnabled = true;
    QSize m_viewportSize;
    int m_pixelSize = 3;
    int m_eavesBottomY = 18;
    qreal m_time = 0.0;

    int m_hoveredIcicle = -1;
    bool m_swiping = false;
    QPoint m_lastMousePos;

    QPixmap m_eavesCache;

    QVector<InstanceCardTarget> m_instanceTargets;
    QHash<QString, QVector<qreal>> m_instanceSnow;
    QVector<qreal> m_floorSnow;

    QVector<Icicle> m_icicles;
    QVector<IceShard> m_shards;
    QVector<FallingIcicle> m_falling;
    QVector<FloatingPopup> m_popups;
    QVector<ImpactRing> m_impacts;
    QVector<Snowflake> m_snowflakes;
    QVector<GarlandBulb> m_bulbs;

    QTimer m_timer;
};
