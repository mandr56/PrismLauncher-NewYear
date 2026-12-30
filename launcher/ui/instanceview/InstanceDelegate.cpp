// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "InstanceDelegate.h"
#include <QApplication>
#include <QDebug>
#include <QPainter>
#include <QTextLayout>
#include <QTextOption>
#include <QtMath>
#include <array>
#include <cmath>

#include <QIcon>
#include <QTextEdit>
#include "BaseInstance.h"
#include "InstanceList.h"
#include "InstanceView.h"
#include "ui/widgets/UiAnimationManager.h"

// Origin: Qt
static void viewItemTextLayout(QTextLayout& textLayout, int lineWidth, qreal& height, qreal& widthUsed)
{
    height = 0;
    widthUsed = 0;
    textLayout.beginLayout();
    QString str = textLayout.text();
    while (true) {
        QTextLine line = textLayout.createLine();
        if (!line.isValid())
            break;
        if (line.textLength() == 0)
            break;
        line.setLineWidth(lineWidth);
        line.setPosition(QPointF(0, height));
        height += line.height();
        widthUsed = qMax(widthUsed, line.naturalTextWidth());
    }
    textLayout.endLayout();
}

ListViewDelegate::ListViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void drawSelectionRect(QPainter* painter, const QStyleOptionViewItem& option, const QRect& rect)
{
    if ((option.state & QStyle::State_Selected))
        painter->fillRect(rect, option.palette.brush(QPalette::Highlight));
    else {
        QColor backgroundColor = option.palette.color(QPalette::Window);
        backgroundColor.setAlpha(160);
        painter->fillRect(rect, QBrush(backgroundColor));
    }
}

void drawBadges(QPainter* painter, const QStyleOptionViewItem& option, BaseInstance* instance, QIcon::Mode mode, QIcon::State state)
{
    QList<QString> pixmaps;
    if (instance->isRunning()) {
        pixmaps.append("status-running");
    } else if (instance->hasCrashed() || instance->hasVersionBroken()) {
        pixmaps.append("status-bad");
    }

    static const int itemSide = 24;
    static const int spacing = 1;
    const int itemsPerRow = qMax(1, qFloor(double(option.rect.width() + spacing) / double(itemSide + spacing)));
    const int rows = qCeil((double)pixmaps.size() / (double)itemsPerRow);
    QListIterator<QString> it(pixmaps);
    painter->translate(option.rect.topLeft());
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < itemsPerRow; ++x) {
            if (!it.hasNext()) {
                return;
            }
            // FIXME: inject this.
            auto icon = QIcon::fromTheme(it.next());
            // opt.icon.paint(painter, iconbox, Qt::AlignCenter, mode, state);
            const QPixmap pixmap;
            // itemSide
            QRect badgeRect(option.rect.width() - x * itemSide + qMax(x - 1, 0) * spacing - itemSide,
                            y * itemSide + qMax(y - 1, 0) * spacing, itemSide, itemSide);
            icon.paint(painter, badgeRect, Qt::AlignCenter, mode, state);
        }
    }
    painter->translate(-option.rect.topLeft());
}

static void drawFrozenIconEffect(QPainter* painter,
                                 const QRect& iconRect,
                                 const QIcon& icon,
                                 QIcon::Mode mode,
                                 QIcon::State state,
                                 qreal progress,
                                 qreal flash)
{
    if (progress <= 0.01 || iconRect.width() < 16 || iconRect.height() < 16)
        return;

    constexpr int kGrid = 24;
    QImage iconImg(48, 48, QImage::Format_ARGB32_Premultiplied);
    iconImg.fill(Qt::transparent);
    {
        QPainter ip(&iconImg);
        icon.paint(&ip, QRect(0, 0, 48, 48), Qt::AlignCenter, mode, state);
    }

    std::array<std::array<bool, kGrid>, kGrid> opaque{};
    for (int gy = 0; gy < kGrid; ++gy) {
        const QRgb* row0 = reinterpret_cast<const QRgb*>(iconImg.constScanLine(gy * 2));
        const QRgb* row1 = reinterpret_cast<const QRgb*>(iconImg.constScanLine(gy * 2 + 1));
        for (int gx = 0; gx < kGrid; ++gx) {
            const int x0 = gx * 2;
            const int maxA = qMax(qMax(qAlpha(row0[x0]), qAlpha(row0[x0 + 1])), qMax(qAlpha(row1[x0]), qAlpha(row1[x0 + 1])));
            opaque[gy][gx] = (maxA >= 48);
        }
    }

    std::array<std::array<bool, kGrid>, kGrid> isEdge{};
    for (int gy = 0; gy < kGrid; ++gy) {
        for (int gx = 0; gx < kGrid; ++gx) {
            if (!opaque[gy][gx])
                continue;
            if (gx == 0 || gy == 0 || gx == kGrid - 1 || gy == kGrid - 1 || !opaque[gy - 1][gx] || !opaque[gy + 1][gx] ||
                !opaque[gy][gx - 1] || !opaque[gy][gx + 1]) {
                isEdge[gy][gx] = true;
            }
        }
    }

    QImage frost(kGrid, kGrid, QImage::Format_ARGB32_Premultiplied);
    frost.fill(Qt::transparent);

    const qreal waveR = progress * 1.20;
    const qreal sweepPos = (1.0 - flash) * 52.0 - 6.0;

    // 1. Interior freeze expanding from center + frosted edge outline
    for (int gy = 0; gy < kGrid; ++gy) {
        QRgb* dst = reinterpret_cast<QRgb*>(frost.scanLine(gy));
        for (int gx = 0; gx < kGrid; ++gx) {
            if (!opaque[gy][gx])
                continue;

            const qreal rNorm = std::hypot(gx - 11.5, gy - 11.5) / 14.0 + (((gx * 13 + gy * 29) & 3) * 0.036);
            if (rNorm > waveR)
                continue;

            QColor col;
            if (progress < 0.98 && rNorm >= waveR - 0.16) {
                col = QColor(238, 253, 255, 225);
            } else if (isEdge[gy][gx]) {
                const bool brightRim = ((gx + gy) & 1) == 0;
                col = brightRim ? QColor(224, 250, 255, 200) : QColor(126, 218, 255, 175);
            } else {
                const bool dither = ((gx + gy) & 1) == 0;
                const qreal coreFactor = std::clamp(0.85 - rNorm * 0.25, 0.55, 1.0);
                const int alpha = qRound((dither ? 64 : 40) * coreFactor);
                col = dither ? QColor(168, 236, 255, alpha) : QColor(102, 204, 252, alpha);
            }

            if (flash > 0.02) {
                const qreal diag = gx + gy;
                if (qAbs(diag - sweepPos) < 3.2) {
                    const int addA = qRound(flash * 160.0);
                    col = QColor(245, 254, 255, qMin(245, col.alpha() + addA));
                }
            }

            dst[gx] = qPremultiply(col.rgba());
        }
    }

    // 2. Crisp pixel-art ice cracks creeping inward from the icon edges
    const qreal crackFrac = std::clamp((progress - 0.18) / 0.75, 0.0, 1.0);
    if (crackFrac > 0.02) {
        static constexpr int kCrackCount = 8;
        static constexpr qreal kAngles[kCrackCount] = { -2.85, -2.10, -1.25, -0.35, 0.42, 1.18, 2.02, 2.78 };
        static constexpr int kLengths[kCrackCount] = { 6, 5, 7, 5, 6, 5, 7, 6 };

        auto paintCrackTexel = [&](int x, int y, const QColor& c) {
            if (x < 0 || y < 0 || x >= kGrid || y >= kGrid || !opaque[y][x])
                return;
            frost.setPixelColor(x, y, c);
        };

        for (int k = 0; k < kCrackCount; ++k) {
            // Locate edge texel along sector angle
            const qreal targetA = kAngles[k];
            int startX = -1;
            int startY = -1;
            qreal bestScore = -1e9;
            for (int gy = 0; gy < kGrid; ++gy) {
                for (int gx = 0; gx < kGrid; ++gx) {
                    if (!isEdge[gy][gx])
                        continue;
                    const qreal dx = gx - 11.5;
                    const qreal dy = gy - 11.5;
                    const qreal ang = std::atan2(dy, dx);
                    qreal diff = qAbs(ang - targetA);
                    if (diff > M_PI)
                        diff = 2.0 * M_PI - diff;
                    const qreal dist = std::hypot(dx, dy);
                    const qreal score = dist - diff * 18.0;
                    if (score > bestScore) {
                        bestScore = score;
                        startX = gx;
                        startY = gy;
                    }
                }
            }

            if (startX < 0)
                continue;

            const int steps = qMax(1, qRound(kLengths[k] * crackFrac));
            qreal curX = startX;
            qreal curY = startY;
            const qreal dirLen = qMax(1.0, std::hypot(11.5 - startX, 11.5 - startY));
            const qreal stepX = (11.5 - startX) / dirLen;
            const qreal stepY = (11.5 - startY) / dirLen;
            const qreal perpX = -stepY;
            const qreal perpY = stepX;

            for (int s = 0; s < steps; ++s) {
                const int px = std::clamp(qRound(curX), 0, kGrid - 1);
                const int py = std::clamp(qRound(curY), 0, kGrid - 1);
                paintCrackTexel(px + 1, py, QColor(58, 162, 232, 165));
                paintCrackTexel(px, py + 1, QColor(58, 162, 232, 165));
                paintCrackTexel(px, py, (s < steps - 1 || progress > 0.92) ? QColor(246, 253, 255, 240) : QColor(186, 244, 255, 230));

                // Side branch fork halfway along longer cracks
                if (s == 2 && steps >= 4) {
                    const int sideSign = (k % 2 == 0) ? 1 : -1;
                    const int bx1 = qRound(curX + perpX * sideSign * 1.1);
                    const int by1 = qRound(curY + perpY * sideSign * 1.1);
                    const int bx2 = qRound(curX + stepX * 0.9 + perpX * sideSign * 1.9);
                    const int by2 = qRound(curY + stepY * 0.9 + perpY * sideSign * 1.9);
                    paintCrackTexel(bx1, by1, QColor(225, 250, 255, 220));
                    if (s + 1 < steps) {
                        paintCrackTexel(bx2, by2, QColor(170, 236, 255, 195));
                    }
                }

                const qreal jag = ((s + k) % 2 == 0 ? 0.65 : -0.55);
                curX += stepX * 1.05 + perpX * jag;
                curY += stepY * 1.05 + perpY * jag;
            }
        }
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter->drawImage(iconRect, frost);
    painter->restore();
}

static QSize viewItemTextSize(const QStyleOptionViewItem* option)
{
    QStyle* style = option->widget ? option->widget->style() : QApplication::style();
    QTextOption textOption;
    textOption.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    QTextLayout textLayout;
    textLayout.setTextOption(textOption);
    textLayout.setFont(option->font);
    textLayout.setText(option->text);
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, option, option->widget) + 1;
    QRect bounds(0, 0, 100 - 2 * textMargin, 600);
    qreal height = 0, widthUsed = 0;
    viewItemTextLayout(textLayout, bounds.width(), height, widthUsed);
    const QSize size(qCeil(widthUsed), qCeil(height));
    return QSize(size.width() + 2 * textMargin, size.height());
}

void ListViewDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    painter->save();
    painter->setClipRect(opt.rect);

    opt.features |= QStyleOptionViewItem::WrapText;
    opt.text = index.data().toString();
    opt.textElideMode = Qt::ElideRight;
    opt.displayAlignment = Qt::AlignTop | Qt::AlignHCenter;

    QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();

    const int iconSize = 48;
    QRect iconbox = opt.rect;
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, 0, opt.widget) + 1;
    QRect textRect = opt.rect;
    QRect textHighlightRect = textRect;
    // clip the decoration on top, remove width padding
    textRect.adjust(textMargin, iconSize + textMargin + 5, -textMargin, 0);

    textHighlightRect.adjust(0, iconSize + 5, 0, 0);

    const bool festiveMode = UiAnimationManager::instance()->isEnabled();
    const bool isSelected = (opt.state & QStyle::State_Selected);
    const bool isHovered = (opt.state & QStyle::State_MouseOver);

    // draw background
    if (festiveMode) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        QRectF cardRect = QRectF(opt.rect).adjusted(1.5, 1.5, -1.5, -1.5);
        const qreal hoverAmt = isHovered && opt.widget ? opt.widget->property("_hoverAmount").toReal() : 0.0;

        QColor bgTop = isSelected ? QColor(42, 108, 42, 235) : QColor(18, 31, 52, 170 + qRound(hoverAmt * 55));
        QColor bgBot = isSelected ? QColor(28, 76, 30, 240) : QColor(13, 23, 39, 185 + qRound(hoverAmt * 50));
        QLinearGradient cardGrad(cardRect.topLeft(), cardRect.bottomLeft());
        cardGrad.setColorAt(0.0, bgTop);
        cardGrad.setColorAt(1.0, bgBot);

        QColor borderCol = isSelected ? QColor("#6BE047")
                                      : (isHovered ? QColor(124, 232, 255, 130 + qRound(hoverAmt * 110)) : QColor(44, 72, 110, 120));
        painter->setBrush(cardGrad);
        painter->setPen(QPen(borderCol, isSelected ? 1.8 : 1.1));
        painter->drawRoundedRect(cardRect, 7.0, 7.0);

        // Subtle snow/frost glint on the top edge of each card
        painter->setPen(QColor(220, 244, 255, isSelected ? 110 : (35 + qRound(hoverAmt * 55))));
        painter->drawLine(QPointF(cardRect.left() + 6, cardRect.top() + 1.5), QPointF(cardRect.right() - 6, cardRect.top() + 1.5));
        painter->restore();
    } else {
        drawSelectionRect(painter, opt, textHighlightRect);
    }

    // icon mode and state, also used for badges
    QIcon::Mode mode = QIcon::Normal;
    if (!(opt.state & QStyle::State_Enabled))
        mode = QIcon::Disabled;
    else if (opt.state & QStyle::State_Selected)
        mode = QIcon::Selected;
    QIcon::State state = opt.state & QStyle::State_Open ? QIcon::On : QIcon::Off;

    // draw the icon
    {
        iconbox.setHeight(iconSize);
        if (festiveMode) {
            iconbox.translate(0, 3);
        }
        opt.icon.paint(painter, iconbox, Qt::AlignCenter, mode, state);
        if (festiveMode && isSelected) {
            qreal freezeProgress = 1.0;
            qreal freezeFlash = 0.0;
            if (const auto* iv = qobject_cast<const InstanceView*>(opt.widget)) {
                const QString instId = index.data(InstanceList::InstanceIDRole).toString();
                iv->freezeStateForInstance(instId, freezeProgress, freezeFlash);
            }
            const QRect iconSquare(iconbox.left() + (iconbox.width() - iconSize) / 2, iconbox.top(), iconSize, iconSize);
            drawFrozenIconEffect(painter, iconSquare, opt.icon, mode, state, freezeProgress, freezeFlash);
        }
    }
    // set the text colors
    QPalette::ColorGroup cg = opt.state & QStyle::State_Enabled ? QPalette::Normal : QPalette::Disabled;
    if (cg == QPalette::Normal && !(opt.state & QStyle::State_Active))
        cg = QPalette::Inactive;
    if (opt.state & QStyle::State_Selected) {
        painter->setPen(opt.palette.color(cg, QPalette::HighlightedText));
    } else {
        painter->setPen(opt.palette.color(cg, QPalette::Text));
    }

    // draw the text
    QTextOption textOption;
    textOption.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    textOption.setTextDirection(opt.direction);
    textOption.setAlignment(QStyle::visualAlignment(opt.direction, opt.displayAlignment));
    QTextLayout textLayout;
    textLayout.setTextOption(textOption);
    textLayout.setFont(opt.font);
    textLayout.setText(opt.text);

    qreal width, height;
    viewItemTextLayout(textLayout, textRect.width(), height, width);

    const int lineCount = textLayout.lineCount();

    const QRect layoutRect = QStyle::alignedRect(opt.direction, opt.displayAlignment, QSize(textRect.width(), int(height)), textRect);
    const QPointF position = layoutRect.topLeft();
    for (int i = 0; i < lineCount; ++i) {
        const QTextLine line = textLayout.lineAt(i);
        line.draw(painter, position);
    }

    // FIXME: this really has no business of being here. Make generic.
    auto instance = (BaseInstance*)index.data(InstanceList::InstancePointerRole).value<void*>();
    if (instance) {
        drawBadges(painter, opt, instance, mode, state);
    }

    painter->restore();
}

QSize ListViewDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.features |= QStyleOptionViewItem::WrapText;
    opt.text = index.data().toString();
    opt.textElideMode = Qt::ElideRight;
    opt.displayAlignment = Qt::AlignTop | Qt::AlignHCenter;

    QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &option, opt.widget) + 1;
    int height = 48 + textMargin * 2 + 5;  // TODO: turn constants into variables
    QSize szz = viewItemTextSize(&opt);
    height += szz.height();
    // FIXME: maybe the icon items could scale and keep proportions?
    QSize sz(100, height);
    return sz;
}

class NoReturnTextEdit : public QTextEdit {
    Q_OBJECT
   public:
    explicit NoReturnTextEdit(QWidget* parent) : QTextEdit(parent)
    {
        setTextInteractionFlags(Qt::TextEditorInteraction);
        setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
    }
    bool event(QEvent* event) override
    {
        auto eventType = event->type();
        if (eventType == QEvent::KeyPress || eventType == QEvent::KeyRelease) {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
            auto key = keyEvent->key();
            if ((key == Qt::Key_Return || key == Qt::Key_Enter) && eventType == QEvent::KeyPress) {
                emit editingDone();
                return true;
            }
            if (key == Qt::Key_Tab) {
                return true;
            }
        }
        return QTextEdit::event(event);
    }
   signals:
    void editingDone();
};

void ListViewDelegate::updateEditorGeometry(QWidget* editor,
                                            const QStyleOptionViewItem& option,
                                            [[maybe_unused]] const QModelIndex& index) const
{
    const int iconSize = 48;
    QRect textRect = option.rect;
    textRect.adjust(0, iconSize + 5, 0, 0);
    editor->setGeometry(textRect);
}

void ListViewDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    auto text = index.data(Qt::EditRole).toString();
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    realEditor->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    realEditor->append(text);
    realEditor->selectAll();
    realEditor->document()->clearUndoRedoStacks();
}

void ListViewDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    QString text = realEditor->toPlainText();
    const auto before = model->data(index).toString();
    if (model->setData(index, text)) {
        emit textChanged(before, model->data(index).toString());
    }
}

QWidget* ListViewDelegate::createEditor(QWidget* parent,
                                        [[maybe_unused]] const QStyleOptionViewItem& option,
                                        [[maybe_unused]] const QModelIndex& index) const
{
    auto editor = new NoReturnTextEdit(parent);
    connect(editor, &NoReturnTextEdit::editingDone, this, &ListViewDelegate::editingDone);
    return editor;
}

void ListViewDelegate::editingDone()
{
    NoReturnTextEdit* editor = qobject_cast<NoReturnTextEdit*>(sender());
    emit commitData(editor);
    emit closeEditor(editor);
}

#include "InstanceDelegate.moc"
