#pragma once

#include "../circuit/DataType.h"
#include <QtCore/QDateTime>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>

class NodeGraph;
class VariableDefinition;
class VariableManager;

class ModuleDefinition : public QObject
{
    Q_OBJECT

public:
    explicit ModuleDefinition(QObject* parent = nullptr);
    explicit ModuleDefinition(const QString& moduleId, const QString& moduleName, QObject* parent = nullptr);
    ~ModuleDefinition();

    // Module identification
    QString moduleId() const { return m_moduleId; }
    void setModuleId(const QString& id); // its parameters and variables go along
    
    QString moduleName() const { return m_moduleName; }
    void setModuleName(const QString& name) { m_moduleName = name; }
    
    QString description() const { return m_description; }
    void setDescription(const QString& description) { m_description = description; }
    
    /** Where its parameters and variables are: with those of its project, or by themselves until it is in one */
    VariableManager* variables() const;
    /** Takes them to the variables of a project */
    void setVariables(VariableManager* variables);

    // Custom Module Parameters
    QList<VariableDefinition*> parameters() const;
    VariableDefinition* addParameter(const QString& name, DataType type = DataType::Float, const QVariant& defaultValue = 0.0, const QString& description = QString());
    void removeParameter(const QString& name);
    bool hasParameter(const QString& name) const;
    VariableDefinition* getParameter(const QString& name) const;

    // Module Internal Variables and Calculations
    QList<VariableDefinition*> moduleVariables() const;
    VariableDefinition* addModuleVariable(const QString& name, DataType type = DataType::Float, const QVariant& defaultValue = 0.0, const QString& description = QString(), const QString& expression = QString());
    bool hasModuleVariable(const QString& name) const;
    VariableDefinition* getModuleVariable(const QString& name) const;

    // Module structure
    QJsonObject internalGraph() const { return m_internalGraph; }
    void setInternalGraph(const QJsonObject& graph) { m_internalGraph = graph; }

    NodeGraph* graph() const { return m_graph; }
    void setGraph(NodeGraph* graph);
    void syncFromGraph(NodeGraph* graph);

    ModuleDefinition* clone(const QString& newName = QString()) const;
    
    // Boundary pins
    struct ModulePin {
        QString name;
        DataType dataType;
        QString connectedToInternalNodeId;
        QString connectedToInternalPinName;
        
        ModulePin() : dataType(DataType::Boolean) {}
        ModulePin(const QString& name, DataType dataType, const QString& nodeId = QString(), const QString& pinName = QString())
            : name(name), dataType(dataType), connectedToInternalNodeId(nodeId), connectedToInternalPinName(pinName) {}
    };
    
    QList<ModulePin> inputPins() const { return m_inputPins; }
    QList<ModulePin> outputPins() const { return m_outputPins; }
    
    void setInputPins(const QList<ModulePin>& pins) { m_inputPins = pins; }
    void setOutputPins(const QList<ModulePin>& pins) { m_outputPins = pins; }
    
    void addInputPin(const ModulePin& pin) { m_inputPins.append(pin); }
    void addInputPin(const QString& name, DataType dataType) { m_inputPins.append(ModulePin(name, dataType)); }
    void addOutputPin(const ModulePin& pin) { m_outputPins.append(pin); }
    void addOutputPin(const QString& name, DataType dataType) { m_outputPins.append(ModulePin(name, dataType)); }
    
    void removeInputPin(int index) { if (index >= 0 && index < m_inputPins.size()) m_inputPins.removeAt(index); }
    void removeOutputPin(int index) { if (index >= 0 && index < m_outputPins.size()) m_outputPins.removeAt(index); }
    
    // Metadata
    QDateTime created() const { return m_created; }
    void setCreated(const QDateTime& created) { m_created = created; }
    
    QDateTime modified() const { return m_modified; }
    void setModified(const QDateTime& modified) { m_modified = modified; }
    
    QString version() const { return m_version; }
    void setVersion(const QString& version) { m_version = version; }
    
    // Serialization
    QJsonObject toJson() const;
    static ModuleDefinition* fromJson(const QJsonObject& json, QObject* parent = nullptr);
    
    // Validation
    bool isValid() const;
    QStringList validationErrors() const;

signals:
    void moduleChanged();
    void pinsChanged();
    void parametersChanged();

private:
    void updateModified();
    QList<VariableDefinition*> parametersAndVariables() const;

    QPointer<VariableManager> m_variables; ///< Empty once the project is gone
    QString m_moduleId;
    QString m_moduleName;
    QString m_description;
    QString m_version;
    
    QJsonObject m_internalGraph;
    NodeGraph* m_graph;
    QList<ModulePin> m_inputPins;
    QList<ModulePin> m_outputPins;
    
    QDateTime m_created;
    QDateTime m_modified;
};
