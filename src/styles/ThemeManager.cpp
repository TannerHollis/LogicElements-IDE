#include "stdafx.h"
#include "ThemeManager.h"
#include "../settings/AppSettings.h"
#include <QtWidgets/QApplication>
#include <QtCore/QFile>
#include <QtCore/QSettings>
#include <QtGui/QIconEngine>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtSvg/QSvgRenderer>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleFactory>
#include <utility>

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

    styleApplication(chosen, targetWindow);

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

    styleApplication(colors, targetWindow);

    emit themeChanged(colors);
}

QString ThemeManager::generateStyleSheet(const ThemeColors& c) const
{
    // The look follows Vail: flat surfaces that differ by a shade, one-pixel rules between them, and the accent only for
    // what is focused, checked, or chosen. Widgets opt in to a variation with a property, such as role="muted".
    QString css = QStringLiteral(R"(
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
QLabel[role="title"] { font-size: 14px; font-weight: 600; }
QLabel[role="heading"] { color: @muted; font-weight: 600; }
QLabel[role="muted"] { color: @muted; }
QLabel[role="problem"] { color: @error; }
QLabel[role="warning"] { color: @warning; }
QLabel[role="success"] { color: @success; }
QRadioButton[role="title"], QCheckBox[role="heading"] { font-weight: 600; }
QFrame#rule { background-color: @border; border: none; }
QFrame#bar { background-color: @surface; border: none; border-bottom: 1px solid @border; }
QFrame#foot { background-color: @surface; border: none; border-top: 1px solid @border; }
QFrame#banner { background-color: @selection; border: none; border-left: 3px solid @warning; }
QFrame#banner QLabel { color: @chosen; }
QLabel#strip { background-color: @surface; border-top: 1px solid @border; color: @muted; padding: 8px 12px; }
QLabel#strip[role="problem"] { color: @error; }
QLabel#strip[role="warning"] { color: @warning; }
QLabel#strip[role="success"] { color: @success; }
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
QToolTip { background-color: @raised; color: @text; border: 1px solid @border; padding: 4px; }
)");
    const std::pair<QLatin1String, QColor> values[] = {
        {QLatin1String("@window"), c.windowBg},
        {QLatin1String("@surface"), c.surfaceBg},
        {QLatin1String("@raised"), c.surfaceVariantBg},
        {QLatin1String("@border"), c.borderColor},
        {QLatin1String("@text"), c.textPrimary},
        {QLatin1String("@muted"), c.textSecondary},
        {QLatin1String("@accent"), c.primaryAccent},
        {QLatin1String("@strong"), c.accentHover},
        {QLatin1String("@onaccent"), c.onAccent()},
        {QLatin1String("@selection"), c.selectionBg},
        {QLatin1String("@chosen"), c.onSelection()},
        {QLatin1String("@hover"), c.hover()},
        {QLatin1String("@field"), c.field()},
        {QLatin1String("@thumb"), c.isDark ? c.borderColor.lighter(125) : c.borderColor.darker(112)},
        {QLatin1String("@status"), c.statusBarBg},
        {QLatin1String("@onstatus"), c.statusBarText},
        {QLatin1String("@error"), c.error()},
        {QLatin1String("@warning"), c.warning()},
        {QLatin1String("@success"), c.success()},
    };
    for (const auto& [key, color] : values) css.replace(key, color.name());
    return css;
}

void ThemeManager::styleApplication(const ThemeColors& c, QWidget* targetWindow)
{
    if (qApp) {
        // Fusion draws what the style sheet leaves alone from the palette, so the two have to agree.
        if (!qApp->style() || qApp->style()->objectName().compare(QLatin1String("fusion"), Qt::CaseInsensitive) != 0) {
            QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
        }
        QPalette p;
        p.setColor(QPalette::Window, c.windowBg);
        p.setColor(QPalette::WindowText, c.textPrimary);
        p.setColor(QPalette::Base, c.field());
        p.setColor(QPalette::AlternateBase, c.surfaceBg);
        p.setColor(QPalette::Text, c.textPrimary);
        p.setColor(QPalette::PlaceholderText, c.textSecondary);
        p.setColor(QPalette::Button, c.surfaceVariantBg);
        p.setColor(QPalette::ButtonText, c.textPrimary);
        p.setColor(QPalette::ToolTipBase, c.surfaceVariantBg);
        p.setColor(QPalette::ToolTipText, c.textPrimary);
        p.setColor(QPalette::Highlight, c.selectionBg);
        p.setColor(QPalette::HighlightedText, c.onSelection());
        p.setColor(QPalette::Link, c.primaryAccent);
        for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
            p.setColor(QPalette::Disabled, role, c.textSecondary);
        }
        QApplication::setPalette(p);
        qApp->setStyleSheet(generateStyleSheet(c));
    }
    // The sheet of the application reaches every window. One on the window too would only be parsed twice.
    if (targetWindow && !targetWindow->styleSheet().isEmpty()) targetWindow->setStyleSheet(QString());
}

void setPrimary(QPushButton* button)
{
    if (!button) return;
    button->setProperty("primary", true);
    button->style()->unpolish(button); // a button box has looked at the style of its buttons already
    button->style()->polish(button);
}

void setRole(QWidget* widget, const char* role)
{
    if (!widget || widget->property("role").toString() == QLatin1String(role)) return;
    widget->setProperty("role", role);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

namespace {

/// Draws an SVG in the colors of the theme at the time of painting, so icons follow a change of theme by themselves.
class ThemedIconEngine : public QIconEngine
{
public:
    explicit ThemedIconEngine(const QString& path) : m_path(path) {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State) override
    {
        const ThemeColors& t = ThemeManager::instance()->currentTheme();
        if (m_svg.isEmpty()) {
            QFile file(m_path);
            if (file.open(QIODevice::ReadOnly)) m_svg = file.readAll();
        }
        QByteArray svg = m_svg;
        // The icons are drawn for dark themes. Their neutral gray stands for the color of text.
        svg.replace("#E0E0E0", t.textPrimary.name().toLatin1());
        svg.replace("#B0BEC5", t.textSecondary.name().toLatin1());
        QSvgRenderer renderer(svg);
        renderer.setAspectRatioMode(Qt::KeepAspectRatio);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        if (mode == QIcon::Disabled) painter->setOpacity(painter->opacity() * 0.32);
        renderer.render(painter, rect);
        painter->restore();
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pixmap(size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        paint(&painter, QRect(QPoint(0, 0), size), mode, state);
        return pixmap;
    }

    QIconEngine* clone() const override { return new ThemedIconEngine(*this); }

private:
    QString m_path;
    QByteArray m_svg;
};

} // namespace

QIcon themedIcon(const QString& name)
{
    return QIcon(new ThemedIconEngine(QStringLiteral(":/LogicElementsIDE/resources/icons/%1.svg").arg(name)));
}
