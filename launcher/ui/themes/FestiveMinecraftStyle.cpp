// SPDX-License-Identifier: GPL-3.0-only
#include "FestiveMinecraftStyle.h"

#include <QAbstractButton>
#include <QDialogButtonBox>
#include <QLinearGradient>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRadialGradient>
#include <QStyleOptionButton>
#include <QStyleOptionProgressBar>
#include <QStyleOptionToolButton>
#include <QToolBar>
#include <QToolButton>
#include <QTransform>
#include <QtMath>

#include "ui/widgets/UiAnimationManager.h"
#include "ui/widgets/WideBar.h"

namespace {

enum class ButtonTone {
    Standard,
    PrimaryGreen,
    AccentFrost,
    DangerRed,
    FlatCard
};

QColor lerpColor(const QColor& a, const QColor& b, qreal t)
{
    t = std::clamp(t, 0.0, 1.0);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

ButtonTone detectButtonTone(const QWidget* widget, const QStyleOption* option)
{
    if (!widget)
        return ButtonTone::Standard;

    if (widget->property("mcFlat").toBool())
        return ButtonTone::FlatCard;

    const QString variant = widget->property("mcVariant").toString();
    if (variant == QLatin1String("primary"))
        return ButtonTone::PrimaryGreen;
    if (variant == QLatin1String("accent"))
        return ButtonTone::AccentFrost;
    if (variant == QLatin1String("danger"))
        return ButtonTone::DangerRed;

    if (const auto* pb = qobject_cast<const QPushButton*>(widget)) {
        if (pb->isDefault())
            return ButtonTone::PrimaryGreen;

        // Check standard positive / destructive roles in QDialogButtonBox
        if (const auto* box = qobject_cast<const QDialogButtonBox*>(pb->parentWidget())) {
            const auto role = box->buttonRole(const_cast<QPushButton*>(pb));
            if (role == QDialogButtonBox::AcceptRole || role == QDialogButtonBox::YesRole || role == QDialogButtonBox::ApplyRole)
                return ButtonTone::PrimaryGreen;
            if (role == QDialogButtonBox::DestructiveRole)
                return ButtonTone::DangerRed;
        }
    }

    if (const auto* tb = qobject_cast<const QToolButton*>(widget)) {
        if (const QAction* act = tb->defaultAction()) {
            const QString actVariant = act->property("mcVariant").toString();
            if (actVariant == QLatin1String("primary"))
                return ButtonTone::PrimaryGreen;
            if (actVariant == QLatin1String("accent"))
                return ButtonTone::AccentFrost;
            if (actVariant == QLatin1String("danger"))
                return ButtonTone::DangerRed;
        }
        if (tb->autoRaise() && !qobject_cast<const QToolBar*>(tb->parentWidget()))
            return ButtonTone::FlatCard;
    }

    if (const auto* btnOpt = qstyleoption_cast<const QStyleOptionButton*>(option)) {
        if (btnOpt->features & QStyleOptionButton::DefaultButton)
            return ButtonTone::PrimaryGreen;
    }

    return ButtonTone::Standard;
}

struct TonePalette {
    QColor outerBorder;
    QColor outerHoverBorder;
    QColor topFace;
    QColor bottomFace;
    QColor topHoverFace;
    QColor bottomHoverFace;
    QColor topBevel;
    QColor sideBevel;
    QColor bottomBevel;
    QColor textShadow;
    QColor textColor;
};

TonePalette paletteForTone(ButtonTone tone, bool enabled, bool checked)
{
    TonePalette p;
    switch (tone) {
        case ButtonTone::PrimaryGreen:
            p.outerBorder = QColor("#0B1A0A");
            p.outerHoverBorder = QColor("#8BF066");
            p.topFace = QColor("#459E2B");
            p.bottomFace = QColor("#358020");
            p.topHoverFace = QColor("#54B837");
            p.bottomHoverFace = QColor("#429929");
            p.topBevel = QColor("#74E550");
            p.sideBevel = QColor("#4EB032");
            p.bottomBevel = QColor("#215714");
            p.textShadow = QColor("#12360A");
            p.textColor = QColor("#FFFFFF");
            break;
        case ButtonTone::AccentFrost:
            p.outerBorder = QColor("#0D1C2E");
            p.outerHoverBorder = QColor("#FFD166");
            p.topFace = QColor("#275682");
            p.bottomFace = QColor("#1D4164");
            p.topHoverFace = QColor("#316A9E");
            p.bottomHoverFace = QColor("#25527C");
            p.topBevel = QColor("#7DD8FF");
            p.sideBevel = QColor("#3E7CB1");
            p.bottomBevel = QColor("#112942");
            p.textShadow = QColor("#0B1828");
            p.textColor = QColor("#F4FAFF");
            break;
        case ButtonTone::DangerRed:
            p.outerBorder = QColor("#1F0A0D");
            p.outerHoverBorder = QColor("#FF7A85");
            p.topFace = QColor("#B2303D");
            p.bottomFace = QColor("#88202B");
            p.topHoverFace = QColor("#CB3C4A");
            p.bottomHoverFace = QColor("#A22835");
            p.topBevel = QColor("#EC6B77");
            p.sideBevel = QColor("#C1404D");
            p.bottomBevel = QColor("#561119");
            p.textShadow = QColor("#35080D");
            p.textColor = QColor("#FFF4F5");
            break;
        case ButtonTone::FlatCard:
            p.outerBorder = QColor(42, 66, 98, 120);
            p.outerHoverBorder = QColor("#7CE8FF");
            p.topFace = QColor(24, 38, 60, 140);
            p.bottomFace = QColor(18, 29, 46, 160);
            p.topHoverFace = QColor(36, 56, 86, 210);
            p.bottomHoverFace = QColor(26, 42, 66, 220);
            p.topBevel = QColor(160, 220, 255, 70);
            p.sideBevel = QColor(120, 180, 230, 35);
            p.bottomBevel = QColor(9, 15, 25, 190);
            p.textShadow = QColor("#09111D");
            p.textColor = QColor("#EAF4FF");
            break;
        case ButtonTone::Standard:
        default:
            p.outerBorder = QColor("#0B1320");
            p.outerHoverBorder = QColor("#74D6FF");
            p.topFace = checked ? QColor("#2D4A6E") : QColor("#22334B");
            p.bottomFace = checked ? QColor("#213856") : QColor("#19263A");
            p.topHoverFace = QColor("#2D4463");
            p.bottomHoverFace = QColor("#21334C");
            p.topBevel = checked ? QColor("#FFD166") : QColor("#5478A4");
            p.sideBevel = QColor("#324A6B");
            p.bottomBevel = QColor("#0E1726");
            p.textShadow = QColor("#080E18");
            p.textColor = QColor("#EAF3FF");
            break;
    }

    if (!enabled) {
        p.outerBorder = QColor("#151F2E");
        p.outerHoverBorder = p.outerBorder;
        p.topFace = QColor("#182231");
        p.bottomFace = QColor("#141D2A");
        p.topHoverFace = p.topFace;
        p.bottomHoverFace = p.bottomFace;
        p.topBevel = QColor("#243247");
        p.sideBevel = QColor("#1E2A3D");
        p.bottomBevel = QColor("#101722");
        p.textShadow = Qt::transparent;
        p.textColor = QColor("#677A94");
    }
    return p;
}

QPainterPath makeVoxelPath(const QRect& box, int cut)
{
    QPainterPath path;
    const int x0 = box.left();
    const int y0 = box.top();
    const int x1 = box.right() + 1;
    const int y1 = box.bottom() + 1;
    path.moveTo(x0 + cut, y0);
    path.lineTo(x1 - cut, y0);
    path.lineTo(x1 - cut, y0 + cut);
    path.lineTo(x1, y0 + cut);
    path.lineTo(x1, y1 - cut);
    path.lineTo(x1 - cut, y1 - cut);
    path.lineTo(x1 - cut, y1);
    path.lineTo(x0 + cut, y1);
    path.lineTo(x0 + cut, y1 - cut);
    path.lineTo(x0, y1 - cut);
    path.lineTo(x0, y0 + cut);
    path.lineTo(x0 + cut, y0 + cut);
    path.closeSubpath();
    return path;
}

void drawMinecraftButtonSlab(QPainter* painter,
                             const QRect& fullRect,
                             const TonePalette& pal,
                             qreal hover,
                             qreal press,
                             bool enabled,
                             bool checked,
                             bool hasFocus,
                             bool isPrimary,
                             bool applyTiltLight = false,
                             qreal tiltX = 0.0,
                             qreal tiltY = 0.0)
{
    if (fullRect.width() < 10 || fullRect.height() < 10)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    // Leave 1px margin for hover aura
    QRect r = fullRect.adjusted(1, 1, -1, -1);

    // Physical press offset: bottom 3D extrusion lip shrinks from 4px (5px primary) down to 1px
    const int baseLip = isPrimary ? 5 : 4;
    const int pressOffset = enabled ? qRound(press * (baseLip - 1)) : 0;
    const int bottomLip = enabled ? qMax(1, baseLip - pressOffset) : 2;
    QRect slab = r.adjusted(0, pressOffset, 0, 0);
    const int n = 2;  // 2px stepped voxel corner notch

    // Soft outer hover / focus pixel aura around the stepped silhouette
    if (enabled && (hover > 0.03 || hasFocus)) {
        const qreal glowAlpha = qMax(hover * 0.55, hasFocus ? 0.35 : 0.0);
        QColor glow = pal.outerHoverBorder;
        glow.setAlphaF(glowAlpha);
        painter->fillPath(makeVoxelPath(slab.adjusted(-1, -1, 1, 1), n + 1), glow);
    }

    // 2px crisp dark voxel outline (no full rectangle fill - true stepped corners!)
    const QColor borderCol = enabled ? lerpColor(pal.outerBorder, pal.outerHoverBorder, hover * 0.6) : pal.outerBorder;
    painter->fillPath(makeVoxelPath(slab, n), borderCol);

    QRect inner = slab.adjusted(2, 2, -2, -2);
    if (inner.width() < 4 || inner.height() < 4) {
        painter->restore();
        return;
    }

    painter->save();
    painter->setClipPath(makeVoxelPath(inner, 1));

    // Bottom chunky 3D block extrusion lip
    QRect lipRect(inner.left(), inner.bottom() - bottomLip + 1, inner.width(), bottomLip);
    painter->fillRect(lipRect, pal.bottomBevel);
    // Subtle lighter pixel stripe on the bottom lip center
    if (bottomLip >= 3 && inner.width() > 8) {
        painter->fillRect(inner.left() + 2, lipRect.top(), inner.width() - 4, 1, pal.bottomFace.darker(135));
    }

    // Main face rect above the bottom lip
    QRect faceRect(inner.left(), inner.top(), inner.width(), inner.height() - bottomLip);
    if (faceRect.height() > 0) {
        const QColor topCol = lerpColor(pal.topFace, pal.topHoverFace, hover);
        const QColor botCol = lerpColor(pal.bottomFace, pal.bottomHoverFace, hover);
        QLinearGradient grad(faceRect.topLeft(), faceRect.bottomLeft());
        grad.setColorAt(0.0, topCol);
        grad.setColorAt(1.0, botCol);
        painter->fillRect(faceRect, grad);

        // Subtle Minecraft 4x4 voxel block texture dither inside the face
        const int texStep = 4;
        for (int ty = faceRect.top() + 3; ty < faceRect.bottom() - 1; ty += texStep) {
            for (int tx = faceRect.left() + 2; tx < faceRect.right() - 1; tx += texStep) {
                const int hash = ((tx / texStep) * 17 + (ty / texStep) * 31) & 3;
                if (hash == 0) {
                    painter->fillRect(tx, ty, 3, 3, QColor(255, 255, 255, enabled ? 11 : 4));
                } else if (hash == 2) {
                    painter->fillRect(tx, ty, 3, 3, QColor(0, 0, 0, enabled ? 14 : 6));
                }
            }
        }

        // Animated diagonal festive sheen on primary or hovered buttons
        if (enabled && (isPrimary || hover > 0.12)) {
            const qreal phase = UiAnimationManager::instance()->globalPhase();
            const qreal sweep = std::fmod(phase * 0.65, 2.2) - 0.5;
            const int sweepX = faceRect.left() + qRound(sweep * (faceRect.width() + faceRect.height()));
            const qreal sheenIntensity = isPrimary ? (0.12 + hover * 0.18) : (hover * 0.16);
            if (sheenIntensity > 0.01) {
                QPolygon poly;
                const int w = 28;
                poly << QPoint(sweepX, faceRect.top()) << QPoint(sweepX + w, faceRect.top())
                     << QPoint(sweepX + w - faceRect.height(), faceRect.bottom() + 1)
                     << QPoint(sweepX - faceRect.height(), faceRect.bottom() + 1);
                painter->setPen(Qt::NoPen);
                painter->setBrush(QColor(255, 255, 255, qRound(sheenIntensity * 255.0)));
                painter->drawPolygon(poly);
            }
        }

        // Top 3px chunky Minecraft inner highlight bevel
        const QColor topBev = enabled ? lerpColor(pal.topBevel, QColor(255, 255, 255), hover * 0.3) : pal.topBevel;
        painter->fillRect(faceRect.left(), faceRect.top(), faceRect.width(), qMin(3, faceRect.height()), topBev);
        // Bright pixel glint in top-left corner
        if (enabled && faceRect.width() > 10) {
            painter->fillRect(faceRect.left() + 1, faceRect.top(), 4, 2, QColor(255, 255, 255, isPrimary ? 130 : 85));
        }

        // Left & right 2px side bevels
        painter->fillRect(faceRect.left(), faceRect.top(), 2, faceRect.height(), pal.sideBevel);
        painter->fillRect(faceRect.right() - 1, faceRect.top(), 2, faceRect.height(), pal.bottomBevel);

        // Dynamic cursor-following specular spotlight when 3D tilt is active
        if (enabled && applyTiltLight && hover > 0.02) {
            const QPointF lightPos(faceRect.center().x() + tiltX * faceRect.width() * 0.45,
                                   faceRect.center().y() + tiltY * faceRect.height() * 0.45);
            const qreal lightRadius = qMax(42.0, faceRect.width() * 0.58);
            QRadialGradient spot(lightPos, lightRadius);
            QColor bright("#E6FFDE");
            bright.setAlphaF(0.28 * hover);
            QColor mid("#98F576");
            mid.setAlphaF(0.11 * hover);
            spot.setColorAt(0.0, bright);
            spot.setColorAt(0.55, mid);
            spot.setColorAt(1.0, Qt::transparent);
            painter->fillRect(faceRect, spot);
        }

        // Checked festive gold accent bar on the left edge
        if (checked && enabled) {
            painter->fillRect(faceRect.left() + 2, faceRect.top() + 3, 3, qMax(1, faceRect.height() - 6), QColor("#FFD166"));
        }
    }
    painter->restore();

    // Animated pixel corner brackets on hover
    if (enabled && hover > 0.08) {
        QColor br = pal.outerHoverBorder;
        br.setAlphaF(hover * 0.95);
        const int l = 4;
        painter->fillRect(slab.left() + 2, slab.top(), l, 2, br);
        painter->fillRect(slab.left(), slab.top() + 2, 2, l, br);
        painter->fillRect(slab.right() - 1 - l, slab.top(), l, 2, br);
        painter->fillRect(slab.right() - 1, slab.top() + 2, 2, l, br);
    }

    painter->restore();
}

void drawPixelArrowDown(QPainter* painter, const QRect& rect, const QColor& color)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    const int cx = rect.center().x();
    const int cy = rect.center().y();
    painter->fillRect(cx - 3, cy - 1, 7, 1, color);
    painter->fillRect(cx - 2, cy, 5, 1, color);
    painter->fillRect(cx - 1, cy + 1, 3, 1, color);
    painter->fillRect(cx, cy + 2, 1, 1, color);
    painter->restore();
}

}  // namespace

FestiveMinecraftStyle::FestiveMinecraftStyle(QStyle* style) : HintOverrideProxyStyle(style) {}

void FestiveMinecraftStyle::polish(QWidget* widget)
{
    HintOverrideProxyStyle::polish(widget);
    if (!widget)
        return;

    if (qobject_cast<QAbstractButton*>(widget) || qobject_cast<QTabBar*>(widget)) {
        widget->setAttribute(Qt::WA_Hover, true);
        if (UiAnimationManager::isTilt3DEnabled(widget)) {
            widget->setMouseTracking(true);
        }
    }
}

int FestiveMinecraftStyle::pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const
{
    if (metric == PM_ButtonShiftHorizontal)
        return 0;
    if (metric == PM_ButtonShiftVertical)
        return 2;
    if (metric == PM_ToolBarItemSpacing)
        return 4;
    if (metric == PM_ToolBarFrameWidth)
        return 4;
    return HintOverrideProxyStyle::pixelMetric(metric, option, widget);
}

QSize FestiveMinecraftStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const
{
    QSize sz = HintOverrideProxyStyle::sizeFromContents(type, option, size, widget);
    const ButtonTone tone = detectButtonTone(widget, option);
    if (type == CT_PushButton) {
        sz.rwidth() += 22;
        sz.rheight() = qMax(sz.height() + 10, tone == ButtonTone::PrimaryGreen ? 38 : 34);
    } else if (type == CT_ProgressBar) {
        sz.rheight() = qMax(sz.height(), 22);
    } else if (type == CT_ToolButton) {
        if (widget && !widget->property("mcFlat").toBool()) {
            const bool inWideBar = qobject_cast<const WideBar*>(widget->parentWidget()) != nullptr;
            sz.rwidth() += inWideBar ? 12 : 12;
            if (const auto* tbOpt = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
                if (tbOpt->features & (QStyleOptionToolButton::HasMenu | QStyleOptionToolButton::MenuButtonPopup)) {
                    sz.rwidth() += 20;
                }
            }
            if (inWideBar) {
                sz.rheight() = qMax(sz.height() + 4, tone == ButtonTone::PrimaryGreen ? 36 : 27);
            } else {
                sz.rheight() = qMax(sz.height() + 8, tone == ButtonTone::PrimaryGreen ? 40 : 32);
            }
        }
    }
    return sz;
}

void FestiveMinecraftStyle::drawPrimitive(PrimitiveElement element,
                                          const QStyleOption* option,
                                          QPainter* painter,
                                          const QWidget* widget) const
{
    if (element == PE_IndicatorCheckBox) {
        const bool enabled = option->state & State_Enabled;
        const bool hovered = (option->state & State_MouseOver) && enabled;
        const bool checked = option->state & State_On;
        const bool mixed = option->state & State_NoChange;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, false);
        QRect r = option->rect.adjusted(1, 1, -1, -1);
        const QColor borderCol = checked ? QColor("#6BE047") : (hovered ? QColor("#74E4FF") : QColor("#3B5F8F"));
        const QColor bgCol = !enabled ? QColor("#121A26") : (checked ? QColor("#3B9124") : (hovered ? QColor("#162842") : QColor("#0E192A")));
        painter->fillRect(r, borderCol);
        painter->fillRect(r.adjusted(1, 1, -1, -1), bgCol);

        if (checked) {
            // Crisp pixel-art checkmark
            const int cx = r.center().x();
            const int cy = r.center().y();
            const QColor ck = enabled ? QColor("#FFFFFF") : QColor("#9BB899");
            painter->fillRect(cx - 4, cy, 2, 2, ck);
            painter->fillRect(cx - 2, cy + 2, 2, 2, ck);
            painter->fillRect(cx, cy, 2, 2, ck);
            painter->fillRect(cx + 2, cy - 2, 2, 2, ck);
            painter->fillRect(cx + 3, cy - 4, 2, 2, ck);
        } else if (mixed) {
            painter->fillRect(r.left() + 4, r.center().y() - 1, qMax(2, r.width() - 8), 2, QColor("#DCEEFF"));
        }
        painter->restore();
        return;
    }

    HintOverrideProxyStyle::drawPrimitive(element, option, painter, widget);
}

void FestiveMinecraftStyle::paintCandyProgressBar(QPainter* painter,
                                                  const QRect& rect,
                                                  int minimum,
                                                  int maximum,
                                                  int value,
                                                  const QString& text,
                                                  bool textVisible,
                                                  const QFont& font,
                                                  bool inverted)
{
    if (!painter || rect.width() < 8 || rect.height() < 6)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    QRect r = rect.adjusted(1, 1, -1, -1);

    // Outer pixel border & inner frost rim
    painter->fillRect(r, QColor("#09101C"));
    const int rim = (r.height() >= 14) ? 2 : 1;
    if (rim == 2) {
        painter->fillRect(r.adjusted(1, 1, -1, -1), QColor("#21385A"));
    }
    QRect inner = r.adjusted(rim, rim, -rim, -rim);
    if (inner.width() <= 0 || inner.height() <= 0) {
        painter->restore();
        return;
    }

    // Deep winter night groove track with subtle top shadow & bottom highlight
    painter->fillRect(inner, QColor("#0F1A2C"));
    painter->fillRect(inner.left(), inner.top(), inner.width(), 1, QColor("#080E18"));
    if (inner.height() >= 6) {
        painter->fillRect(inner.left(), inner.bottom(), inner.width(), 1, QColor("#182A44"));
    }

    const int range = maximum - minimum;
    const bool indeterminate = (range <= 0);
    qreal frac = 0.0;
    if (!indeterminate) {
        frac = std::clamp(qreal(value - minimum) / qreal(range), 0.0, 1.0);
    }

    QRect fillRect = inner;
    if (indeterminate) {
        const qreal phase = std::fmod(UiAnimationManager::instance()->globalPhase() * 0.85, 2.0);
        const qreal pos = phase <= 1.0 ? phase : (2.0 - phase);
        const int segW = qMax(36, inner.width() / 3);
        const int segX = inner.left() + qRound(pos * qMax(0, inner.width() - segW));
        fillRect = QRect(segX, inner.top(), qMin(segW, inner.width()), inner.height());
    } else {
        const int fillW = qRound(inner.width() * frac);
        if (inverted) {
            fillRect = QRect(inner.right() - fillW + 1, inner.top(), fillW, inner.height());
        } else {
            fillRect.setWidth(fillW);
        }
    }

    if (fillRect.width() > 0) {
        painter->save();
        painter->setClipRect(fillRect);

        // Crisp 3x3 (or 2x2 for compact bars) pixel-art red & white candy-cane texture
        const int px = (inner.height() >= 12) ? 3 : 2;
        const int stripeBlocks = 4;  // 2 red + 2 white pixel blocks diagonally
        const int periodPx = stripeBlocks * px;
        const int animPx = qRound(std::fmod(UiAnimationManager::instance()->globalPhase() * 24.0, qreal(periodPx)));

        const int numRows = (inner.height() + px - 1) / px;
        const int startCol = ((fillRect.left() - inner.left() - animPx) / px) - 2;
        const int endCol = ((fillRect.right() - inner.left() - animPx) / px) + 2;

        const QColor cRedHi("#FF6E7C");
        const QColor cRedMid("#E32438");
        const QColor cRedDither("#CB192C");
        const QColor cRedDark("#961322");

        const QColor cWhiteHi("#FFFFFF");
        const QColor cWhiteMid("#F4F9FF");
        const QColor cWhiteDither("#DCEBFA");
        const QColor cWhiteDark("#B8CEE6");

        for (int row = 0; row < numRows; ++row) {
            const int y = inner.top() + row * px;
            const bool isTop = (row == 0);
            const bool isBottom = (row == numRows - 1) && (inner.height() >= px * 3);

            for (int col = startCol; col <= endCol; ++col) {
                const int x = inner.left() + animPx + col * px;
                const int diag = ((col + row) % stripeBlocks + stripeBlocks) % stripeBlocks;
                const bool isRed = diag < 2;
                const bool dither = ((col + row) & 1) != 0;

                QColor cellCol;
                if (isRed) {
                    cellCol = isTop ? cRedHi : (isBottom ? cRedDark : (dither ? cRedDither : cRedMid));
                } else {
                    cellCol = isTop ? cWhiteHi : (isBottom ? cWhiteDark : (dither ? cWhiteDither : cWhiteMid));
                }
                painter->fillRect(x, y, px, px, cellCol);
            }
        }

        // Sharp bright tip cap while filling
        if (!indeterminate && frac > 0.01 && frac < 0.995 && fillRect.width() >= 4) {
            const int capX = inverted ? fillRect.left() : (fillRect.right() - 1);
            painter->fillRect(capX, fillRect.top(), 2, fillRect.height(), QColor("#FFFFFF"));
        }

        painter->restore();
    }

    if (textVisible && !text.isEmpty()) {
        QFont f = font;
        f.setBold(true);
        painter->setFont(f);
        painter->setPen(QColor("#14070C"));
        for (const QPoint& off : { QPoint(-1, 0), QPoint(1, 0), QPoint(0, -1), QPoint(0, 1), QPoint(0, 2) }) {
            painter->drawText(inner.translated(off), Qt::AlignCenter, text);
        }
        painter->setPen(QColor("#FFFFFF"));
        painter->drawText(inner, Qt::AlignCenter, text);
    }

    painter->restore();
}

void FestiveMinecraftStyle::drawControl(ControlElement element,
                                        const QStyleOption* option,
                                        QPainter* painter,
                                        const QWidget* widget) const
{
    if (element == CE_PushButton) {
        const auto* btnOpt = qstyleoption_cast<const QStyleOptionButton*>(option);
        if (!btnOpt) {
            HintOverrideProxyStyle::drawControl(element, option, painter, widget);
            return;
        }
        drawControl(CE_PushButtonBevel, btnOpt, painter, widget);
        QStyleOptionButton labelOpt = *btnOpt;
        const bool enabled = btnOpt->state & State_Enabled;
        const bool sunken = btnOpt->state & (State_Sunken | State_On);
        const qreal press = qMax(UiAnimationManager::pressValue(widget), sunken ? 0.85 : 0.0);
        if (enabled && press > 0.01) {
            labelOpt.rect.translate(0, qRound(press * 2.0));
        }
        drawControl(CE_PushButtonLabel, &labelOpt, painter, widget);
        return;
    }

    if (element == CE_PushButtonBevel) {
        const auto* btnOpt = qstyleoption_cast<const QStyleOptionButton*>(option);
        if (!btnOpt) {
            HintOverrideProxyStyle::drawControl(element, option, painter, widget);
            return;
        }
        const bool enabled = btnOpt->state & State_Enabled;
        const bool hovered = (btnOpt->state & State_MouseOver) && enabled;
        const bool sunken = (btnOpt->state & State_Sunken) && enabled;
        const bool checked = btnOpt->state & State_On;
        const bool hasFocus = (btnOpt->state & State_HasFocus) && enabled;

        const qreal hover = qMax(UiAnimationManager::hoverValue(widget), hovered ? 1.0 : 0.0);
        const qreal press = qMax(UiAnimationManager::pressValue(widget), sunken ? 1.0 : 0.0);
        const ButtonTone tone = detectButtonTone(widget, btnOpt);
        const TonePalette pal = paletteForTone(tone, enabled, checked);
        drawMinecraftButtonSlab(painter, btnOpt->rect, pal, hover, press, enabled, checked, hasFocus, tone == ButtonTone::PrimaryGreen);
        return;
    }

    if (element == CE_PushButtonLabel) {
        const auto* btnOpt = qstyleoption_cast<const QStyleOptionButton*>(option);
        if (!btnOpt) {
            HintOverrideProxyStyle::drawControl(element, option, painter, widget);
            return;
        }
        const bool enabled = btnOpt->state & State_Enabled;
        const bool checked = btnOpt->state & State_On;
        const ButtonTone tone = detectButtonTone(widget, btnOpt);
        const TonePalette pal = paletteForTone(tone, enabled, checked);

        painter->save();
        QRect contentRect = btnOpt->rect.adjusted(10, 2, -10, -(tone == ButtonTone::PrimaryGreen ? 6 : 5));
        QFont f = btnOpt->fontMetrics.ascent() > 0 ? painter->font() : QFont();
        if (tone == ButtonTone::PrimaryGreen) {
            f.setBold(true);
            if (f.pointSize() > 0)
                f.setPointSize(f.pointSize() + 1);
            painter->setFont(f);
        }

        const QString cleanText = btnOpt->text;
        const int textFlags = Qt::AlignCenter | Qt::TextShowMnemonic | Qt::TextHideMnemonic;
        const QFontMetrics fm = painter->fontMetrics();
        const int textWidth = cleanText.isEmpty() ? 0 : fm.horizontalAdvance(QString(cleanText).remove('&'));
        const bool hasIcon = !btnOpt->icon.isNull();
        const int iconW = hasIcon ? btnOpt->iconSize.width() : 0;
        const int iconH = hasIcon ? btnOpt->iconSize.height() : 0;
        const int gap = (hasIcon && !cleanText.isEmpty()) ? 6 : 0;
        const int totalW = iconW + gap + textWidth;
        int startX = contentRect.left() + qMax(0, (contentRect.width() - totalW) / 2);

        if (hasIcon) {
            QRect iconRect(startX, contentRect.center().y() - iconH / 2 + 1, iconW, iconH);
            btnOpt->icon.paint(painter, iconRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled,
                               checked ? QIcon::On : QIcon::Off);
            startX += iconW + gap;
        }

        if (!cleanText.isEmpty()) {
            QRect textRect(startX, contentRect.top(), qMax(1, contentRect.right() - startX + 1), contentRect.height());
            if (hasIcon) {
                // Left-align text right next to the icon
                const int align = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic;
                if (enabled && pal.textShadow.alpha() > 0) {
                    painter->setPen(pal.textShadow);
                    painter->drawText(textRect.translated(0, 1), align, cleanText);
                }
                painter->setPen(pal.textColor);
                painter->drawText(textRect, align, cleanText);
            } else {
                if (enabled && pal.textShadow.alpha() > 0) {
                    painter->setPen(pal.textShadow);
                    painter->drawText(contentRect.translated(0, 1), textFlags, cleanText);
                }
                painter->setPen(pal.textColor);
                painter->drawText(contentRect, textFlags, cleanText);
            }
        }
        painter->restore();
        return;
    }

    if (element == CE_ProgressBar) {
        const auto* pbOpt = qstyleoption_cast<const QStyleOptionProgressBar*>(option);
        if (!pbOpt) {
            HintOverrideProxyStyle::drawControl(element, option, painter, widget);
            return;
        }
        paintCandyProgressBar(painter,
                              pbOpt->rect,
                              pbOpt->minimum,
                              pbOpt->maximum,
                              pbOpt->progress,
                              pbOpt->text,
                              pbOpt->textVisible,
                              painter->font(),
                              pbOpt->invertedAppearance);
        return;
    }

    if (element == CE_ProgressBarGroove || element == CE_ProgressBarContents || element == CE_ProgressBarLabel) {
        const auto* pbOpt = qstyleoption_cast<const QStyleOptionProgressBar*>(option);
        if (pbOpt && element == CE_ProgressBarGroove) {
            paintCandyProgressBar(painter,
                                  pbOpt->rect,
                                  pbOpt->minimum,
                                  pbOpt->maximum,
                                  pbOpt->progress,
                                  pbOpt->text,
                                  pbOpt->textVisible,
                                  painter->font(),
                                  pbOpt->invertedAppearance);
        }
        return;
    }

    HintOverrideProxyStyle::drawControl(element, option, painter, widget);
}

static void drawToolButtonSlabAndContent(QPainter* painter,
                                         const QStyleOptionToolButton* tbOpt,
                                         const QWidget* widget,
                                         const QRect& drawRect,
                                         const TonePalette& pal,
                                         qreal hover,
                                         qreal press,
                                         bool enabled,
                                         bool hovered,
                                         bool sunken,
                                         bool checked,
                                         bool hasFocus,
                                         ButtonTone tone,
                                         bool applyTiltLight = false,
                                         qreal tiltX = 0.0,
                                         qreal tiltY = 0.0)
{
    // Draw Minecraft slab background (for FlatCard, only draw slab when hovered/checked)
    if (tone != ButtonTone::FlatCard || hover > 0.02 || checked || sunken) {
        drawMinecraftButtonSlab(painter, drawRect, pal, hover, press, enabled, checked, hasFocus,
                                tone == ButtonTone::PrimaryGreen, applyTiltLight, tiltX, tiltY);
    }

    const bool hasMenuArrow = (tbOpt->features & QStyleOptionToolButton::MenuButtonPopup) ||
                              (tbOpt->subControls & QStyle::SC_ToolButtonMenu) ||
                              (tbOpt->features & QStyleOptionToolButton::HasMenu);

    const int pressShift = enabled ? qRound(press * ((tone == ButtonTone::PrimaryGreen ? 5 : 4) - 1)) : 0;
    QRect contentRect = drawRect.adjusted(8, 2 + pressShift, -8, -(tone == ButtonTone::PrimaryGreen ? 6 : 5) + pressShift);

    const int arrowZoneWidth = (tbOpt->features & QStyleOptionToolButton::MenuButtonPopup) ? 18 : 14;
    if (hasMenuArrow && contentRect.width() > arrowZoneWidth + 16) {
        QRect arrowRect(contentRect.right() - arrowZoneWidth + 2, contentRect.top(), arrowZoneWidth, contentRect.height());
        if (tbOpt->features & QStyleOptionToolButton::MenuButtonPopup) {
            painter->fillRect(arrowRect.left() - 2, contentRect.top() + 3, 1, qMax(1, contentRect.height() - 6),
                              QColor(255, 255, 255, enabled ? 40 : 18));
        }
        drawPixelArrowDown(painter, arrowRect, pal.textColor);
        contentRect.setRight(arrowRect.left() - 4);
    }

    painter->save();
    if (tone == ButtonTone::PrimaryGreen) {
        QFont f = painter->font();
        f.setBold(true);
        if (f.pointSize() > 0)
            f.setPointSize(f.pointSize() + 1);
        painter->setFont(f);
    }

    const bool showIcon = !tbOpt->icon.isNull() && tbOpt->toolButtonStyle != Qt::ToolButtonTextOnly;
    const bool showText = !tbOpt->text.isEmpty() && tbOpt->toolButtonStyle != Qt::ToolButtonIconOnly;
    const QString cleanText = tbOpt->text;
    const QIcon::Mode iconMode = enabled ? (hovered ? QIcon::Active : QIcon::Normal) : QIcon::Disabled;
    const QIcon::State iconState = checked ? QIcon::On : QIcon::Off;

    if (showIcon && showText && tbOpt->toolButtonStyle == Qt::ToolButtonTextUnderIcon) {
        const int iconH = tbOpt->iconSize.height();
        QRect iconRect(contentRect.left(), contentRect.top() + 2, contentRect.width(), iconH);
        tbOpt->icon.paint(painter, iconRect, Qt::AlignCenter, iconMode, iconState);
        QRect textRect(contentRect.left(), iconRect.bottom() + 2, contentRect.width(), contentRect.bottom() - iconRect.bottom() - 2);
        if (enabled && pal.textShadow.alpha() > 0) {
            painter->setPen(pal.textShadow);
            painter->drawText(textRect.translated(0, 1), Qt::AlignCenter | Qt::TextShowMnemonic, cleanText);
        }
        painter->setPen(pal.textColor);
        painter->drawText(textRect, Qt::AlignCenter | Qt::TextShowMnemonic, cleanText);
    } else if (showIcon && showText) {
        const int iconW = tbOpt->iconSize.width();
        const int iconH = tbOpt->iconSize.height();
        const int gap = 7;

        // Respect WideBar left-alignment hint when inside vertical instanceToolBar
        const bool alignLeft = widget && widget->property("_kde_toolButton_alignment").toInt() == Qt::AlignLeft;
        const QFontMetrics fm = painter->fontMetrics();
        const int textW = fm.horizontalAdvance(QString(cleanText).remove('&'));
        const int totalW = iconW + gap + textW;
        const int startX = alignLeft ? (contentRect.left() + 4)
                                     : (contentRect.left() + qMax(0, (contentRect.width() - totalW) / 2));

        QRect iconRect(startX, contentRect.center().y() - iconH / 2 + 1, iconW, iconH);
        tbOpt->icon.paint(painter, iconRect, Qt::AlignCenter, iconMode, iconState);

        QRect textRect(iconRect.right() + gap, contentRect.top(), qMax(1, contentRect.right() - iconRect.right() - gap + 1),
                       contentRect.height());
        const int flags = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic;
        if (enabled && pal.textShadow.alpha() > 0) {
            painter->setPen(pal.textShadow);
            painter->drawText(textRect.translated(0, 1), flags, cleanText);
        }
        painter->setPen(pal.textColor);
        painter->drawText(textRect, flags, cleanText);
    } else if (showIcon) {
        tbOpt->icon.paint(painter, contentRect, Qt::AlignCenter, iconMode, iconState);
    } else if (showText) {
        const int flags = Qt::AlignCenter | Qt::TextShowMnemonic;
        if (enabled && pal.textShadow.alpha() > 0) {
            painter->setPen(pal.textShadow);
            painter->drawText(contentRect.translated(0, 1), flags, cleanText);
        }
        painter->setPen(pal.textColor);
        painter->drawText(contentRect, flags, cleanText);
    }

    painter->restore();
}

void FestiveMinecraftStyle::drawComplexControl(ComplexControl control,
                                               const QStyleOptionComplex* option,
                                               QPainter* painter,
                                               const QWidget* widget) const
{
    if (control == CC_ToolButton) {
        const auto* tbOpt = qstyleoption_cast<const QStyleOptionToolButton*>(option);
        if (!tbOpt) {
            HintOverrideProxyStyle::drawComplexControl(control, option, painter, widget);
            return;
        }

        const bool enabled = tbOpt->state & State_Enabled;
        const bool hovered = (tbOpt->state & State_MouseOver) && enabled;
        const bool sunken = (tbOpt->state & State_Sunken) && enabled;
        const bool checked = tbOpt->state & State_On;
        const bool hasFocus = (tbOpt->state & State_HasFocus) && enabled;

        const qreal hover = qMax(UiAnimationManager::hoverValue(widget), hovered ? 1.0 : 0.0);
        const qreal press = qMax(UiAnimationManager::pressValue(widget), sunken ? 1.0 : 0.0);
        const ButtonTone tone = detectButtonTone(widget, tbOpt);
        const TonePalette pal = paletteForTone(tone, enabled, checked);

        const qreal tiltX = UiAnimationManager::tiltXValue(widget);
        const qreal tiltY = UiAnimationManager::tiltYValue(widget);
        const bool tiltActive = enabled && UiAnimationManager::isTilt3DEnabled(widget) &&
                                (hover > 0.01 || qAbs(tiltX) > 0.004 || qAbs(tiltY) > 0.004) &&
                                tbOpt->rect.width() >= 20 && tbOpt->rect.height() >= 16;

        if (!tiltActive) {
            drawToolButtonSlabAndContent(painter, tbOpt, widget, tbOpt->rect, pal, hover, press, enabled, hovered, sunken, checked,
                                         hasFocus, tone);
            return;
        }

        const qreal damp = 1.0 - press * 0.45;
        const qreal tx = tiltX * damp;
        const qreal ty = tiltY * damp;
        const qreal mag = qMin(1.0, std::hypot(tx, ty));

        // 1. Render crisp button face + icon + text onto 2x oversampled pixmap
        QRect localRect(QPoint(0, 0), tbOpt->rect.size());
        QRect cardRect = localRect.adjusted(4, 2, -4, -3);
        const qreal dpr = qMax(2.0, painter->device() ? painter->device()->devicePixelRatioF() * 2.0 : 2.0);
        QPixmap buf(qRound(tbOpt->rect.width() * dpr), qRound(tbOpt->rect.height() * dpr));
        buf.setDevicePixelRatio(dpr);
        buf.fill(Qt::transparent);
        {
            QPainter bp(&buf);
            bp.setFont(painter->font());
            drawToolButtonSlabAndContent(&bp, tbOpt, widget, cardRect, pal, hover, press, enabled, hovered, sunken, checked, hasFocus,
                                         tone, true, tx, ty);
        }

        // 2. Balanced, gentle 3D perspective transform (up=tilt back, down=tilt forward)
        const QPointF center = QRectF(tbOpt->rect).center();
        const qreal horizPerspective = qMax(205.0, qreal(tbOpt->rect.width()) * 1.25);
        const qreal vertPerspective = qMax(115.0, qreal(tbOpt->rect.height()) * 3.25);
        const qreal scale = 1.0 - 0.045 * qMax(mag, hover * 0.25);
        const qreal yawY = -tx * 9.5;
        const qreal pitchX = -ty * 18.0;

        QTransform xform;
        xform.translate(center.x(), center.y());
        xform.scale(scale, scale);
        xform.rotate(yawY, Qt::YAxis, horizPerspective);
        xform.rotate(pitchX, Qt::XAxis, vertPerspective);
        xform.translate(-center.x(), -center.y());

        // 3. Draw 3D drop shadow and symmetric extruded chamfered voxel walls in projected coordinates
        const QRectF globalCard(cardRect.translated(tbOpt->rect.topLeft()));
        const QRectF b = globalCard.adjusted(1.5, 1.5, -1.5, -1.5);
        constexpr qreal cCut = 2.0;
        QPolygonF chamferBox;
        chamferBox << QPointF(b.left() + cCut, b.top()) << QPointF(b.right() - cCut, b.top())
                   << QPointF(b.right(), b.top() + cCut) << QPointF(b.right(), b.bottom() - cCut)
                   << QPointF(b.right() - cCut, b.bottom()) << QPointF(b.left() + cCut, b.bottom())
                   << QPointF(b.left(), b.bottom() - cCut) << QPointF(b.left(), b.top() + cCut);

        const QPolygonF frontPoly = xform.map(chamferBox);
        const QPointF backShift(-tx * 2.2, -ty * 2.2 + 0.5);
        const QPolygonF backPoly = frontPoly.translated(backShift);
        const QPolygonF shadowPoly = backPoly.translated(-tx * 0.9, 1.4);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(4, 10, 4, qRound(95 * hover)));
        painter->drawPolygon(shadowPoly);

        const int vCount = frontPoly.size();
        for (int i = 0; i < vCount; ++i) {
            const int j = (i + 1) % vCount;
            QPolygonF sideQuad;
            sideQuad << frontPoly[i] << frontPoly[j] << backPoly[j] << backPoly[i];
            // Top edges slightly lighter than bottom/right edges for crisp 3D shading
            const QColor wallCol = (i == 0 || i >= 6) ? pal.bottomFace.darker(130) : pal.bottomBevel;
            painter->setBrush(wallCol);
            painter->drawPolygon(sideQuad);
        }
        painter->setBrush(pal.bottomBevel);
        painter->drawPolygon(backPoly);
        painter->restore();

        // 4. Blit tilted front block
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->setTransform(xform, true);
        painter->drawPixmap(tbOpt->rect.topLeft(), buf);
        painter->restore();
        return;
    }

    HintOverrideProxyStyle::drawComplexControl(control, option, painter, widget);
}
