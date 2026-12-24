#pragma once

#include "../circuit/DataType.h"
#include <QtGui/QColor>
#include <QtWidgets/QGraphicsItem>
#include <QtCore/QPair>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtCore/QVariantList>
#include <QtCore/QVector>
#include "../nodes/NodeBase.h"

#include <QtCore/QJsonObject>
#include <QtCore/QPointF>
#include <functional>
#include <type_traits>

/**
 * One description of an element: everything that the palette, the node, the inspector, the save to the
 * compiler, and the help page say about it. Add an element by adding its ElementSpec, in ElementSpecs_*.cpp.
 * What can't be described as data, such as a plot, goes into a hook of the inspector: see PropertiesPanel_Builders.cpp.
 */

struct ElementDocInfo;
struct ExpandedElement;
struct CircuitElement;
struct CircuitWriting;

/** An input or output pin */
struct PinSpec
{
    QString name;
    DataType type = DataType::Boolean;
    QString help;
    QString docName;              ///< Name on the help page, if not name
    QString docType;              ///< Type on the help page, if not the name of type
    QString unsupported;          ///< Why a wire to it can't compile yet. Empty: it can
};

/** A setting: a property of the node, usually also for the compiler */
struct SettingSpec
{
    enum class Kind { Number, Word, Check, Text };
    /** When it goes to the compiler */
    enum class Send {
        IfSet,      ///< Only if the property is set, so the compiler chooses otherwise
        Always,     ///< Always: value, if the property isn't set
        IfChanged,  ///< Only if it differs from value, so older firmware still takes the program
        Never       ///< It stays in the IDE
    };
    /** How it goes to the compiler */
    enum class Format { Auto, Int, Double, Bool, Text, Lower };

    QString key;                  ///< Name of the property, kept in project files
    QString label;                ///< Row in the inspector. Empty: no row
    Kind kind = Kind::Number;
    QVariant value;               ///< Default. Not valid: not set, so the compiler chooses
    bool stored = true;           ///< A new node keeps value. false: value is used while the property isn't set
    QString help;                 ///< For the help page. Empty: a second row of the same key, not listed again
    QString docDefault;           ///< Default as the help page shows it, if not value
    QString docName;              ///< Name on the help page, if not json
    QString docType;              ///< Type on the help page, if not the one of kind
    // For the compiler
    QString json;                 ///< Its name for the compiler, if not key
    QStringList oldKeys;          ///< Names of the property in older projects, read if key is missing
    Send send = Send::IfSet;
    Format format = Format::Auto; ///< Auto: whole numbers as Int, other numbers as Double, words as Text, checks as Bool
    /** When it goes to the compiler at all. Empty: always */
    std::function<bool(const ElementData&)> sentWhen;
    // Number
    double low = 0.0, high = 1e6;
    int decimals = 3;             ///< 0: a whole number
    QString suffix;               ///< Such as " s" or " Ohm"
    QString special;              ///< Shown instead of the lowest value. Text: shown while it's empty
    double step = 0.0;            ///< Step of the arrows. 0: one, or one of the last decimal
    /** Corrects a value from the inspector before it's kept, such as an even window to the next odd one */
    std::function<QVariant(const QVariant&)> fix;
    bool optional = false;        ///< The lowest value clears the property, so the compiler chooses
    // Word
    QStringList choices;          ///< As the inspector shows them
    QVariantList choiceValues;    ///< As the property keeps them, if not the text of choices
    // Check
    QString checkText;
    /** The rows of the inspector depend on this setting */
    bool changesRows = false;
    /** The row can take its value from a variable */
    bool bindable = true;
    /** When the inspector shows the row. Empty: always */
    std::function<bool(const ElementData&)> shown;
    QString tip;                  ///< Tooltip of the editor
    bool names = false;           ///< It names the element, so the header of the inspector follows it
    /** How the inspector reads and sets it, where more belongs to it than the property, such as the title of the
     *  node. Empty: the property */
    std::function<QVariant(const NodeBase&)> get;
    std::function<void(NodeBase&, const QVariant&)> set;
    /** Gives it to an element, with set if there is one */
    void apply(NodeBase& node, const QVariant& value) const;

    /** Reads and sets it with two functions of the node's class */
    template <class GetNode, class Got, class SetNode, class Given>
    SettingSpec& through(Got (GetNode::*read)() const, void (SetNode::*write)(Given))
    {
        using Value = std::decay_t<Given>;
        get = [read](const NodeBase& node) -> QVariant {
            const auto value = (static_cast<const GetNode&>(node).*read)();
            if constexpr (std::is_enum_v<std::decay_t<Got>>) return static_cast<int>(value);
            else return value;
        };
        set = [write](NodeBase& node, const QVariant& value) {
            if constexpr (std::is_enum_v<Value>) (static_cast<SetNode&>(node).*write)(static_cast<Value>(value.toInt()));
            else (static_cast<SetNode&>(node).*write)(value.value<Value>());
        };
        return *this;
    }
};

/** The faint drawing in the body of its node, if the view shows them: a shape, or a short text such as "+" */
struct ElementSymbol
{
    enum Shape { None, Text, And, Nand, Or, Nor, Xor, Not, Mux, Clock, Counter, Register, Wave, Filter, Arrow };
    ElementSymbol(Shape shape = None) : shape(shape) {}
    ElementSymbol(const char* text) : shape(Text), text(QString::fromUtf8(text)) {}
    Shape shape;
    QString text;
};

struct ElementSpec
{
    QString type;                 ///< Type in the palette, and of the node and for the compiler unless said below
    QString nodeType;             ///< Type of the node, and in project files, if not type
    QString jsonType;             ///< Type for the compiler, if not the type of the node
    QStringList aliases;          ///< Other names of the type: in older projects, and from other tools
    QString name;                 ///< In the palette and the help
    QString title;                ///< On the node
    QString category;
    QString standard;             ///< Such as "ANSI 21"
    QString summary;              ///< One line, in the palette and the help
    QString helpName, helpCategory, helpSummary; ///< On the help page, if not name, category, summary
    QString details;
    QString formula;
    QStringList tags;
    QColor color;
    ElementSymbol symbol;
    int priority = 100;
    bool dsp = false;             ///< The runtime has it only with DSP: it needs that on the board, and counts as one of its DSP filters
    QVector<PinSpec> inputs, outputs;
    QVector<SettingSpec> settings;
    QString docFile = "ELEMENTS.md";
    QString anchor;               ///< Heading in docFile
    QString example;              ///< JSON for the help page
    QString disasm;               ///< Disassembly for the help page
    /** Writes what the settings can't say into the JSON for the compiler, after them */
    std::function<void(const ElementData&, QJsonObject&)> save;
    /** Finishes a new node after its defaults, such as the coefficients of a filter */
    std::function<void(NodeBase&)> made;
    /** The title of the node, made again when one of titleFrom changes. Empty: title stays */
    std::function<QString(const ElementData&)> titleOf;
    QStringList titleFrom;
    /** For an element whose pins depend on its settings: changes the pins that it has now, at first inputs and
     *  outputs, into those that the settings ask for. It works for the canvas and for a plain circuit */
    std::function<void(const ElementData&, QVector<PinSpec>& inputs, QVector<PinSpec>& outputs)> pinsOf;
    QStringList pinsFrom;         ///< The settings that change the pins of the node at once, not only when it syncs
    /** Makes the node of an element with a class of its own, which gives its first pins and properties. Its description
     *  gives the rest: the palette entry, the help, the rows of the inspector, and write */
    std::function<NodeBase*(QGraphicsItem*)> make;
    /** Writes it into the JSON for the compiler, in place of the settings: one of the write functions of
     *  compiler/ElementWriting.h. Empty: the settings say it */
    std::function<void(const CircuitElement&, QJsonObject&, CircuitWriting&)> write;
    /** Writes it, in the JSON for the compiler, with elements the compiler has: for an element the compiler doesn't
     *  have, or pins and settings it can't take. One of the expand functions of compiler/ElementExpansion.h. Empty: as it is */
    std::function<void(ExpandedElement&)> expand;
    /** Why a circuit with it can't compile yet. Empty: it can */
    QString unsupported;
    /** Properties of the node that aren't settings, with their values when it is made */
    QVector<QPair<QString, QVariant>> properties;

    /** Its settings, each key once, in order */
    QStringList keys() const;
    /** The first setting of this key */
    const SettingSpec* setting(const QString& key) const;
    bool usesProtection() const;  ///< In the category Protection & Control
    bool usesComplex() const;     ///< Has a complex pin, or is in the category Complex Math & Phasors
};

namespace ElementSpecs {
/** All described elements */
const QVector<ElementSpec>& all();
/** The description of a type, of the node's type, or of another name of it, or nullptr. Case does not matter. */
const ElementSpec* find(const QString& type);
/** The value of a setting in a node: from its key, or an older name. Not valid if neither is set */
QVariant valueOf(const SettingSpec& setting, const ElementData& node);
/** The same, or its default if neither is set */
QVariant valueOrDefault(const SettingSpec& setting, const ElementData& node);
/** Writes the settings of a node into its JSON for the compiler */
void writeSettings(const ElementSpec& spec, const ElementData& node, QJsonObject& el);
/** Changes the pins of an element, given as they are now, into those that its settings ask for */
void matchPins(const ElementData& element, QVector<PinSpec>& inputs, QVector<PinSpec>& outputs);
/** Whether a program with this element needs protection, or complex numbers, on the board */
bool usesProtection(const QString& type);
bool usesComplex(const QString& type);
bool usesDsp(const QString& type);
/** Name of a data type, as the help shows it */
QString typeName(DataType type);

// The descriptions, by group
void addProtection(QVector<ElementSpec>& specs);
void addMathAndLogic(QVector<ElementSpec>& specs);
void addTimersAndSignals(QVector<ElementSpec>& specs);
void addFilters(QVector<ElementSpec>& specs);
void addComplex(QVector<ElementSpec>& specs);
void addMeasurement(QVector<ElementSpec>& specs);
void addOwnClasses(QVector<ElementSpec>& specs);
/** The points of a LUT_1D: "x:y, x:y", or a list of {x, y} or [x, y] from older projects. In their order */
QVector<QPointF> lutPoints(const QVariant& points);
/** The help page of an element */
ElementDocInfo toDoc(const ElementSpec& spec);
} // namespace ElementSpecs

/** A node made from its description */
class SpecNode : public NodeBase
{
public:
    explicit SpecNode(const ElementSpec& spec, QGraphicsItem* parent = nullptr);
    void setProperty(const QString& name, const QVariant& value) override;
    /** Its description now: a node can switch to another type of its family, such as ADD to SUBTRACT */
    const ElementSpec* spec() const { return ElementSpecs::find(nodeType()); }
};
