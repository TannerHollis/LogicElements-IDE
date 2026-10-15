#pragma once

#include "../Common.h"
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QList>
#include <QtGui/QColor>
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

    QList<ThemeColors> m_presets;
    ThemeColors m_currentTheme;
};
