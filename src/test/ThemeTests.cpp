// The colors of the interface: the theme has them all, and they can be read
#include "stdafx.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include "../viewers/WaveformPlotWidget.h"
#include "TestSupport.h"
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QRegularExpression>
#include <QtGui/QPixmap>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace LogicElements {

namespace {

double luminance(const QColor& color)
{
    const auto linear = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

/// How well two colors tell apart: 1 for the same, 21 for black on white. Bold and large text needs 3.
double contrast(const QColor& a, const QColor& b)
{
    const double x = luminance(a), y = luminance(b);
    return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
}

/// Puts the theme back at the end of a test.
struct KeepTheme
{
    const QString id = ThemeManager::instance()->currentThemeId();
    ~KeepTheme() { ThemeManager::instance()->applyTheme(id); }
};

const Tone kTones[] = {Tone::Neutral, Tone::Info, Tone::Success, Tone::Warning, Tone::Error, Tone::Special};

} // namespace

/** A color that is written in a widget is wrong in the other theme. These files have a reason. */
TEST(ColorsComeFromTheTheme)
{
    if (!QFile::exists("src/styles/ThemeColors.cpp")) return; // not run from the repository

    struct Reason { const char* path; const char* why; };
    static const Reason kAllowed[] = {
        {"src/styles/", "the themes themselves"},
        {"src/elements/", "the colors of the elements are part of their definitions"},
        {"src/test/", "made-up colors"},
        {"src/boards/DefaultBoardProfiles.cpp", "the colors of the elements of the example boards"},
        {"src/nodes/CustomNodeDefinition.h", "the color of a new element of a board, saved with it"},
        {"src/compare/ComparisonReport.cpp", "a document to print, always light"},
        {"src/widgets/TitleBar.cpp", "the close button of a window on Windows, the same in every theme"},
    };
    // "#1E1E1E", and QColor(30, 144, 255). Grays are left out: a veil of white or black works on any color.
    static const QRegularExpression literal(R"(#[0-9A-Fa-f]{6}\b|QColor\((\d+), *(\d+), *(\d+)\b)");

    QStringList files;
    QDirIterator walk("src", {"*.cpp", "*.h"}, QDir::Files, QDirIterator::Subdirectories);
    while (walk.hasNext()) files << walk.next();
    for (const QString& name : QDir(".").entryList({"LogicElementsIDE*.cpp", "LogicElementsIDE*.h"}, QDir::Files)) files << name;

    QStringList found;
    for (const QString& path : files) {
        if (std::any_of(std::begin(kAllowed), std::end(kAllowed), [&](const Reason& r) { return path.startsWith(r.path); })) continue;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        for (int line = 1; !file.atEnd(); ++line) {
            const auto match = literal.match(QString::fromUtf8(file.readLine()));
            if (!match.hasMatch()) continue;
            if (!match.captured(1).isEmpty() && match.captured(1) == match.captured(2) && match.captured(2) == match.captured(3)) continue;
            found << QString("%1:%2 %3").arg(path).arg(line).arg(match.captured());
        }
    }
    TEST_ASSERT(files.size() > 100, "The sources were read");
    TEST_ASSERT(found.isEmpty(), "Take these colors from ThemeColors: " + found.join(", "));
}

TEST(ThemeTextCanBeRead)
{
    for (const ThemeColors& theme : ThemeManager::instance()->presets()) {
        TEST_ASSERT(contrast(theme.primaryAccent, theme.onAccent()) >= 3, QString("%1: text on the accent color").arg(theme.id));
        TEST_ASSERT(contrast(theme.selectionBg, theme.onSelection()) >= 3, QString("%1: text on a selection").arg(theme.id));
        for (const Tone tone : kTones) {
            TEST_ASSERT(contrast(theme.surfaceBg, theme.ink(tone)) >= 3, QString("%1: tone %2 on a panel").arg(theme.id).arg(int(tone)));
            TEST_ASSERT(contrast(theme.tint(tone), theme.textPrimary) >= 4.5, QString("%1: text in a callout of tone %2").arg(theme.id).arg(int(tone)));
            TEST_ASSERT(contrast(theme.fill(tone), theme.inkOn(theme.fill(tone))) >= 3, QString("A badge of tone %1").arg(int(tone)));
        }
    }
}

/** A word that the table of colors doesn't have comes out black. */
TEST(StyleSheetKnowsItsColors)
{
    ThemeManager* themes = ThemeManager::instance();
    const QString sheet = themes->generateStyleSheet(themes->preset("vs_dark"));
    TEST_ASSERT(sheet.contains("QLabel[role~=\"muted\"]"), "The sheet has the roles");
    TEST_ASSERT(!sheet.contains('@') && !sheet.contains("#000000"), "Every color word of the style sheet is in the table");
}

/** An icon that isn't drawn in the neutral colors of the others stays black. */
TEST(IconsShowInEveryTheme)
{
    const KeepTheme keep;
    for (const QString id : {QString("vs_dark"), QString("studio_light")}) {
        ThemeManager::instance()->applyTheme(id);
        const QColor ground = ThemeManager::instance()->currentTheme().surfaceBg;
        QStringList lost;
        QDirIterator icons(":/LogicElementsIDE/resources/icons", {"*.svg"});
        int count = 0;
        while (icons.hasNext()) {
            icons.next();
            const QString name = icons.fileInfo().completeBaseName();
            // The logo has its own ground, and the style sheet draws the others on a dark or a colored one
            if (QStringList{"app_icon", "check", "close", "close_white"}.contains(name)) continue;
            ++count;
            const QImage image = themedIcon(name).pixmap(32, 32).toImage();
            double best = 1;
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x) {
                    const QColor c = image.pixelColor(x, y);
                    if (c.alpha() > 200) best = qMax(best, contrast(c, ground));
                }
            }
            if (best < 2) lost << QString("%1 (%2)").arg(name).arg(best, 0, 'f', 1);
        }
        TEST_ASSERT(count > 20, "The icons are in the resources");
        TEST_ASSERT(lost.isEmpty(), QString("Icons that can't be seen in %1: %2").arg(id, lost.join(", ")));
    }
}

/** The padding of a normal button leaves no room for the x of a small one. */
TEST(SmallCloseButtonShowsItsX)
{
    const KeepTheme keep;
    ThemeManager::instance()->applyTheme("vs_dark");
    QPushButton button("x");
    button.setFixedSize(14, 14);
    const auto drawn = [&]() {
        const QImage image = button.grab().toImage();
        for (int y = 2; y < image.height() - 2; ++y) {
            for (int x = 2; x < image.width() - 2; ++x) if (image.pixel(x, y) != image.pixel(1, 1)) return true;
        }
        return false;
    };
    setRole(&button, "close");
    TEST_ASSERT(drawn(), "The x of a close button of 14 pixels can be seen");
}

/** A role gives a label its color, and a change of role changes it. */
TEST(RolesDrawLabels)
{
    const KeepTheme keep;
    for (const QString id : {QString("vs_dark"), QString("studio_light")}) {
        ThemeManager::instance()->applyTheme(id);
        const ThemeColors theme = ThemeManager::instance()->currentTheme();
        QWidget panel;
        QLabel label("Test", &panel);
        const auto inkOf = [&](const char* role) {
            setRole(&label, role);
            label.ensurePolished();
            return label.palette().color(label.foregroundRole());
        };
        TEST_ASSERT(inkOf("problem small") == theme.error(), id + ": a problem is in the error color");
        TEST_ASSERT(inkOf("muted small") == theme.textSecondary, id + ": a side note is muted");
        TEST_ASSERT(inkOf("badge success") == ThemeColors::inkOn(ThemeColors::fill(Tone::Success)), id + ": a badge has its own ink");
    }
}

TEST(CustomThemeStartsComplete)
{
    ThemeColors fresh;
    const ThemeColors dark = ThemeManager::instance()->preset("vs_dark");
    TEST_ASSERT(fresh.windowBg == dark.windowBg && fresh.textPrimary == dark.textPrimary && fresh.wireActive == dark.wireActive,
                "A new theme has the colors of the dark one until it gets its own");
}

/** The code after a table, and code without its last fence, used to be left out. */
TEST(MarkdownCodeAfterTable)
{
    const QString html = HelpManager::markdownToRichHtml("| a |\n|---|\n| 1 |\n```\nlast words", ThemeManager::instance()->preset("vs_dark"));
    TEST_ASSERT(html.contains("last words"), "Code that isn't closed is shown");
    TEST_ASSERT(html.indexOf("</table>") < html.indexOf("last words"), "The table ends before the code");
}

/** The legend shows each signal once, in its color, with whether it is visible. */
TEST(WaveformLegend)
{
    EventSignalData signal;
    signal.address = "%DIN0";
    signal.alias = "ESTOP";
    WaveformPlotWidget plot(1);
    plot.setAvailableSignals({signal}, 0);
    plot.addSignal("%DIN0");
    TEST_ASSERT(plot.signalColor("%DIN0") == PlotColors::trace(0), "The first trace has the first color");
    TEST_ASSERT(PlotColors::trace(0) != PlotColors::trace(1), "The next trace has another one");

    const auto shows = [&]() {
        QPushButton* last = nullptr;
        for (QPushButton* b : plot.findChildren<QPushButton*>("plotShow")) last = b;
        return last && last->isChecked() && last->text() == "Visible";
    };
    TEST_ASSERT(shows(), "The legend says that the signal is visible");
    plot.setSignalVisible("%DIN0", false);
    TEST_ASSERT(!shows(), "The legend says that the signal is hidden");
    plot.removeSignal("%DIN0");
    TEST_ASSERT(plot.findChildren<QPushButton*>("plotShow").isEmpty(), "A removed signal leaves the legend");
}

} // namespace LogicElements
