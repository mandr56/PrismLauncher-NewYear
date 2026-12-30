// SPDX-License-Identifier: GPL-3.0-only
#include "UiAnimationManager.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QDialog>
#include <QEasingCurve>
#include <QEvent>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMath>

#include "ui/themes/FestiveMinecraftStyle.h"

namespace {
class StackFadeVeil : public QWidget {
   public:
    explicit StackFadeVeil(QWidget* parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setGeometry(parent->rect());
        show();
        raise();

        auto* anim = new QVariantAnimation(this);
        anim->setDuration(190);
        anim->setStartValue(1.0);
        anim->setEndValue(0.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_progress = v.toReal();
            update();
        });
        connect(anim, &QVariantAnimation::finished, this, &QObject::deleteLater);
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, false);
        const int alpha = qRound(m_progress * 115.0);
        if (alpha > 0) {
            p.fillRect(rect(), QColor(14, 24, 40, alpha));
        }
        // Subtle frosty top accent sweep during page transition
        const int barAlpha = qRound(m_progress * 200.0);
        if (barAlpha > 0) {
            const int barWidth = qMax(40, qRound(width() * (1.0 - m_progress * 0.45)));
            QLinearGradient grad(0, 0, barWidth, 0);
            grad.setColorAt(0.0, QColor(124, 232, 255, 0));
            grad.setColorAt(0.5, QColor(124, 232, 255, barAlpha));
            grad.setColorAt(1.0, QColor(82, 196, 56, 0));
            p.fillRect(0, 0, width(), 2, grad);
        }
    }

   private:
    qreal m_progress = 1.0;
};
}  // namespace

UiAnimationManager* UiAnimationManager::instance()
{
    static UiAnimationManager* s_instance = new UiAnimationManager(qApp);
    return s_instance;
}

UiAnimationManager::UiAnimationManager(QObject* parent) : QObject(parent)
{
    m_tickTimer.setInterval(16);
    connect(&m_tickTimer, &QTimer::timeout, this, &UiAnimationManager::onTick);
}

void UiAnimationManager::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    if (m_enabled) {
        qApp->installEventFilter(this);
    } else {
        qApp->removeEventFilter(this);
        m_tickTimer.stop();
        m_activeTickWidgets.clear();
    }
}

qreal UiAnimationManager::hoverValue(const QWidget* w)
{
    if (!w)
        return 0.0;
    const QVariant v = w->property("_mcHover");
    return v.isValid() ? v.toReal() : 0.0;
}

qreal UiAnimationManager::pressValue(const QWidget* w)
{
    if (!w)
        return 0.0;
    const QVariant v = w->property("_mcPress");
    return v.isValid() ? v.toReal() : 0.0;
}

qreal UiAnimationManager::tiltXValue(const QWidget* w)
{
    if (!w)
        return 0.0;
    const QVariant v = w->property("_mcTiltX");
    return v.isValid() ? v.toReal() : 0.0;
}

qreal UiAnimationManager::tiltYValue(const QWidget* w)
{
    if (!w)
        return 0.0;
    const QVariant v = w->property("_mcTiltY");
    return v.isValid() ? v.toReal() : 0.0;
}

bool UiAnimationManager::isTilt3DEnabled(const QWidget* w)
{
    if (!w)
        return false;
    if (w->property("mcTilt3D").toBool())
        return true;
    if (const auto* tb = qobject_cast<const QToolButton*>(w)) {
        if (const QAction* act = tb->defaultAction()) {
            return act->property("mcTilt3D").toBool();
        }
    }
    return false;
}

void UiAnimationManager::animateProperty(QWidget* widget, const char* propName, qreal target, int durationMs, bool useOutBack)
{
    if (!widget)
        return;

    const QByteArray key(propName);
    auto& widgetAnims = m_anims[widget];
    if (auto existing = widgetAnims.value(key)) {
        existing->stop();
        existing->deleteLater();
    }

    const qreal current = widget->property(propName).isValid() ? widget->property(propName).toReal() : 0.0;
    if (qFuzzyCompare(current + 1.0, target + 1.0))
        return;

    auto* anim = new QVariantAnimation(widget);
    anim->setDuration(durationMs);
    anim->setStartValue(current);
    anim->setEndValue(target);
    anim->setEasingCurve(useOutBack ? QEasingCurve::OutBack : QEasingCurve::OutCubic);

    QPointer<QWidget> safeWidget(widget);
    connect(anim, &QVariantAnimation::valueChanged, this, [safeWidget, key](const QVariant& val) {
        if (!safeWidget)
            return;
        safeWidget->setProperty(key.constData(), val);
        safeWidget->update();
    });
    connect(widget, &QObject::destroyed, this, [this, widget]() {
        m_anims.remove(widget);
        m_activeTickWidgets.remove(widget);
        if (m_activeTickWidgets.isEmpty())
            m_tickTimer.stop();
    });

    widgetAnims[key] = anim;
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void UiAnimationManager::hookStackedWidget(QStackedWidget* stack)
{
    if (!stack || m_hookedStacks.contains(stack))
        return;

    m_hookedStacks.insert(stack);
    QPointer<QStackedWidget> safeStack(stack);
    connect(stack, &QStackedWidget::currentChanged, this, [this, safeStack](int) {
        if (m_enabled && safeStack && safeStack->isVisible()) {
            playStackTransition(safeStack);
        }
    });
    connect(stack, &QObject::destroyed, this, [this, stack]() { m_hookedStacks.remove(stack); });
}

void UiAnimationManager::playStackTransition(QStackedWidget* stack)
{
    if (!stack || stack->width() <= 0 || stack->height() <= 0)
        return;
    new StackFadeVeil(stack);
}

void UiAnimationManager::animateArea(QWidget* container, const QRect& area)
{
    if (!instance()->isEnabled() || !container || !container->isVisible() || area.width() <= 0 || area.height() <= 0)
        return;

    auto* veil = new StackFadeVeil(container);
    veil->setGeometry(area);
}

void UiAnimationManager::playDialogEntrance(QWidget* dialog)
{
    if (!dialog || dialog->property("_mcEntered").toBool())
        return;
    dialog->setProperty("_mcEntered", true);
    dialog->setWindowOpacity(0.0);

    auto* anim = new QPropertyAnimation(dialog, "windowOpacity", dialog);
    anim->setDuration(160);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void UiAnimationManager::onTick()
{
    m_globalPhase += 0.018;
    if (m_globalPhase > 1000.0)
        m_globalPhase = 0.0;

    QList<QWidget*> toRemove;
    for (QWidget* w : m_activeTickWidgets) {
        if (!w || !w->isVisible()) {
            toRemove.append(w);
            continue;
        }
        if (auto* pb = qobject_cast<QProgressBar*>(w)) {
            if (pb->maximum() == 0 || (pb->value() > pb->minimum() && pb->value() < pb->maximum())) {
                pb->update();
            } else {
                toRemove.append(w);
            }
        } else {
            if (isTilt3DEnabled(w)) {
                const qreal targetX = w->property("_mcTiltTargetX").toReal();
                const qreal targetY = w->property("_mcTiltTargetY").toReal();
                qreal curX = w->property("_mcTiltX").toReal();
                qreal curY = w->property("_mcTiltY").toReal();

                curX += (targetX - curX) * 0.25;
                curY += (targetY - curY) * 0.25;
                if (qAbs(targetX - curX) < 0.004)
                    curX = targetX;
                if (qAbs(targetY - curY) < 0.004)
                    curY = targetY;

                w->setProperty("_mcTiltX", curX);
                w->setProperty("_mcTiltY", curY);

                if (qAbs(curX) < 0.004 && qAbs(curY) < 0.004 && qAbs(targetX) < 0.004 && qAbs(targetY) < 0.004 &&
                    hoverValue(w) < 0.01 && !w->underMouse()) {
                    toRemove.append(w);
                }
            }
            w->update();
        }
    }
    for (QWidget* w : toRemove) {
        m_activeTickWidgets.remove(w);
    }
    if (m_activeTickWidgets.isEmpty()) {
        m_tickTimer.stop();
    }
}

bool UiAnimationManager::eventFilter(QObject* watched, QEvent* event)
{
    if (!m_enabled)
        return false;

    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget)
        return false;

    const auto type = event->type();

    if (auto* btn = qobject_cast<QAbstractButton*>(widget)) {
        const bool tilt3D = isTilt3DEnabled(btn);
        auto updateTiltTarget = [this, btn](const QPointF& localPos) {
            const qreal halfW = qMax(1.0, btn->width() * 0.5);
            const qreal halfH = qMax(1.0, btn->height() * 0.5);
            const qreal nx = std::clamp((localPos.x() - halfW) / halfW, -1.0, 1.0);
            const qreal ny = std::clamp((localPos.y() - halfH) / halfH, -1.0, 1.0);
            btn->setProperty("_mcTiltTargetX", nx);
            btn->setProperty("_mcTiltTargetY", ny);
            m_activeTickWidgets.insert(btn);
            if (!m_tickTimer.isActive())
                m_tickTimer.start();
        };

        switch (type) {
            case QEvent::Enter:
            case QEvent::HoverEnter:
                if (btn->isEnabled()) {
                    animateProperty(btn, "_mcHover", 1.0, 150);
                    if (tilt3D) {
                        btn->setMouseTracking(true);
                        const QPointF pos = (type == QEvent::HoverEnter) ? static_cast<QHoverEvent*>(event)->position()
                                                                         : QPointF(btn->mapFromGlobal(QCursor::pos()));
                        updateTiltTarget(pos);
                    } else {
                        m_activeTickWidgets.insert(btn);
                        if (!m_tickTimer.isActive())
                            m_tickTimer.start();
                    }
                }
                break;
            case QEvent::HoverMove:
                if (tilt3D && btn->isEnabled()) {
                    updateTiltTarget(static_cast<QHoverEvent*>(event)->position());
                }
                break;
            case QEvent::MouseMove:
                if (tilt3D && btn->isEnabled()) {
                    updateTiltTarget(static_cast<QMouseEvent*>(event)->position());
                }
                break;
            case QEvent::Leave:
            case QEvent::HoverLeave:
                animateProperty(btn, "_mcHover", 0.0, 210);
                animateProperty(btn, "_mcPress", 0.0, 120);
                if (tilt3D) {
                    btn->setProperty("_mcTiltTargetX", 0.0);
                    btn->setProperty("_mcTiltTargetY", 0.0);
                    m_activeTickWidgets.insert(btn);
                    if (!m_tickTimer.isActive())
                        m_tickTimer.start();
                } else {
                    m_activeTickWidgets.remove(btn);
                }
                break;
            case QEvent::MouseButtonPress: {
                auto* me = static_cast<QMouseEvent*>(event);
                if (me->button() == Qt::LeftButton && btn->isEnabled()) {
                    animateProperty(btn, "_mcPress", 1.0, 65);
                    if (tilt3D) {
                        updateTiltTarget(me->position());
                    }
                }
                break;
            }
            case QEvent::MouseButtonRelease:
                animateProperty(btn, "_mcPress", 0.0, 130, true);
                break;
            case QEvent::EnabledChange:
                if (!btn->isEnabled()) {
                    animateProperty(btn, "_mcHover", 0.0, 120);
                    animateProperty(btn, "_mcPress", 0.0, 80);
                    if (tilt3D) {
                        btn->setProperty("_mcTiltTargetX", 0.0);
                        btn->setProperty("_mcTiltTargetY", 0.0);
                        btn->setProperty("_mcTiltX", 0.0);
                        btn->setProperty("_mcTiltY", 0.0);
                    }
                    m_activeTickWidgets.remove(btn);
                }
                break;
            default:
                break;
        }
        return false;
    }

    if (auto* pb = qobject_cast<QProgressBar*>(widget)) {
        if (type == QEvent::Paint && pb->orientation() == Qt::Horizontal) {
            QPainter p(pb);
            FestiveMinecraftStyle::paintCandyProgressBar(&p,
                                                         pb->rect(),
                                                         pb->minimum(),
                                                         pb->maximum(),
                                                         pb->value(),
                                                         pb->text(),
                                                         pb->isTextVisible(),
                                                         pb->font(),
                                                         pb->invertedAppearance());
            if (pb->isVisible() && (pb->maximum() <= pb->minimum() || (pb->value() > pb->minimum() && pb->value() < pb->maximum()))) {
                m_activeTickWidgets.insert(pb);
                if (!m_tickTimer.isActive())
                    m_tickTimer.start();
            }
            return true;
        }
        if (type == QEvent::Show) {
            if (pb->isVisible() && (pb->maximum() <= pb->minimum() || (pb->value() > pb->minimum() && pb->value() < pb->maximum()))) {
                m_activeTickWidgets.insert(pb);
                if (!m_tickTimer.isActive())
                    m_tickTimer.start();
            }
        } else if (type == QEvent::Hide) {
            m_activeTickWidgets.remove(pb);
        }
        return false;
    }

    if (auto* stack = qobject_cast<QStackedWidget*>(widget)) {
        if (type == QEvent::Show || type == QEvent::Polish) {
            hookStackedWidget(stack);
        }
        return false;
    }

    if (auto* dlg = qobject_cast<QDialog*>(widget)) {
        if (type == QEvent::Show && dlg->isWindow()) {
            playDialogEntrance(dlg);
        } else if (type == QEvent::Hide) {
            dlg->setProperty("_mcEntered", false);
        }
        return false;
    }

    if (auto* tabBar = qobject_cast<QTabBar*>(widget)) {
        if (type == QEvent::HoverMove || type == QEvent::HoverLeave) {
            tabBar->update();
        }
        return false;
    }

    return false;
}
