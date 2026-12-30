// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "HintOverrideProxyStyle.h"

class FestiveMinecraftStyle : public HintOverrideProxyStyle {
    Q_OBJECT

   public:
    explicit FestiveMinecraftStyle(QStyle* style);

    void polish(QWidget* widget) override;
    void drawPrimitive(PrimitiveElement element,
                       const QStyleOption* option,
                       QPainter* painter,
                       const QWidget* widget = nullptr) const override;
    void drawControl(ControlElement element,
                     const QStyleOption* option,
                     QPainter* painter,
                     const QWidget* widget = nullptr) const override;
    void drawComplexControl(ComplexControl control,
                            const QStyleOptionComplex* option,
                            QPainter* painter,
                            const QWidget* widget = nullptr) const override;
    QSize sizeFromContents(ContentsType type,
                           const QStyleOption* option,
                           const QSize& size,
                           const QWidget* widget = nullptr) const override;
    int pixelMetric(PixelMetric metric,
                    const QStyleOption* option = nullptr,
                    const QWidget* widget = nullptr) const override;

    static void paintCandyProgressBar(QPainter* painter,
                                      const QRect& rect,
                                      int minimum,
                                      int maximum,
                                      int value,
                                      const QString& text,
                                      bool textVisible,
                                      const QFont& font,
                                      bool inverted = false);
};
