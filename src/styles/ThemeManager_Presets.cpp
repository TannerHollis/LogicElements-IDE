#include "stdafx.h"
#include "ThemeManager.h"
#include "../settings/AppSettings.h"
#include <QtCore/QSettings>

void ThemeManager::initPresets()
{
    m_presets.clear();

    // 1. Visual Studio Dark (Default)
    {
        ThemeColors t;
        t.id = "vs_dark";
        t.displayName = "Visual Studio Dark (Default)";
        t.description = "Modern Visual Studio 2026 dark developer environment with crisp blue accents and balanced dark surfaces.";
        t.isDark = true;
        t.windowBg = QColor("#1E1E1E");
        t.surfaceBg = QColor("#252526");
        t.surfaceVariantBg = QColor("#2D2D30");
        t.primaryAccent = QColor("#007ACC");
        t.accentHover = QColor("#1C97EA");
        t.borderColor = QColor("#3E3E42");
        t.textPrimary = QColor("#E0E0E0");
        t.textSecondary = QColor("#9E9E9E");
        t.canvasBg = QColor("#242428");
        t.gridMinor = QColor("#3E4048");
        t.gridMajor = QColor("#606473");
        t.gridDot = QColor("#787E8E");
        t.statusBarBg = QColor("#007ACC");
        t.statusBarText = QColor("#FFFFFF");
        t.selectionBg = QColor("#094771");
        t.pinBool = QColor("#E06C75");
        t.pinInt = QColor("#61AFEF");
        t.pinFloat = QColor("#98C379");
        t.pinComplex = QColor("#C678DD");
        t.wireActive = QColor("#E5C07B");
        m_presets.append(t);
    }

    // 2. Visual Studio Blue / Slate
    {
        ThemeColors t;
        t.id = "vs_blue";
        t.displayName = "Visual Studio Blue";
        t.description = "Classic developer studio navy and slate blue palette with high-contrast UI elements.";
        t.isDark = true;
        t.windowBg = QColor("#1A2230");
        t.surfaceBg = QColor("#212C3D");
        t.surfaceVariantBg = QColor("#29384E");
        t.primaryAccent = QColor("#2979FF");
        t.accentHover = QColor("#5393FF");
        t.borderColor = QColor("#3B4E6B");
        t.textPrimary = QColor("#E2E8F0");
        t.textSecondary = QColor("#94A3B8");
        t.canvasBg = QColor("#1E2838");
        t.gridMinor = QColor("#36475E");
        t.gridMajor = QColor("#50698A");
        t.gridDot = QColor("#6B8BB5");
        t.statusBarBg = QColor("#1E50A2");
        t.statusBarText = QColor("#FFFFFF");
        t.selectionBg = QColor("#1A4B8C");
        t.pinBool = QColor("#F87171");
        t.pinInt = QColor("#60A5FA");
        t.pinFloat = QColor("#4ADE80");
        t.pinComplex = QColor("#C084FC");
        t.wireActive = QColor("#FBBF24");
        m_presets.append(t);
    }

    // 3. Cyberpunk Neon
    {
        ThemeColors t;
        t.id = "cyberpunk";
        t.displayName = "Cyberpunk Neon";
        t.description = "Futuristic neon synthwave aesthetic with glowing cyan accents, hot magenta status, and deep amethyst surfaces.";
        t.isDark = true;
        t.windowBg = QColor("#120E1F");
        t.surfaceBg = QColor("#1B162C");
        t.surfaceVariantBg = QColor("#251F3D");
        t.primaryAccent = QColor("#00F0FF");
        t.accentHover = QColor("#38F9D7");
        t.borderColor = QColor("#493B73");
        t.textPrimary = QColor("#F3E8FF");
        t.textSecondary = QColor("#A89EC4");
        t.canvasBg = QColor("#151024");
        t.gridMinor = QColor("#352954");
        t.gridMajor = QColor("#614B97");
        t.gridDot = QColor("#00F0FF");
        t.statusBarBg = QColor("#8E186D");
        t.statusBarText = QColor("#00F0FF");
        t.selectionBg = QColor("#4A1E5C");
        t.pinBool = QColor("#FF2E93");
        t.pinInt = QColor("#00F0FF");
        t.pinFloat = QColor("#38F9D7");
        t.pinComplex = QColor("#B537F2");
        t.wireActive = QColor("#FFE600");
        m_presets.append(t);
    }

    // 4. Nordic Frost
    {
        ThemeColors t;
        t.id = "nordic_frost";
        t.displayName = "Nordic Frost";
        t.description = "Cool Scandinavian palette inspired by arctic ice with glacial blue highlights and polar night surfaces.";
        t.isDark = true;
        t.windowBg = QColor("#242933");
        t.surfaceBg = QColor("#2E3440");
        t.surfaceVariantBg = QColor("#3B4252");
        t.primaryAccent = QColor("#88C0D0");
        t.accentHover = QColor("#81A1C1");
        t.borderColor = QColor("#4C566A");
        t.textPrimary = QColor("#ECEFF4");
        t.textSecondary = QColor("#D8DEE9");
        t.canvasBg = QColor("#232731");
        t.gridMinor = QColor("#3B4252");
        t.gridMajor = QColor("#5E81AC");
        t.gridDot = QColor("#88C0D0");
        t.statusBarBg = QColor("#434C5E");
        t.statusBarText = QColor("#ECEFF4");
        t.selectionBg = QColor("#4C566A");
        t.pinBool = QColor("#BF616A");
        t.pinInt = QColor("#81A1C1");
        t.pinFloat = QColor("#A3BE8C");
        t.pinComplex = QColor("#B48EAD");
        t.wireActive = QColor("#EBCB8B");
        m_presets.append(t);
    }

    // 5. Matrix Terminal
    {
        ThemeColors t;
        t.id = "matrix";
        t.displayName = "Matrix Terminal";
        t.description = "High-contrast phosphor green retro hacker terminal style with deep black grounds.";
        t.isDark = true;
        t.windowBg = QColor("#0B0F0B");
        t.surfaceBg = QColor("#121812");
        t.surfaceVariantBg = QColor("#1A241A");
        t.primaryAccent = QColor("#00FF66");
        t.accentHover = QColor("#33FF85");
        t.borderColor = QColor("#284228");
        t.textPrimary = QColor("#D0F5D0");
        t.textSecondary = QColor("#76A576");
        t.canvasBg = QColor("#0D130D");
        t.gridMinor = QColor("#1F331F");
        t.gridMajor = QColor("#366636");
        t.gridDot = QColor("#00FF66");
        t.statusBarBg = QColor("#132B13");
        t.statusBarText = QColor("#00FF66");
        t.selectionBg = QColor("#1B4A1B");
        t.pinBool = QColor("#00FF66");
        t.pinInt = QColor("#00CC99");
        t.pinFloat = QColor("#66FF99");
        t.pinComplex = QColor("#33CC66");
        t.wireActive = QColor("#CCFF33");
        m_presets.append(t);
    }

    // 6. Solarized Dark
    {
        ThemeColors t;
        t.id = "solarized_dark";
        t.displayName = "Solarized Dark";
        t.description = "Scientifically balanced teal palette engineered for reduced eye strain and balanced visual contrast.";
        t.isDark = true;
        t.windowBg = QColor("#00212B");
        t.surfaceBg = QColor("#073642");
        t.surfaceVariantBg = QColor("#0A4250");
        t.primaryAccent = QColor("#2AA198");
        t.accentHover = QColor("#268BD2");
        t.borderColor = QColor("#0E5263");
        t.textPrimary = QColor("#EEE8D5");
        t.textSecondary = QColor("#93A1A1");
        t.canvasBg = QColor("#002633");
        t.gridMinor = QColor("#094657");
        t.gridMajor = QColor("#146B82");
        t.gridDot = QColor("#2AA198");
        t.statusBarBg = QColor("#073642");
        t.statusBarText = QColor("#2AA198");
        t.selectionBg = QColor("#0E4B5C");
        t.pinBool = QColor("#DC322F");
        t.pinInt = QColor("#268BD2");
        t.pinFloat = QColor("#859900");
        t.pinComplex = QColor("#6C71C4");
        t.wireActive = QColor("#B58900");
        m_presets.append(t);
    }

    // 7. Studio Light
    {
        ThemeColors t;
        t.id = "studio_light";
        t.displayName = "Studio Light";
        t.description = "Crisp daylight theme designed for high-glare environments and clean documentation printing.";
        t.isDark = false;
        t.windowBg = QColor("#F5F6F8");
        t.surfaceBg = QColor("#FFFFFF");
        t.surfaceVariantBg = QColor("#EAECEF");
        t.primaryAccent = QColor("#0066CC");
        t.accentHover = QColor("#0052A3");
        t.borderColor = QColor("#D1D5DB");
        t.textPrimary = QColor("#1F2328");
        t.textSecondary = QColor("#57606A");
        t.canvasBg = QColor("#FAFBFC");
        t.gridMinor = QColor("#E1E4E8");
        t.gridMajor = QColor("#C6CBD1");
        t.gridDot = QColor("#8C959F");
        t.statusBarBg = QColor("#0066CC");
        t.statusBarText = QColor("#FFFFFF");
        t.selectionBg = QColor("#DDF4FF");
        t.pinBool = QColor("#CF222E");
        t.pinInt = QColor("#0969DA");
        t.pinFloat = QColor("#1A7F37");
        t.pinComplex = QColor("#8250DF");
        t.wireActive = QColor("#9A6700");
        m_presets.append(t);
    }
}

ThemeColors ThemeManager::defaultTheme() const
{
    return preset("vs_dark");
}

ThemeColors ThemeManager::loadCustomTheme() const
{
    ThemeColors def = preset("vs_dark");
    def.id = "custom";
    def.displayName = "Custom Theme";
    def.description = "User-customized color theme.";

    def.windowBg = QColor(AppSettings::customThemeColor("windowBg", def.windowBg.name()));
    def.surfaceBg = QColor(AppSettings::customThemeColor("surfaceBg", def.surfaceBg.name()));
    def.surfaceVariantBg = QColor(AppSettings::customThemeColor("surfaceVariantBg", def.surfaceVariantBg.name()));
    def.primaryAccent = QColor(AppSettings::customThemeColor("primaryAccent", def.primaryAccent.name()));
    def.accentHover = QColor(AppSettings::customThemeColor("accentHover", def.accentHover.name()));
    def.borderColor = QColor(AppSettings::customThemeColor("borderColor", def.borderColor.name()));
    def.textPrimary = QColor(AppSettings::customThemeColor("textPrimary", def.textPrimary.name()));
    def.textSecondary = QColor(AppSettings::customThemeColor("textSecondary", def.textSecondary.name()));
    def.canvasBg = QColor(AppSettings::customThemeColor("canvasBg", def.canvasBg.name()));
    def.gridMinor = QColor(AppSettings::customThemeColor("gridMinor", def.gridMinor.name()));
    def.gridMajor = QColor(AppSettings::customThemeColor("gridMajor", def.gridMajor.name()));
    def.gridDot = QColor(AppSettings::customThemeColor("gridDot", def.gridDot.name()));
    def.statusBarBg = QColor(AppSettings::customThemeColor("statusBarBg", def.statusBarBg.name()));
    def.statusBarText = QColor(AppSettings::customThemeColor("statusBarText", def.statusBarText.name()));
    def.selectionBg = QColor(AppSettings::customThemeColor("selectionBg", def.selectionBg.name()));
    def.pinBool = QColor(AppSettings::customThemeColor("pinBool", def.pinBool.name()));
    def.pinInt = QColor(AppSettings::customThemeColor("pinInt", def.pinInt.name()));
    def.pinFloat = QColor(AppSettings::customThemeColor("pinFloat", def.pinFloat.name()));
    def.pinComplex = QColor(AppSettings::customThemeColor("pinComplex", def.pinComplex.name()));
    def.wireActive = QColor(AppSettings::customThemeColor("wireActive", def.wireActive.name()));
    def.isDark = def.windowBg.lightness() < 128;
    return def;
}

void ThemeManager::saveCustomTheme(const ThemeColors& colors)
{
    AppSettings::setCustomThemeColor("windowBg", colors.windowBg.name());
    AppSettings::setCustomThemeColor("surfaceBg", colors.surfaceBg.name());
    AppSettings::setCustomThemeColor("surfaceVariantBg", colors.surfaceVariantBg.name());
    AppSettings::setCustomThemeColor("primaryAccent", colors.primaryAccent.name());
    AppSettings::setCustomThemeColor("accentHover", colors.accentHover.name());
    AppSettings::setCustomThemeColor("borderColor", colors.borderColor.name());
    AppSettings::setCustomThemeColor("textPrimary", colors.textPrimary.name());
    AppSettings::setCustomThemeColor("textSecondary", colors.textSecondary.name());
    AppSettings::setCustomThemeColor("canvasBg", colors.canvasBg.name());
    AppSettings::setCustomThemeColor("gridMinor", colors.gridMinor.name());
    AppSettings::setCustomThemeColor("gridMajor", colors.gridMajor.name());
    AppSettings::setCustomThemeColor("gridDot", colors.gridDot.name());
    AppSettings::setCustomThemeColor("statusBarBg", colors.statusBarBg.name());
    AppSettings::setCustomThemeColor("statusBarText", colors.statusBarText.name());
    AppSettings::setCustomThemeColor("selectionBg", colors.selectionBg.name());
    AppSettings::setCustomThemeColor("pinBool", colors.pinBool.name());
    AppSettings::setCustomThemeColor("pinInt", colors.pinInt.name());
    AppSettings::setCustomThemeColor("pinFloat", colors.pinFloat.name());
    AppSettings::setCustomThemeColor("pinComplex", colors.pinComplex.name());
    AppSettings::setCustomThemeColor("wireActive", colors.wireActive.name());
}

