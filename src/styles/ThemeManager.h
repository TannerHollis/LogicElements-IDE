#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QList>
#include <QtGui/QIcon>
#include <QtWidgets/QWidget>
#include "ThemeColors.h"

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

/// Say what a widget is, in words with a space between them. The style sheet (StyleSheet.cpp) draws each word, in the colors
/// of the current theme:
/// - a label's color: "muted", "accent", "problem", "warning", "success"
/// - its text: "title", "heading", "small", "tiny", "strong", "italic", "mono"
/// - a label in a box: "boxed" for a path or a value; "chip" for a small tag, also with "on" or "off"; "badge" for a state,
///   also with "info"; "notice" for a sentence that the user shouldn't miss. A chip and a badge take the color words too.
/// - a button: "small", or "close" for a flat x
void setRole(QWidget* widget, const char* role);

/// The style of a page or a tree that is a panel of its own: a surface with a thin border around it.
QString framedStyle(const ThemeColors& theme);
