// SPDX-License-Identifier: GPL-3.0-only
#include "NewYearTheme.h"

#include <QApplication>
#include <QDir>
#include <QFontDatabase>
#include <QObject>
#include <QStyleFactory>

#include "Application.h"
#include "FestiveMinecraftStyle.h"
#include "ui/widgets/UiAnimationManager.h"

namespace {
bool s_newYearThemeActive = false;
int s_fontId = -1;
QString s_minecraftFontFamily;
bool s_hasDefaultFont = false;
QFont s_defaultAppFont;
}

bool NewYearTheme::isActive()
{
    return s_newYearThemeActive;
}

void NewYearTheme::setActive(bool active)
{
    s_newYearThemeActive = active;
}

QString NewYearTheme::minecraftFontFamily()
{
    if (s_fontId < 0) {
        s_fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Monocraft.ttf"));
        QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Monocraft-Bold.ttf"));
        if (s_fontId >= 0) {
            const QStringList families = QFontDatabase::applicationFontFamilies(s_fontId);
            if (!families.isEmpty()) {
                s_minecraftFontFamily = families.first();
            }
        }
    }
    return s_minecraftFontFamily;
}

void NewYearTheme::restoreDefaultFont()
{
    if (s_hasDefaultFont) {
        QApplication::setFont(s_defaultAppFont);
    }
}

QString NewYearTheme::id()
{
    return QStringLiteral("newyear");
}

QString NewYearTheme::name()
{
    return QObject::tr("New Year (Minecraft Festive)");
}

QString NewYearTheme::tooltip()
{
    return QObject::tr("Modern winter festive theme with Minecraft-style buttons, smooth animations, snow, and breakable icicles.");
}

QPalette NewYearTheme::colorScheme()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor("#0E1726"));
    p.setColor(QPalette::WindowText, QColor("#EEF5FF"));
    p.setColor(QPalette::Base, QColor("#0A111D"));
    p.setColor(QPalette::AlternateBase, QColor("#121E31"));
    p.setColor(QPalette::ToolTipBase, QColor("#16263E"));
    p.setColor(QPalette::ToolTipText, QColor("#F4FAFF"));
    p.setColor(QPalette::Text, QColor("#ECF4FF"));
    p.setColor(QPalette::Button, QColor("#1E2F47"));
    p.setColor(QPalette::ButtonText, QColor("#EEF5FF"));
    p.setColor(QPalette::BrightText, QColor("#FF6B78"));
    p.setColor(QPalette::Link, QColor("#74E4FF"));
    p.setColor(QPalette::Highlight, QColor("#2D7FD3"));
    p.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    p.setColor(QPalette::PlaceholderText, QColor("#6E84A3"));
    return fadeInactive(p, fadeAmount(), fadeColor());
}

double NewYearTheme::fadeAmount()
{
    return 0.45;
}

QColor NewYearTheme::fadeColor()
{
    return QColor("#0E1726");
}

bool NewYearTheme::hasStyleSheet()
{
    return true;
}

QString NewYearTheme::appStyleSheet()
{
    const QString mcFamily = minecraftFontFamily();
    const QString fontRule = mcFamily.isEmpty()
                                 ? QString()
                                 : QStringLiteral(R"(
QWidget {
    font-family: "%1", "Segoe UI", sans-serif;
}
LogView, QPlainTextEdit#logView, QTextBrowser#logView {
    font-family: "Consolas", "Courier New", monospace;
}
)").arg(mcFamily);

    return fontRule + QStringLiteral(R"(
QMainWindow, QDialog {
    background-color: #0E1726;
    color: #EEF5FF;
}

QMenuBar {
    background-color: #0B121E;
    color: #DCE9FA;
    border-bottom: 1px solid #203452;
    padding: 2px 6px;
}
QMenuBar::item {
    background: transparent;
    padding: 5px 10px;
    border-radius: 4px;
}
QMenuBar::item:selected {
    background-color: #1D314E;
    color: #FFFFFF;
}

QMenu {
    background-color: #111D30;
    color: #EAF3FF;
    border: 1px solid #2B476E;
    border-radius: 6px;
    padding: 5px;
}
QMenu::item {
    padding: 6px 24px 6px 12px;
    border-radius: 4px;
}
QMenu::item:selected {
    background-color: #264B77;
    color: #FFFFFF;
}
QMenu::separator {
    height: 1px;
    background: #223857;
    margin: 4px 8px;
}

QToolBar {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #142136, stop:1 #0E1828);
    border: none;
    spacing: 4px;
    padding: 5px 7px;
}
QToolBar#mainToolBar {
    border-bottom: 1px solid #264066;
}
QToolBar#instanceToolBar {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #111D30, stop:1 #0C1524);
    border-left: 1px solid #233B5E;
    padding: 4px 6px;
    spacing: 3px;
}
QToolBar#newsToolBar {
    background: #0C1524;
    border-top: 1px solid #203452;
    padding: 3px 6px;
}
QToolBar::separator {
    background-color: #243C5E;
    width: 1px;
    height: 1px;
    margin: 4px 6px;
}

QStatusBar {
    background-color: #0A111D;
    color: #9CB4D4;
    border-top: 1px solid #1E324F;
    padding: 2px 8px;
}
QStatusBar::item {
    border: none;
}

QToolButton#changeIconButton {
    background-color: rgba(24, 40, 64, 150);
    border: 1px solid #2A466D;
    border-radius: 8px;
    padding: 6px;
}
QToolButton#changeIconButton:hover {
    border: 1px solid #74E4FF;
    background-color: rgba(34, 57, 90, 210);
}

EditableLabel QTextEdit, QWidget#nameLabel QTextEdit {
    background: transparent;
    border: none;
    padding: 0px;
    font-weight: 700;
    font-size: 12px;
    color: #F4FAFF;
}

QLineEdit, QTextEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background-color: #0B1320;
    color: #EEF5FF;
    border: 1px solid #263E61;
    border-radius: 5px;
    padding: 5px 8px;
    selection-background-color: #2D7FD3;
}
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
    border: 1px solid #74E4FF;
    background-color: #0E1829;
}
QComboBox::drop-down {
    border: none;
    width: 22px;
}
QComboBox QAbstractItemView {
    background-color: #101C2E;
    color: #EEF5FF;
    border: 1px solid #2B476E;
    selection-background-color: #264B77;
}

QGroupBox {
    background-color: rgba(17, 29, 48, 175);
    border: 1px solid #233958;
    border-radius: 8px;
    margin-top: 14px;
    padding: 12px 10px 10px 10px;
    font-weight: 600;
}
QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 12px;
    padding: 0 6px;
    color: #FFD166;
}

QTabWidget::pane {
    background-color: #101B2D;
    border: 1px solid #233958;
    border-radius: 6px;
    top: -1px;
}
QTabBar::tab {
    background-color: #142238;
    color: #9FB5D1;
    border: 1px solid #223654;
    border-bottom: none;
    border-top-left-radius: 5px;
    border-top-right-radius: 5px;
    padding: 6px 14px;
    margin-right: 3px;
}
QTabBar::tab:hover {
    background-color: #1C2F4C;
    color: #EEF5FF;
}
QTabBar::tab:selected {
    background-color: #1A2D49;
    color: #FFFFFF;
    border-color: #365987;
    border-top: 2px solid #52C438;
}

QTreeView, QListView, QTableView {
    background-color: #0B121E;
    alternate-background-color: #0F192A;
    color: #EAF3FF;
    border: 1px solid #203452;
    border-radius: 6px;
    outline: none;
}
QTreeView::item, QListView::item, QTableView::item {
    padding: 4px 6px;
    border-radius: 4px;
}
QTreeView::item:hover, QListView::item:hover {
    background-color: #182942;
}
QTreeView::item:selected, QListView::item:selected, QTableView::item:selected {
    background-color: #234770;
    color: #FFFFFF;
}
QHeaderView::section {
    background-color: #132034;
    color: #B9CDE8;
    border: none;
    border-right: 1px solid #203452;
    border-bottom: 1px solid #203452;
    padding: 5px 8px;
    font-weight: 600;
}

QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: rgba(70, 108, 158, 150);
    min-height: 28px;
    border-radius: 5px;
}
QScrollBar::handle:vertical:hover {
    background: rgba(116, 212, 255, 210);
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: none;
    height: 0px;
}
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: rgba(70, 108, 158, 150);
    min-width: 28px;
    border-radius: 5px;
}
QScrollBar::handle:horizontal:hover {
    background: rgba(116, 212, 255, 210);
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: none;
    width: 0px;
}

QToolTip {
    background-color: #132238;
    color: #F4FAFF;
    border: 1px solid #59B8E6;
    border-radius: 4px;
    padding: 4px 8px;
}

QCheckBox, QRadioButton {
    color: #EAF3FF;
    spacing: 8px;
}
QRadioButton::indicator {
    width: 14px;
    height: 14px;
    border: 1px solid #3B5F8F;
    border-radius: 8px;
    background-color: #0D1829;
}
QRadioButton::indicator:hover {
    border: 1px solid #74E4FF;
}
QRadioButton::indicator:checked {
    width: 8px;
    height: 8px;
    border: 4px solid #3D9426;
    border-radius: 8px;
    background-color: #E8FBFF;
}
)");
}

void NewYearTheme::apply(bool)
{
    s_newYearThemeActive = true;
    if (!s_hasDefaultFont) {
        s_defaultAppFont = QApplication::font();
        s_hasDefaultFont = true;
    }
    const QString mcFamily = minecraftFontFamily();
    if (!mcFamily.isEmpty()) {
        QFont mcFont(mcFamily, 9);
        mcFont.setStyleStrategy(QFont::PreferAntialias);
        QApplication::setFont(mcFont);
    }
    APPLICATION->setStyleSheet(QString());
    QApplication::setStyle(new FestiveMinecraftStyle(QStyleFactory::create(qtTheme())));
    QApplication::setPalette(colorScheme());
    APPLICATION->setStyleSheet(appStyleSheet());
    QDir::setSearchPaths("theme", searchPaths());
    UiAnimationManager::instance()->setEnabled(true);
}
