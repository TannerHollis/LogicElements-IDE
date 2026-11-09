#include "stdafx.h"
#include "ThemeManager.h"
#include <QtWidgets/QApplication>
#include <QtCore/QSettings>

ThemeManager* ThemeManager::instance()
{
    static ThemeManager s_instance;
    return &s_instance;
}

ThemeManager::ThemeManager(QObject* parent)
    : QObject(parent)
{
    initPresets();
    m_currentTheme = defaultTheme();
}


bool ThemeManager::hasPreset(const QString& id) const
{
    if (id == "custom") return true;
    for (const auto& p : m_presets) {
        if (p.id == id) return true;
    }
    return false;
}

ThemeColors ThemeManager::preset(const QString& id) const
{
    if (id == "custom") {
        return loadCustomTheme();
    }
    for (const auto& p : m_presets) {
        if (p.id == id) return p;
    }
    return m_presets.isEmpty() ? ThemeColors() : m_presets.first();
}


void ThemeManager::applyTheme(const QString& presetId, QWidget* targetWindow)
{
    ThemeColors chosen;
    if (presetId == "custom") {
        chosen = loadCustomTheme();
    } else {
        chosen = preset(presetId);
    }
    m_currentTheme = chosen;
    AppSettings::setCurrentThemeId(chosen.id);

    QString css = generateStyleSheet(chosen);
    if (qApp) {
        qApp->setStyleSheet(css);
    }
    if (targetWindow) {
        targetWindow->setStyleSheet(css);
    }

    emit themeChanged(chosen);
}

void ThemeManager::applyCustomTheme(const ThemeColors& customColors, QWidget* targetWindow)
{
    ThemeColors colors = customColors;
    colors.id = "custom";
    colors.displayName = "Custom Theme";
    colors.isDark = colors.windowBg.lightness() < 128;
    m_currentTheme = colors;
    saveCustomTheme(colors);
    AppSettings::setCurrentThemeId("custom");

    QString css = generateStyleSheet(colors);
    if (qApp) {
        qApp->setStyleSheet(css);
    }
    if (targetWindow) {
        targetWindow->setStyleSheet(css);
    }

    emit themeChanged(colors);
}

QString ThemeManager::generateStyleSheet(const ThemeColors& c) const
{
    QString qss;
    QString winBg = c.windowBg.name();
    QString surfBg = c.surfaceBg.name();
    QString surfVarBg = c.surfaceVariantBg.name();
    QString accent = c.primaryAccent.name();
    QString accentHov = c.accentHover.name();
    QString border = c.borderColor.name();
    QString txtPrim = c.textPrimary.name();
    QString txtSec = c.textSecondary.name();
    QString statBg = c.statusBarBg.name();
    QString statTxt = c.statusBarText.name();
    QString selBg = c.selectionBg.name();

    // Dark/light contrast helpers
    QString btnText = c.isDark ? "#FFFFFF" : "#1F2328";
    QString tabInactiveText = txtSec;
    QString tabActiveText = c.isDark ? "#FFFFFF" : "#1F2328";
    QString hoverSurface = c.isDark ? c.surfaceVariantBg.lighter(120).name() : c.surfaceVariantBg.darker(108).name();
    QString pressedSurface = c.isDark ? c.windowBg.darker(110).name() : c.surfaceVariantBg.darker(118).name();

    qss += QString("QMainWindow { background-color: %1; color: %2; }\n").arg(winBg, txtPrim);
    
    // Menu bar & Menus
    qss += QString("QMenuBar { background-color: %1; color: %2; border-bottom: 1px solid %3; }\n").arg(surfVarBg, txtPrim, border);
    qss += QString("QMenuBar::item { background-color: transparent; padding: 4px 10px; color: %1; }\n").arg(txtPrim);
    qss += QString("QMenuBar::item:selected { background-color: %1; color: %2; border-radius: 2px; }\n").arg(hoverSurface, btnText);
    qss += QString("QMenuBar::item:pressed { background-color: %1; color: #FFFFFF; }\n").arg(accent);
    qss += QString("QMenu { background-color: %1; color: %2; border: 1px solid %3; padding: 4px; }\n").arg(surfBg, txtPrim, border);
    qss += QString("QMenu::item { padding: 5px 24px 5px 24px; color: %1; }\n").arg(txtPrim);
    qss += QString("QMenu::item:selected { background-color: %1; color: #FFFFFF; border-radius: 2px; }\n").arg(selBg);
    qss += QString("QMenu::separator { height: 1px; background-color: %1; margin: 4px 6px; }\n").arg(border);

    // ToolBar & Tool Buttons
    qss += QString("QToolBar { background-color: %1; border: none; border-bottom: 1px solid %2; spacing: 4px; padding: 4px; }\n").arg(surfBg, border);
    qss += QString("QToolBar::separator { background-color: %1; width: 1px; margin: 4px 5px; }\n").arg(border);
    qss += QString("QToolBar QToolButton { background-color: transparent; color: %1; border: 1px solid transparent; border-radius: 4px; padding: 3px 5px; margin: 1px; }\n").arg(txtPrim);
    qss += QString("QToolBar QToolButton:hover { background-color: %1; border: 1px solid %2; color: %3; }\n").arg(hoverSurface, border, btnText);
    qss += QString("QToolBar QToolButton:pressed { background-color: %1; border: 1px solid %2; }\n").arg(pressedSurface, accent);
    qss += QString("QToolBar QToolButton:checked { background-color: %1; border: 1px solid %2; color: #FFFFFF; }\n").arg(selBg, accent);
    qss += QString("QToolBar QToolButton:disabled { color: %1; }\n").arg(txtSec);
    qss += QString("QToolBar QPushButton { background-color: %1; color: %2; border: 1px solid %3; padding: 3px 10px; border-radius: 4px; font-size: 12px; }\n").arg(surfVarBg, txtPrim, border);
    qss += QString("QToolBar QPushButton:hover { background-color: %1; border-color: %2; }\n").arg(hoverSurface, border);
    qss += QString("QToolBar QPushButton:pressed { background-color: %1; color: #FFFFFF; }\n").arg(accent);
    qss += QString("QToolBar QComboBox { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 2px 8px; min-height: 22px; }\n").arg(surfVarBg, txtPrim, border);
    qss += QString("QToolBar QComboBox:hover { border: 1px solid %1; }\n").arg(accent);

    // Dock Widgets
    qss += QString("QDockWidget { background-color: %1; color: %2; font-weight: bold; }\n").arg(surfBg, txtPrim);
    qss += QString("QDockWidget::title { background-color: %1; padding: 6px; border-bottom: 1px solid %2; color: %3; }\n").arg(surfVarBg, border, txtPrim);
    qss += QString("QDockWidget::close-button, QDockWidget::float-button { background-color: transparent; border: none; padding: 2px; }\n");
    qss += QString("QDockWidget::close-button:hover, QDockWidget::float-button:hover { background-color: %1; border-radius: 3px; }\n").arg(hoverSurface);

    // Tabs
    qss += QString("QTabWidget::pane { background-color: %1; border: 1px solid %2; }\n").arg(winBg, border);
    qss += QString("QTabBar { background-color: %1; qproperty-drawBase: 0; }\n").arg(pressedSurface);
    qss += QString("QTabBar::tab { background-color: %1; color: %2; padding: 6px 28px 6px 14px; margin-right: 2px; border: 1px solid %3; border-bottom: none; border-top-left-radius: 3px; border-top-right-radius: 3px; }\n").arg(surfVarBg, tabInactiveText, border);
    qss += QString("QTabBar::tab:hover:!selected { background-color: %1; color: %2; }\n").arg(hoverSurface, txtPrim);
    qss += QString("QTabBar::tab:selected { background-color: %1; color: %2; border-top: 2px solid %3; }\n").arg(winBg, tabActiveText, accent);
    qss += QString("QTabBar::close-button { image: url(:/LogicElementsUI/resources/icons/close.png); subcontrol-position: right; subcontrol-origin: padding; right: 6px; width: 16px; height: 16px; padding: 1px; border-radius: 3px; background-color: transparent; }\n");
    qss += QString("QTabBar::close-button:hover { image: url(:/LogicElementsUI/resources/icons/close_white.png); background-color: rgba(255, 255, 255, 0.2); }\n");
    qss += QString("QTabBar::close-button:pressed { image: url(:/LogicElementsUI/resources/icons/close_white.png); background-color: rgba(255, 255, 255, 0.35); }\n");

    // Status Bar
    qss += QString("QStatusBar { background-color: %1; color: %2; border-top: 1px solid %3; }\n").arg(statBg, statTxt, border);
    qss += QString("QStatusBar::item { border: none; }\n");
    qss += QString("QStatusBar QLabel { color: %1; }\n").arg(statTxt);

    // Buttons
    qss += QString("QPushButton { background-color: %1; color: %2; border: 1px solid %3; padding: 4px 12px; border-radius: 3px; }\n").arg(surfVarBg, txtPrim, border);
    qss += QString("QPushButton:hover { background-color: %1; border-color: %2; }\n").arg(hoverSurface, accent);
    qss += QString("QPushButton:pressed { background-color: %1; color: #FFFFFF; }\n").arg(accent);
    qss += QString("QPushButton:disabled { background-color: %1; color: %2; border-color: %3; }\n").arg(surfBg, txtSec, border);

    // Inputs & Spinboxes
    qss += QString("QLineEdit { background-color: %1; color: %2; border: 1px solid %3; padding: 4px 6px; border-radius: 3px; }\n").arg(surfBg, txtPrim, border);
    qss += QString("QLineEdit:focus { border: 1px solid %1; }\n").arg(accent);
    qss += QString("QSpinBox, QDoubleSpinBox { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 3px 6px; }\n").arg(surfBg, txtPrim, border);
    qss += QString("QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid %1; }\n").arg(accent);

    // Comboboxes
    qss += QString("QComboBox { background-color: %1; color: %2; border: 1px solid %3; padding: 4px 6px; border-radius: 3px; }\n").arg(surfBg, txtPrim, border);
    qss += QString("QComboBox:focus { border: 1px solid %1; }\n").arg(accent);
    qss += QString("QComboBox QAbstractItemView { background-color: %1; color: %2; border: 1px solid %3; selection-background-color: %4; selection-color: #FFFFFF; }\n").arg(surfBg, txtPrim, border, selBg);

    // Text & Tables & Trees
    qss += QString("QTextEdit, QPlainTextEdit, QTableWidget, QTreeWidget, QListWidget { background-color: %1; color: %2; border: 1px solid %3; font-family: Consolas, monospace; }\n").arg(winBg, txtPrim, border);
    qss += QString("QHeaderView::section { background-color: %1; color: %2; padding: 4px; border: 1px solid %3; }\n").arg(surfVarBg, txtPrim, border);

    // Group Boxes & Dialogs
    qss += QString("QGroupBox { font-weight: bold; border: 1px solid %1; margin-top: 8px; padding-top: 8px; border-radius: 4px; color: %2; }\n").arg(border, accent);
    qss += QString("QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px; }\n");
    qss += QString("QDialog { background-color: %1; color: %2; }\n").arg(winBg, txtPrim);

    // Scrollbars
    qss += QString("QScrollBar:vertical { background-color: %1; width: 12px; margin: 0px; }\n").arg(winBg);
    qss += QString("QScrollBar::handle:vertical { background-color: %1; min-height: 20px; border-radius: 4px; margin: 2px; }\n").arg(border);
    qss += QString("QScrollBar::handle:vertical:hover { background-color: %1; }\n").arg(accent);
    qss += QString("QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }\n");
    qss += QString("QScrollBar:horizontal { background-color: %1; height: 12px; margin: 0px; }\n").arg(winBg);
    qss += QString("QScrollBar::handle:horizontal { background-color: %1; min-width: 20px; border-radius: 4px; margin: 2px; }\n").arg(border);
    qss += QString("QScrollBar::handle:horizontal:hover { background-color: %1; }\n").arg(accent);
    qss += QString("QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { height: 0px; }\n");

    // Checkboxes & Radiobuttons
    qss += QString("QCheckBox, QRadioButton { color: %1; spacing: 6px; padding: 2px 0px; }\n").arg(txtPrim);
    qss += QString("QCheckBox::indicator { width: 14px; height: 14px; border-radius: 3px; border: 1px solid %1; background-color: %2; }\n").arg(border, surfBg);
    qss += QString("QCheckBox::indicator:unchecked:hover { border: 1px solid %1; }\n").arg(accent);
    qss += QString("QCheckBox::indicator:checked { background-color: %1; border: 1px solid %1; border-radius: 3px; image: url(:/LogicElementsUI/resources/icons/check.svg); }\n").arg(accent);
    qss += QString("QRadioButton::indicator { width: 14px; height: 14px; border-radius: 7px; border: 1px solid %1; background-color: %2; }\n").arg(border, surfBg);
    qss += QString("QRadioButton::indicator:checked { background-color: %1; border: 3px solid %2; border-radius: 7px; }\n").arg(accent, surfBg);

    return qss;
}
