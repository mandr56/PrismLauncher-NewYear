// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "ITheme.h"

class NewYearTheme : public ITheme {
   public:
    ~NewYearTheme() override = default;

    void apply(bool initial) override;
    QString id() override;
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override;
    QString appStyleSheet() override;
    QString qtTheme() override { return QStringLiteral("Fusion"); }
    QPalette colorScheme() override;
    QColor fadeColor() override;
    double fadeAmount() override;

    static bool isActive();
    static void setActive(bool active);
    static QString minecraftFontFamily();
    static void restoreDefaultFont();
};
