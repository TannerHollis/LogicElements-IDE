#include "stdafx.h"
#include "ThemeColors.h"
#include <cmath>
#include <iterator>

QColor faded(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

QColor mixed(const QColor& ground, const QColor& color, double amount)
{
    const auto mix = [amount](int from, int to) { return qRound(from + (to - from) * amount); };
    return QColor(mix(ground.red(), color.red()), mix(ground.green(), color.green()), mix(ground.blue(), color.blue()));
}

QColor ThemeColors::inkOn(const QColor& background)
{
    // By how bright it looks to the eye: a neon green and a deep blue can have the same lightness. White needs a contrast of 3.
    const auto linear = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    const double luminance = 0.2126 * linear(background.redF()) + 0.7152 * linear(background.greenF()) + 0.0722 * linear(background.blueF());
    return luminance > 0.3 ? QColor("#1F2328") : QColor("#FFFFFF");
}

QColor ThemeColors::moduleCanvas() const
{
    return isDark ? canvasBg.darker(120) : QColor("#F0EBF5");
}

QColor ThemeColors::highlight() const
{
    return isDark ? QColor("#28558C") : QColor("#C3DEFA");
}

QColor ThemeColors::ink(Tone tone) const
{
    switch (tone) {
    case Tone::Neutral: break;
    case Tone::Info: return isDark ? QColor("#4FC1FF") : QColor("#0277BD");
    case Tone::Success: return isDark ? QColor("#81C784") : QColor("#2E7D32");
    case Tone::Warning: return isDark ? QColor("#CCA700") : QColor("#946B00");
    case Tone::Error: return isDark ? QColor("#F14C4C") : QColor("#C72E2E");
    case Tone::Special: return isDark ? QColor("#CE93D8") : QColor("#7B1FA2");
    }
    return textSecondary;
}

QColor ThemeColors::fill(Tone tone)
{
    switch (tone) {
    case Tone::Neutral: break;
    case Tone::Info: return QColor("#0E639C");
    case Tone::Success: return QColor("#2E7D32");
    case Tone::Warning: return QColor("#D97706");
    case Tone::Error: return QColor("#D32F2F");
    case Tone::Special: return QColor("#6A1B9A");
    }
    return QColor("#6C757D");
}

QColor ThemeColors::tint(Tone tone) const
{
    return isDark ? mixed(windowBg.darker(150), ink(tone), 0.12) : mixed(surfaceBg, ink(tone), 0.10);
}

QColor ThemeColors::pin(const QString& type) const
{
    if (type.contains("Float")) return pinFloat;
    if (type.contains("Int")) return pinInt;
    if (type.contains("Complex")) return pinComplex;
    return pinBool;
}

PlotColors ThemeColors::plot()
{
    PlotColors p;
    p.surround = QColor("#1E1E21");
    p.background = QColor("#18181B");
    p.grid = QColor("#2A2A30");
    p.frame = QColor("#38383F");
    p.label = QColor("#80808E");
    p.ink = QColor("#EDEDED");
    p.crosshair = QColor("#BEBEBE");
    p.curve = QColor("#4EC9B0");
    p.second = QColor("#F5A623");
    p.reference = QColor("#DCB450");
    p.point = QColor("#DCDCAA");
    p.trip = QColor("#E65050");
    p.block = QColor("#64C8DC");
    return p;
}

QColor PlotColors::trace(int n)
{
    static const QColor traces[] = {
        QColor("#00E5FF"), // Cyan
        QColor("#FFEA00"), // Yellow
        QColor("#00E676"), // Emerald Green
        QColor("#FF9100"), // Orange
        QColor("#F50057"), // Magenta
        QColor("#AEEA00"), // Lime
        QColor("#D500F9"), // Purple
        QColor("#40C4FF")  // Light Blue
    };
    return traces[n % int(std::size(traces))];
}

MarkColors ThemeColors::marks() const
{
    MarkColors m;
    m.sequence = QColor("#FFAA00");
    m.trigger = QColor("#00E676");
    m.record = QColor("#BA68C8");
    // Into the sheet, not into the dark: on a light theme a shadow would make the others stand out
    m.fade = isDark ? QColor(15, 15, 15, 150) : faded(canvasBg, 170);
    return m;
}
