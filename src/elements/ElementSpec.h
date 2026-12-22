#pragma once

#include "../Common.h"
#include "../nodes/NodeBase.h"

#include <QtCore/QJsonObject>
#include <functional>

/**
 * One description of an element: everything that the palette, the node, the inspector, the save to the
 * compiler, and the help page say about it. Add an element by adding its ElementSpec, in ElementSpecs_*.cpp.
 * What can't be described as data, such as a plot, goes into a hook of the inspector.
 */

struct ElementDocInfo;

/** An input or output pin */
struct PinSpec
{
    QString name;
    DataType type = DataType::Boolean;
    QString help;
};

/** A setting: a property of the node that goes to the compiler */
struct SettingSpec
{
    enum class Kind { Number, Word, Check };

    QString key;                  ///< Name of the property, and in the JSON for the compiler
    QString label;                ///< Row in the inspector
    Kind kind = Kind::Number;
    QVariant value;               ///< Default. Not valid: not set, so the compiler chooses
    QString help;                 ///< For the help page. Empty: a second row of the same key, not listed again
    QString docDefault;           ///< Default as the help page shows it, if not value
    QString docName;              ///< Name on the help page, if not key
    // Number
    double low = 0.0, high = 1e6;
    int decimals = 3;             ///< 0: a whole number
    QString suffix;               ///< Such as " s" or " Ohm"
    QString special;              ///< Shown instead of the lowest value
    bool optional = false;        ///< The lowest value clears the property, so the compiler chooses
    // Word
    QStringList choices;
    // Check
    QString checkText;
    /** The rows of the inspector depend on this setting */
    bool changesRows = false;
    /** When the inspector shows the row. Empty: always */
    std::function<bool(const NodeBase&)> shown;
};

struct ElementSpec
{
    QString type;                 ///< Type of the node, and of the element for the compiler
    QString name;                 ///< In the palette and the help
    QString title;                ///< On the node
    QString category;
    QString standard;             ///< Such as "ANSI 21"
    QString summary;              ///< One line, in the palette and the help
    QString details;
    QString formula;
    QStringList tags;
    QColor color;
    int priority = 100;
    QVector<PinSpec> inputs, outputs;
    QVector<SettingSpec> settings;
    QString anchor;               ///< Heading in ELEMENTS.md
    QString example;              ///< JSON for the help page

    /** Its settings, each key once, in order */
    QStringList keys() const;
    /** The first setting of this key */
    const SettingSpec* setting(const QString& key) const;
    bool usesProtection() const;  ///< In the category Protection & Control
    bool usesComplex() const;     ///< Has a complex pin
};

namespace ElementSpecs {
/** All described elements */
const QVector<ElementSpec>& all();
/** The description of a type, or nullptr. Case does not matter. */
const ElementSpec* find(const QString& type);
/** Writes the settings of a node into its JSON for the compiler */
void writeSettings(const ElementSpec& spec, const NodeBase& node, QJsonObject& el);
/** Whether a program with this element needs protection, or complex numbers, on the board */
bool usesProtection(const QString& type);
bool usesComplex(const QString& type);
/** Name of a data type, as the help shows it */
QString typeName(DataType type);

// The descriptions, by group
void addProtection(QVector<ElementSpec>& specs);
/** The help page of an element */
ElementDocInfo toDoc(const ElementSpec& spec);
} // namespace ElementSpecs

/** A node made from its description */
class SpecNode : public NodeBase
{
public:
    explicit SpecNode(const ElementSpec& spec, QGraphicsItem* parent = nullptr);
};
