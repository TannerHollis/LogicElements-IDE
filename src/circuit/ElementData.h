#pragma once

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QVariant>
#include <cstdint>

class VariableManager;

/**
 * What an element is, without its drawing: its type, its names, its settings, and its marks for the recorders.
 *
 * The node on the canvas (NodeBase) and the element of a plain circuit (CircuitElement) both build on this, so
 * a rule about settings is written once and works with either. Its public part only reads: both classes change
 * the values with the protected functions, and NodeBase also tells the page about it.
 */
class ElementData
{
public:
    explicit ElementData(const QString& type, const QString& id = {}, const QString& title = {}) : m_nodeType(type), m_nodeId(id), m_title(title) {}
    virtual ~ElementData() = default;

    QString nodeType() const { return m_nodeType; }
    QString nodeId() const { return m_nodeId; }
    QString title() const { return m_title; }
    /** Its name for the compiler: its id, or its title if it has none */
    QString compilerName() const { return m_nodeId.isEmpty() ? m_title : m_nodeId; }

    /** The name that people gave it, or else what it stands for: the name of its tag or port, its address, its title */
    QString label() const;
    /** An input or output of the board. Its name is the one that the project or the board gives the pin */
    bool isBoardPin() const;
    /** A region with its note: nothing for the relay */
    bool isNote() const { return m_nodeType == "REGION"; }

    // Families of types that can switch among each other
    bool isBooleanGate() const;
    bool isArithmeticOp() const;
    bool isComparator() const;

    /** The variables that its settings can name: those of its project. nullptr if it isn't in one, as in the palette */
    virtual const VariableManager* variables() const { return nullptr; }

    // Settings
    QVariantMap properties() const { return m_properties; }
    /** The value of a setting. One that names a variable gives the value of the variable */
    virtual QVariant getProperty(const QString& name, const QVariant& defaultValue = QVariant()) const;
    /** The setting as it was entered, which may name a variable */
    QVariant getRawProperty(const QString& name) const { return m_properties.value(name); }

    // The variables that give settings their values, by the name of the setting
    QMap<QString, QString> propertyVariableBindings() const { return m_propertyVariables; }
    QString getPropertyVariable(const QString& propertyName) const;
    bool hasPropertyVariable(const QString& propertyName) const;

    // Marks for the list of events
    bool isSerEnabled() const;
    QString serTrigger() const;

    // Marks for the event recorder
    bool isEventRecEnabled() const;
    bool isEventRecEnabledForLevel(int level) const;
    uint8_t eventRecLevelsMask() const;
    QList<int> eventRecLevels() const;
    int eventRecLevel() const;
    bool isEventRecTrigger() const;

protected:
    ElementData(const ElementData&) = default;
    ElementData& operator=(const ElementData&) = default;

    /** Keeps the value of a setting. A text such as "@SETPOINT" names the variable that gives it */
    void storeProperty(const QString& name, const QVariant& value);
    /** Takes the variable away from a setting, which keeps the value that the variable has now */
    void releaseProperty(const QString& name);

    /** The value of a variable now, or its default. Not valid: there is no such variable */
    QVariant valueOfVariable(const QString& name) const;

    QString m_nodeType;
    QString m_nodeId;
    QString m_title;
    QVariantMap m_properties;
    QMap<QString, QString> m_propertyVariables;
};
