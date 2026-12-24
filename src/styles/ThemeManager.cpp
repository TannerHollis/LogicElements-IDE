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
    const ThemeColors chosen = preset(presetId);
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
        // The icons are drawn for dark themes. Their neutral grays stand for the colors of text and of the ground.
        svg.replace("#E0E0E0", t.textPrimary.name().toLatin1());
        svg.replace("#B0BEC5", t.textSecondary.name().toLatin1());
        svg.replace("#1E1E1E", t.windowBg.name().toLatin1());
        svg.replace("currentColor", t.textPrimary.name().toLatin1()); // QtSvg would draw it in black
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
