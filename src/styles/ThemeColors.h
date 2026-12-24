#pragma once

#include <QtCore/QString>
#include <QtGui/QColor>

/// What a colored text, badge, or box says.
enum class Tone { Neutral, Info, Success, Warning, Error, Special };

/// The colors of graphs. They have a dark screen in every theme, like an oscilloscope: the colors of the traces are saved
/// with a session and are picked for a dark ground.
struct PlotColors
{
    QColor surround;   // around the graph: its title and its legend
    QColor background; // behind the curves
    QColor grid;
    QColor frame;      // borders, and the axes through zero
    QColor label;      // numbers along the axes
    QColor ink;        // titles and readouts
    QColor crosshair;  // follows the mouse
    QColor curve;      // the one that the graph is about
    QColor second;     // another curve next to it
    QColor reference;  // a limit or a target to compare with
    QColor point;      // samples, taps, and points of a table
    QColor trip;       // where a relay trips
    QColor block;      // where it doesn't

    /// The color of the n-th trace, until the user picks one.
    static QColor trace(int n);
};

/// What an overlay marks on the elements of a circuit.
struct MarkColors
{
    QColor sequence; // recorded in the sequence of events
    QColor trigger;  // triggers the event recorder
    QColor record;   // recorded by the event recorder
    QColor fade;     // over the elements that the overlay isn't about
};

/// The colors of a theme. The fields are what a theme picks, and what the user can change in a custom one. The functions
/// give every other color of the interface, one for each meaning. A new one starts out as the dark theme.
struct ThemeColors
{
    QString id;
    QString displayName;
    QString description;
    bool isDark = true;

    // Window & Panels
    QColor windowBg = QColor("#1E1E1E");
    QColor surfaceBg = QColor("#252526");
    QColor surfaceVariantBg = QColor("#2D2D30");
    QColor primaryAccent = QColor("#007ACC");
    QColor accentHover = QColor("#1C97EA");
    QColor borderColor = QColor("#3E3E42");
    QColor textPrimary = QColor("#E0E0E0");
    QColor textSecondary = QColor("#9E9E9E");

    // Canvas & Grid
    QColor canvasBg = QColor("#242428");
    QColor gridMinor = QColor("#3E4048");
    QColor gridMajor = QColor("#606473");
    QColor gridDot = QColor("#787E8E");

    // Status & Selection
    QColor statusBarBg = QColor("#007ACC");
    QColor statusBarText = QColor("#FFFFFF");
    QColor selectionBg = QColor("#094771");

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
    /// Behind the sheet of a module, to tell it from a circuit.
    QColor moduleCanvas() const;
    /// Behind the words that are the same as the one under the mouse.
    QColor highlight() const;

    /// Text that can be read on this background: light or dark.
    static QColor inkOn(const QColor& background);
    QColor onAccent() const { return inkOn(primaryAccent); }
    QColor onSelection() const { return inkOn(selectionBg); }

    /// Text that says it on a panel.
    QColor ink(Tone tone) const;
    /// Behind a badge or a button that says it, with inkOn() for its text. The same in every theme.
    static QColor fill(Tone tone);
    /// Behind a paragraph that says it: the ground with a little of the color.
    QColor tint(Tone tone) const;
    QColor error() const { return ink(Tone::Error); }
    QColor warning() const { return ink(Tone::Warning); }
    QColor success() const { return ink(Tone::Success); }
    QColor info() const { return ink(Tone::Info); }
    QColor special() const { return ink(Tone::Special); }

    /// The color of a pin or a tag of this type, by the name that the user sees: "Bool", "Integer", "Float", "Complex".
    QColor pin(const QString& type) const;

    static PlotColors plot();
    MarkColors marks() const;
};

/// The same color, seen through: 0 is nothing, 255 is solid.
QColor faded(QColor color, int alpha);
/// So much of one color in another one: 0 is all ground, 1 is all color.
QColor mixed(const QColor& ground, const QColor& color, double amount);
