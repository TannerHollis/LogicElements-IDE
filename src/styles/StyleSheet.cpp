#include "stdafx.h"
#include "ThemeManager.h"
#include <QtCore/QHash>

// How the controls of the interface look. Everything that more than one window shows is here, written once; a widget says what
// it is with setRole(), setPrimary(), or its object name. A color is a word with an @, from the table at the end.

namespace {

// The look follows Vail: flat surfaces that differ by a shade, one-pixel rules between them, and the accent only for what is
// focused, checked, or chosen.
const char* const kStyleSheet = R"(
QMainWindow, QDialog { background-color: @window; color: @text; }
QMenuBar { background-color: @surface; color: @text; border: none; padding: 1px 4px; }
QMenuBar::item { padding: 5px 10px; border-radius: 4px; background-color: transparent; }
QMenuBar::item:selected { background-color: @hover; }
QMenuBar::item:pressed { background-color: @selection; color: @chosen; }
QMenu { background-color: @surface; color: @text; border: 1px solid @border; padding: 5px; }
QMenu::item { padding: 6px 28px 6px 10px; border-radius: 4px; }
QMenu::item:selected { background-color: @selection; color: @chosen; }
QMenu::item:disabled { color: @muted; background-color: transparent; }
QMenu::separator { height: 1px; background-color: @border; margin: 5px 6px; }
QMenu::icon { padding-left: 6px; }

QToolBar { background-color: @surface; border: none; border-bottom: 1px solid @border; padding: 4px 6px; spacing: 2px; }
QToolBar::separator { background-color: @border; width: 1px; margin: 5px 6px; }
QToolBar QToolButton { background-color: transparent; color: @text; border: 1px solid transparent; border-radius: 5px; padding: 4px; }
QToolBar QToolButton:hover { background-color: @hover; }
QToolBar QToolButton:pressed { background-color: @window; }
QToolBar QToolButton:checked { background-color: @selection; border-color: @accent; color: @chosen; }
QToolBar QToolButton:disabled { color: @muted; }
QToolBar QLabel { color: @muted; padding: 0 2px 0 4px; }
QToolBar QPushButton { padding: 3px 10px; }
QToolBar QComboBox { padding: 2px 8px; min-height: 20px; }

QDockWidget { color: @muted; font-weight: 600; }
QDockWidget::title { background-color: @surface; padding: 7px 10px; border-bottom: 1px solid @border; }
QDockWidget::close-button, QDockWidget::float-button { background-color: transparent; border: none; padding: 2px; }
QDockWidget::close-button:hover, QDockWidget::float-button:hover { background-color: @hover; border-radius: 3px; }
QMainWindow::separator { background-color: @border; width: 1px; height: 1px; }
QMainWindow::separator:hover { background-color: @accent; }

QTabWidget::pane { border: none; border-top: 1px solid @border; }
QTabBar { background-color: transparent; qproperty-drawBase: 0; }
QTabBar::tab { padding: 7px 14px; color: @muted; background-color: transparent; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:closable { padding-right: 28px; }
QTabBar::tab:hover { color: @text; }
QTabBar::tab:selected { color: @text; border-bottom-color: @accent; }
QTabBar::close-button { image: url(:/LogicElementsIDE/resources/icons/close.png); subcontrol-position: right; subcontrol-origin: padding; right: 6px; width: 16px; height: 16px; padding: 1px; border-radius: 3px; background-color: transparent; }
QTabBar::close-button:hover { background-color: @hover; }

QStatusBar { background-color: @status; color: @onstatus; border-top: 1px solid @border; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @onstatus; padding: 0 8px; }

QPushButton { background-color: @raised; color: @text; border: 1px solid @border; border-radius: 4px; padding: 5px 14px; }
QPushButton:hover { background-color: @hover; }
QPushButton:default { border-color: @accent; }
QPushButton:pressed { background-color: @window; }
QPushButton:checked { background-color: @selection; border-color: @accent; color: @chosen; }
QPushButton:disabled { color: @muted; }
QPushButton[primary="true"] { background-color: @accent; border-color: @accent; color: @onaccent; font-weight: 600; }
QPushButton[primary="true"]:hover { background-color: @strong; border-color: @strong; }
QToolButton[tool="true"] { background-color: transparent; color: @text; border: 1px solid transparent; border-radius: 5px; padding: 4px 8px; }
QToolButton[tool="true"]:hover { background-color: @hover; }
QToolButton[tool="true"]:checked { background-color: @selection; border-color: @accent; color: @chosen; }

QLineEdit, QAbstractSpinBox { background-color: @field; color: @text; border: 1px solid @border; border-radius: 4px; padding: 4px 6px; selection-background-color: @selection; selection-color: @chosen; }
QAbstractSpinBox { padding-right: 20px; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { subcontrol-origin: border; width: 18px; border: none; background-color: transparent; }
QAbstractSpinBox::up-button { subcontrol-position: top right; margin: 2px 2px 0 0; }
QAbstractSpinBox::down-button { subcontrol-position: bottom right; margin: 0 2px 2px 0; }
QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background-color: @hover; border-radius: 3px; }
QAbstractSpinBox::up-arrow { image: url(:/LogicElementsIDE/resources/icons/chevron_up.svg); width: 10px; height: 10px; }
QAbstractSpinBox::down-arrow { image: url(:/LogicElementsIDE/resources/icons/chevron.svg); width: 10px; height: 10px; }
QLineEdit:focus, QAbstractSpinBox:focus { border-color: @accent; }
QLineEdit:disabled, QAbstractSpinBox:disabled { color: @muted; background-color: @window; }
QLineEdit[error="true"] { border-color: @error; }
QComboBox { background-color: @field; color: @text; border: 1px solid @border; border-radius: 4px; padding: 4px 6px; }
QComboBox:focus, QComboBox:on { border-color: @accent; }
QComboBox:disabled { color: @muted; background-color: @window; }
QComboBox::drop-down { border: none; width: 20px; }
QComboBox::down-arrow { image: url(:/LogicElementsIDE/resources/icons/chevron.svg); width: 12px; height: 12px; }
QComboBox QAbstractItemView { background-color: @surface; color: @text; border: 1px solid @border; padding: 4px; selection-background-color: @selection; selection-color: @chosen; }

QCheckBox, QRadioButton { color: @text; spacing: 6px; padding: 2px 0; }
QCheckBox:disabled, QRadioButton:disabled { color: @muted; }
QCheckBox::indicator, QAbstractItemView::indicator { width: 14px; height: 14px; border: 1px solid @muted; border-radius: 3px; background-color: @field; }
QCheckBox::indicator:hover { border-color: @accent; }
QCheckBox::indicator:checked, QAbstractItemView::indicator:checked { background-color: @accent; border-color: @accent; image: url(:/LogicElementsIDE/resources/icons/check.svg); }
QRadioButton::indicator { width: 14px; height: 14px; border-radius: 8px; border: 1px solid @muted; background-color: @field; }
QRadioButton::indicator:checked { width: 8px; height: 8px; border: 4px solid @accent; background-color: @field; }
)" R"(
QAbstractItemView { background-color: @window; alternate-background-color: @surface; color: @text; border: none; selection-background-color: @selection; selection-color: @chosen; outline: none; }
QTreeView::item, QListView::item { padding: 4px 2px; }
QTreeView::item:hover, QListView::item:hover { background-color: @hover; }
QTreeView::item:selected, QListView::item:selected { background-color: @selection; color: @chosen; }
QHeaderView::section { background-color: @surface; color: @muted; border: none; border-bottom: 1px solid @border; padding: 6px 8px; font-weight: 600; }
QTableView { gridline-color: @border; }
QTableView::item { padding: 0 6px; }
QTableView::item:selected { background-color: @selection; color: @chosen; }
QTableCornerButton::section { background-color: @surface; border: none; }
QTextEdit, QPlainTextEdit { background-color: @window; color: @text; border: 1px solid @border; font-family: Consolas, monospace; selection-background-color: @selection; selection-color: @chosen; }

QGroupBox { font-weight: 600; color: @muted; border: none; margin-top: 26px; padding-top: 2px; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 0; top: 6px; padding: 0; background-color: transparent; }
QLabel[role~="chip"] { background-color: @raised; color: @text; border: 1px solid @border; border-radius: 3px; padding: 2px 4px; font-size: 10px; font-weight: bold; }
QLabel[role~="badge"] { background-color: @fillneutral; color: @onfill; border-radius: 3px; padding: 4px 10px; font-size: 11px; font-weight: bold; }
QLabel[role~="boxed"] { background-color: @surface; border: 1px solid @border; border-radius: 3px; padding: 3px 6px; }
QLabel[role~="notice"] { background-color: @notice; color: @text; border-left: 3px solid @warning; padding: 6px 10px; }
QLabel[role~="title"] { font-size: 14px; font-weight: 600; }
QLabel[role~="heading"] { color: @muted; font-weight: 600; }
QLabel[role~="small"] { font-size: 11px; }
QLabel[role~="tiny"] { font-size: 10px; }
QLabel[role~="strong"] { font-weight: bold; }
QLabel[role~="italic"] { font-style: italic; }
QLabel[role~="mono"] { font-family: Consolas, monospace; }
QLabel[role~="muted"] { color: @muted; }
QLabel[role~="accent"] { color: @accent; }
QLabel[role~="problem"] { color: @error; }
QLabel[role~="warning"] { color: @warning; }
QLabel[role~="success"] { color: @success; }
QLabel[role~="chip"][role~="on"] { border-color: @accent; }
QLabel[role~="chip"][role~="off"] { background-color: @surface; color: @muted; font-weight: normal; }
QLabel[role~="badge"][role~="info"] { background-color: @fillinfo; }
QLabel[role~="chip"][role~="success"], QLabel[role~="badge"][role~="success"] { background-color: @fillsuccess; border-color: @fillsuccess; color: @onfill; }
QLabel[role~="chip"][role~="warning"], QLabel[role~="badge"][role~="warning"] { background-color: @fillwarning; border-color: @fillwarning; color: @onfill; }
QLabel[role~="chip"][role~="problem"], QLabel[role~="badge"][role~="problem"] { background-color: @fillerror; border-color: @fillerror; color: @onfill; }
QRadioButton[role~="title"], QCheckBox[role~="heading"] { font-weight: 600; }
QPushButton[role~="small"] { font-size: 11px; padding: 4px 10px; }
QPushButton[role~="close"] { background-color: transparent; color: @muted; border: none; border-radius: 3px; padding: 0; font-weight: bold; }
QPushButton[role~="close"]:hover { background-color: @fillerror; color: @onfill; }
QFrame#rule { background-color: @border; border: none; }
QFrame#bar { background-color: @surface; border: none; border-bottom: 1px solid @border; }
QFrame#foot { background-color: @surface; border: none; border-top: 1px solid @border; }
QFrame#banner { background-color: @selection; border: none; border-left: 3px solid @warning; }
QFrame#banner QLabel { color: @chosen; }
QFrame#discoveryBanner { background-color: @raised; border: 1px solid @accent; border-radius: 4px; padding: 4px; }
QLabel#strip { background-color: @surface; border-top: 1px solid @border; color: @muted; padding: 8px 12px; }
QLabel#strip[role~="problem"] { color: @error; }
QLabel#strip[role~="warning"] { color: @warning; }
QLabel#strip[role~="success"] { color: @success; }
QSplitter::handle { background-color: @border; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }
QSplitter::handle:hover { background-color: @accent; }

QScrollBar:vertical { background-color: transparent; width: 13px; margin: 0; }
QScrollBar:horizontal { background-color: transparent; height: 13px; margin: 0; }
QScrollBar::handle { background-color: @thumb; border-radius: 4px; margin: 3px; }
QScrollBar::handle:vertical { min-height: 28px; }
QScrollBar::handle:horizontal { min-width: 28px; }
QScrollBar::handle:hover { background-color: @muted; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background-color: transparent; }
)" R"(
QWidget#plotLegend { background-color: @plotsurround; border-radius: 3px; }
QWidget#plotLegend QLabel { color: @plotlabel; font-size: 10px; }
QWidget#plotTrace { background-color: @plotgrid; border: 1px solid @plotframe; border-radius: 3px; }
QPushButton#plotSwatch { border: 1px solid @plotink; border-radius: 2px; }
QPushButton#plotShow { background-color: @plotframe; color: @plotlabel; border: none; border-radius: 2px; padding: 1px 4px; font-size: 9px; }
QPushButton#plotShow:checked { background-color: @fillinfo; color: @onfill; }

PerformanceBannerWidget { background-color: @notice; border-top: 1px solid @warning; border-bottom: 1px solid @warning; }
PerformanceBannerWidget QLabel#kind { color: @warning; border: 1px solid @warning; border-radius: 2px; padding: 1px 4px; }
PerformanceBannerWidget QPushButton#openSettingsBtn { background-color: @fillwarning; border-color: @fillwarning; color: @onfill; font-weight: 600; }
PerformanceBannerWidget QPushButton#openSettingsBtn:hover { background-color: @fillwarningdark; }
QToolTip { background-color: @raised; color: @text; border: 1px solid @border; padding: 4px; }
)";

QHash<QString, QColor> colorWords(const ThemeColors& c)
{
    const PlotColors plot = ThemeColors::plot();
    return {
        {"window", c.windowBg},
        {"surface", c.surfaceBg},
        {"raised", c.surfaceVariantBg},
        {"border", c.borderColor},
        {"text", c.textPrimary},
        {"muted", c.textSecondary},
        {"accent", c.primaryAccent},
        {"strong", c.accentHover},
        {"onaccent", c.onAccent()},
        {"selection", c.selectionBg},
        {"chosen", c.onSelection()},
        {"hover", c.hover()},
        {"field", c.field()},
        {"thumb", c.isDark ? c.borderColor.lighter(125) : c.borderColor.darker(112)},
        {"status", c.statusBarBg},
        {"onstatus", c.statusBarText},
        {"error", c.error()},
        {"warning", c.warning()},
        {"success", c.success()},
        {"notice", c.tint(Tone::Warning)},
        {"fillneutral", ThemeColors::fill(Tone::Neutral)},
        {"fillinfo", ThemeColors::fill(Tone::Info)},
        {"fillsuccess", ThemeColors::fill(Tone::Success)},
        {"fillwarning", ThemeColors::fill(Tone::Warning)},
        {"fillwarningdark", ThemeColors::fill(Tone::Warning).darker(120)},
        {"fillerror", ThemeColors::fill(Tone::Error)},
        {"onfill", ThemeColors::inkOn(ThemeColors::fill(Tone::Neutral))},
        {"plotsurround", plot.surround},
        {"plotgrid", plot.grid},
        {"plotframe", plot.frame},
        {"plotlabel", plot.label},
        {"plotink", plot.ink},
    };
}

} // namespace

QString ThemeManager::generateStyleSheet(const ThemeColors& c) const
{
    const QString sheet = QString::fromLatin1(kStyleSheet);
    const QHash<QString, QColor> words = colorWords(c);
    QString css;
    css.reserve(sheet.size());
    for (qsizetype at = 0; at < sheet.size();) {
        if (sheet[at] != '@') { css += sheet[at++]; continue; }
        qsizetype end = at + 1;
        while (end < sheet.size() && sheet[end].isLower()) ++end;
        const QString word = sheet.mid(at + 1, end - at - 1);
        Q_ASSERT(words.contains(word));
        css += words.value(word).name();
        at = end;
    }
    return css;
}

QString framedStyle(const ThemeColors& t)
{
    return QString("QAbstractScrollArea { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; }")
        .arg(t.surfaceBg.name(), t.textPrimary.name(), t.borderColor.name());
}
