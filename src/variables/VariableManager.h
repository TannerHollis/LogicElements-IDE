#pragma once

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtCore/QVariant>
#include <QtCore/QVariantMap>

#include "VariableDefinition.h"
#include "VariableEvaluator.h"

/** The variables of one project, or of a module that isn't in one. Whoever uses them gets them from the project,
 *  graph, module or element it works on */
class VariableManager : public QObject
{
    Q_OBJECT

public:
    explicit VariableManager(QObject* parent = nullptr);
    ~VariableManager() override;

    // Variable management
    void registerVariable(VariableDefinition* variable);
    void unregisterVariable(const QString& variableId);
    VariableDefinition* takeVariable(const QString& variableId); // for another one, which has to register it
    void clearVariables();
    void renameCircuit(const QString& from, const QString& to); // its variables go along
    VariableDefinition* getVariable(const QString& variableId) const;
    VariableDefinition* getVariableByName(const QString& name) const;
    QList<VariableDefinition*> getAllVariables() const;
    QStringList getVariableNames() const;

    // Scoped variable queries
    QList<VariableDefinition*> getVariablesForScope(VariableScope scope, const QString& target = QString()) const;
    QList<VariableDefinition*> getVisibleVariables(const QString& activeCircuit = QString(), const QString& activeModule = QString()) const;
    VariableDefinition* resolveVariable(const QString& name, const QString& activeCircuit = QString(), const QString& activeModule = QString()) const;
    QVariant resolveVariableValue(const QString& name, const QString& activeCircuit = QString(), const QString& activeModule = QString(), const QVariantMap& instanceOverrides = QVariantMap()) const;
    
    // Variable operations & evaluation
    void setVariableValue(const QString& variableId, const QVariant& value);
    QVariant getVariableValue(const QString& variableId) const;
    QMap<QString, VariableEvalResult> evaluateAllVariables();
    QMap<QString, VariableEvalResult> evaluateModuleInstanceVariables(const QString& moduleId, const QVariantMap& instanceParams) const;
    
    // File operations. saveVariables() and loadVariables() use a file in the user's folder: with it a window that
    // starts without a project has the variables of the last session
    bool saveVariables();
    void scheduleSaveVariables();
    bool loadVariables();
    bool exportVariables(const QString& filePath);
    bool importVariables(const QString& filePath);
    
    // Active context tracking
    void setActiveContext(const QString& activeCircuit, const QString& activeModule);
    QString activeCircuit() const { return m_activeCircuit; }
    QString activeModule() const { return m_activeModule; }

    // Directory management
    QString getVariablesDirectory() const;
    bool ensureVariablesDirectory() const;
    QString getVariableFilePath() const;    
    // Variable validation
    bool validateVariableName(const QString& name) const;
    bool isVariableNameAvailable(const QString& name, const QString& excludeId = QString()) const;
    bool isVariableNameAvailable(const QString& name, VariableScope scope, const QString& target = QString(), const QString& excludeId = QString()) const;

signals:
    void variableRegistered(VariableDefinition* variable);
    void variableUnregistered(const QString& variableId);
    void variableChanged(VariableDefinition* variable);
    void variableValueChanged(const QString& variableId, const QVariant& value);

private:
    QMap<QString, VariableDefinition*> m_variables;
    QList<QString> m_variableOrder;
    QMap<QString, QVariant> m_variableValues;
    QString m_activeCircuit;
    QString m_activeModule;

    class QTimer* m_saveTimer = nullptr;
    mutable QString m_cachedVariablesDir;
};






