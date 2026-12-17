#pragma once

#include "../Common.h"
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QList>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtWidgets/QWidget>

struct ThemeColors
{
    QString id;
    QString displayName;
    QString description;
    bool isDark = true;

    // Window & Panels
    QColor windowBg;
    QColor surfaceBg;
    QColor surfaceVariantBg;
    QColor primaryAccent;
    QColor accentHover;
    QColor borderColor;
    QColor textPrimary;
    QColor textSecondary;

    // Canvas & Grid
    QColor canvasBg;
    QColor gridMinor;
    QColor gridMajor;
    QColor gridDot;

    // Status & Selection
    QColor statusBarBg;
    QColor statusBarText;
    QColor selectionBg;

    // Port & Connector Data Type Colors
    QColor pinBool = QColor("#E06C75");
    QColor pinInt = QColor("#61AFEF");
    QColor pinFloat = QColor("#98C379");
    QColor pinComplex = QColor("#C678DD");
    QColor wireActive = QColor("#E5C07B");

    /// Behind a control under the mouse.
    QColor hover() const { return isDark ? surfaceVariantBg.lighter(125) : surfaceVariantBg.darker(106); }
    /// Behind text that can be edited.
    QColor field() const { return isDark ? windowBg.darker(112) : surfaceBg; }
    /// Text on top of the accent color.
    QColor onAccent() const { return primaryAccent.lightnessF() > 0.6 ? QColor("#1F2328") : QColor(Qt::white); }
    /// Text on top of the selection color.
    QColor onSelection() const { return selectionBg.lightnessF() > 0.6 ? QColor("#1F2328") : QColor(Qt::white); }
    QColor error() const { return isDark ? QColor("#F14C4C") : QColor("#C72E2E"); }
    QColor warning() const { return isDark ? QColor("#CCA700") : QColor("#946B00"); }
    QColor success() const { return isDark ? QColor("#81C784") : QColor("#2E7D32"); }
};

class ThemeManager : public QObject
{
    Q_OBJECT

public:
    static ThemeManager* instance();

    const QList<ThemeColors>& presets() const { return m_presets; }
    ThemeColors preset(const QString& id) const;
    bool hasPreset(const QString& id) const;

    const ThemeColors& currentTheme() const { return m_currentTheme; }
    QString currentThemeId() const { return m_currentTheme.id; }

    void applyTheme(const QString& presetId, QWidget* targetWindow = nullptr);
    void applyCustomTheme(const ThemeColors& customColors, QWidget* targetWindow = nullptr);

    QString generateStyleSheet(const ThemeColors& colors) const;

    ThemeColors loadCustomTheme() const;
    void saveCustomTheme(const ThemeColors& colors);

    ThemeColors defaultTheme() const;

signals:
    void themeChanged(const ThemeColors& newTheme);

private:
    explicit ThemeManager(QObject* parent = nullptr);
    void initPresets();
    void styleApplication(const ThemeColors& colors, QWidget* targetWindow);

    QList<ThemeColors> m_presets;
    ThemeColors m_currentTheme;
};

/// An icon from resources/icons, without its extension, drawn in the colors of the current theme.
QIcon themedIcon(const QString& name);

/// Fill the button that a dialog is mostly there for with the accent color.
class QPushButton;
void setPrimary(QPushButton* button);

/// Change the role of a widget that is shown already: "muted", "problem", "warning", or "success".
void setRole(QWidget* widget, const char* role);
