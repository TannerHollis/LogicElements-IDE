#pragma once

#include "../circuit/DataType.h"
#include "le_opcode_defs.h"
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtCore/QList>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtGui/QColor>

/**
 * @brief Pin definition for a custom board node
 */
struct CustomPinDef
{
    QString name;
    PinType direction = PinType::Input;
    DataType dataType = DataType::Boolean;
    QVariant defaultValue;
    QString description;

    QJsonObject toJson() const;
    static CustomPinDef fromJson(const QJsonObject& obj);
};

/**
 * @brief Configurable property definition for a custom board node
 */
struct CustomPropertyDef
{
    QString key;                  // Internal property key, e.g. "max_current_ma"
    QString label;                // User-visible label, e.g. "Max Current (mA)"
    QString type = "string";      // "int", "float", "bool", "string", "enum"
    QVariant defaultValue;
    QStringList enumOptions;      // Choices for enum type
    double minVal = 0.0;
    double maxVal = 1000.0;
    QString unit;                 // e.g. "mA", "Hz", "ms"
    QString description;

    QJsonObject toJson() const;
    static CustomPropertyDef fromJson(const QJsonObject& obj);
};

/**
 * @brief Complete definition of a custom node created by a board designer
 */
struct CustomNodeDefinition
{
    QString typeId;                                       // Unique type name, e.g. "PWM_Generator"
    QString displayName;                                 // Human-readable name, e.g. "PWM Generator"
    QString category = "Board Peripherals";              // Node palette grouping
    QString description;                                 // Tooltip / reference description
    QColor color = QColor("#7B1FA2");                     // Accent node color
    quint8 customOpcode = LE_OP_EXT_CALL;    // Bytecode opcode (default 0x80)
    quint8 functionId = 0;                               // Board peripheral / function ID (0-127)
    QString cFunction;                                   // C runtime function name, e.g. "bsp_pwm_set"
    QString cHeader;                                     // Include header, e.g. "<bsp_pwm.h>"
    QString bspFunction;                                 // Synonym for cFunction
    QString includeHeader;                               // Synonym for cHeader
    QString targetHardware;                              // Target board or architecture
    QString author;                                      // Designer author name
    QString version;                                     // Node definition version
    
    QList<CustomPinDef> inputs;
    QList<CustomPinDef> outputs;
    QList<CustomPropertyDef> properties;

    void addInput(const QString& name, DataType dt, const QVariant& defaultVal = QVariant(), const QString& desc = "");
    void addOutput(const QString& name, DataType dt, const QString& desc = "");
    void addProperty(const CustomPropertyDef& prop);

    bool isValid() const;
    QStringList validationErrors() const;

    // JSON serialization
    QJsonObject toJson() const;
    static CustomNodeDefinition fromJson(const QJsonObject& obj);

    static QJsonArray listToJson(const QList<CustomNodeDefinition>& list);
    static QList<CustomNodeDefinition> listFromJson(const QJsonArray& arr);

    // File I/O helpers
    bool saveToFile(const QString& filePath, QString* error = nullptr) const;
    bool saveToFile(const QString& filePath, bool* ok) const;
    static CustomNodeDefinition loadFromFile(const QString& filePath, QString* error = nullptr);
    static CustomNodeDefinition loadFromFile(const QString& filePath, bool* ok);
    static bool savePackageToFile(const QString& filePath, const QList<CustomNodeDefinition>& nodes, QString* error = nullptr);
    static bool savePackageToFile(const QString& filePath, const QList<CustomNodeDefinition>& nodes, bool* ok);
    static QList<CustomNodeDefinition> loadPackageFromFile(const QString& filePath, QString* error = nullptr);
    static QList<CustomNodeDefinition> loadPackageFromFile(const QString& filePath, bool* ok);
};
