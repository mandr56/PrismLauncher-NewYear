// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

class QVariantAnimation;
class QWidget;
class QStackedWidget;

class UiAnimationManager : public QObject {
    Q_OBJECT

   public:
    static UiAnimationManager* instance();

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    qreal globalPhase() const { return m_globalPhase; }

    static qreal hoverValue(const QWidget* w);
    static qreal pressValue(const QWidget* w);
    static qreal tiltXValue(const QWidget* w);
    static qreal tiltYValue(const QWidget* w);
    static bool isTilt3DEnabled(const QWidget* w);
    static void animateArea(QWidget* container, const QRect& area);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    explicit UiAnimationManager(QObject* parent = nullptr);

    void animateProperty(QWidget* widget, const char* propName, qreal target, int durationMs, bool useOutBack = false);
    void hookStackedWidget(QStackedWidget* stack);
    void playStackTransition(QStackedWidget* stack);
    void playDialogEntrance(QWidget* dialog);
    void onTick();

    bool m_enabled = false;
    qreal m_globalPhase = 0.0;
    QTimer m_tickTimer;
    QSet<QWidget*> m_activeTickWidgets;
    QSet<QObject*> m_hookedStacks;
    QHash<QWidget*, QHash<QByteArray, QPointer<QVariantAnimation>>> m_anims;
};
