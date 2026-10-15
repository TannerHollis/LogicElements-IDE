#include "stdafx.h"
#include "VariableManager.h"
#include "VariableDefinition.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonArray>
#include <QtCore/QTimer>
#include <QtCore/QDebug>

VariableManager* VariableManager::s_instance = nullptr;

VariableManager::VariableManager(QObject* parent)
    : QObject(parent)
{
    loadVariables();
}

VariableManager::~VariableManager()
{
    if (m_saveTimer && m_saveTimer->isActive()) {
        m_saveTimer->stop();
    }
    saveVariables();
    qDeleteAll(m_variables);
}

VariableManager* VariableManager::instance()
{
    if (!s_instance) {
        s_instance = new VariableManager();
    }
    return s_instance;
}

void VariableManager::registerVariable(VariableDefinition* variable)
{
    if (!variable || variable->variableId().isEmpty()) {
        return;
    }
    
    // Remove existing variable with same ID
    if (m_variables.contains(variable->variableId())) {
        VariableDefinition* existingVariable = m_variables[variable->variableId()];
        if (existingVariable != variable) {
            delete existingVariable;
        }
    }
    
    m_variables[variable->variableId()] = variable;
    if (!m_variableOrder.contains(variable->variableId())) {
        m_variableOrder.append(variable->variableId());
    }
    
    // Connect signals
    connect(variable, &VariableDefinition::variableChanged, this, [this, variable]() {
        emit variableChanged(variable);
    });
    
    connect(variable, &VariableDefinition::valueChanged, this, [this, variable](const QVariant& newValue) {
        m_variableValues[variable->variableId()] = newValue;
        emit variableValueChanged(variable->variableId(), newValue);
    });
    
    // Initialize value if not set
    if (!m_variableValues.contains(variable->variableId())) {
        m_variableValues[variable->variableId()] = variable->defaultValue();
    }
    
    evaluateAllVariables();
    
    qDebug() << "Registered variable:" << variable->name() << "with ID:" << variable->variableId();
    emit variableRegistered(variable);
}

void VariableManager::unregisterVariable(const QString& variableId)
{
    if (!m_variables.contains(variableId)) {
        return;
    }
    
    VariableDefinition* variable = m_variables[variableId];
    m_variables.remove(variableId);
    m_variableOrder.removeAll(variableId);
    m_variableValues.remove(variableId);
    
    evaluateAllVariables();
    
    qDebug() << "Unregistered variable:" << variableId;
    emit variableUnregistered(variableId);
    
    delete variable;
}

void VariableManager::clearVariables()
{
    auto vars = m_variables.values();
    m_variables.clear();
    m_variableOrder.clear();
    m_variableValues.clear();
    m_activeCircuit.clear();
    m_activeModule.clear();
    qDeleteAll(vars);
    emit variableChanged(nullptr);
}

VariableDefinition* VariableManager::getVariable(const QString& variableId) const
{
    return m_variables.value(variableId, nullptr);
}

VariableDefinition* VariableManager::getVariableByName(const QString& name) const
{
    for (VariableDefinition* variable : m_variables) {
        if (variable && variable->name().compare(name, Qt::CaseInsensitive) == 0) {
            return variable;
        }
    }
    return nullptr;
}

QList<VariableDefinition*> VariableManager::getAllVariables() const
{
    QList<VariableDefinition*> result;
    for (const QString& id : m_variableOrder) {
        if (VariableDefinition* v = m_variables.value(id, nullptr)) {
            result.append(v);
        }
    }
    return result;
}

QList<VariableDefinition*> VariableManager::getVariablesForScope(VariableScope scope, const QString& target) const
{
    QList<VariableDefinition*> result;
    for (const QString& id : m_variableOrder) {
        VariableDefinition* variable = m_variables.value(id, nullptr);
        if (!variable) continue;
        if (variable->scope() == scope) {
            if (target.isEmpty() || variable->scopeTarget().compare(target, Qt::CaseInsensitive) == 0) {
                result.append(variable);
            }
        }
    }
    return result;
}

void VariableManager::setActiveContext(const QString& activeCircuit, const QString& activeModule)
{
    m_activeCircuit = activeCircuit;
    m_activeModule = activeModule;
}

QList<VariableDefinition*> VariableManager::getVisibleVariables(const QString& activeCircuit, const QString& activeModule) const
{
    QString circ = activeCircuit.isEmpty() ? m_activeCircuit : activeCircuit;
    QString mod = activeModule.isEmpty() ? m_activeModule : activeModule;

    QList<VariableDefinition*> result;
    bool inModule = !mod.isEmpty();

    for (const QString& id : m_variableOrder) {
        VariableDefinition* variable = m_variables.value(id, nullptr);
        if (!variable) continue;
        
        // 1. Project variables are always public/visible
        if (variable->scope() == VariableScope::Project) {
            result.append(variable);
            continue;
        }

        // 2. Module scope & parameters: visible if we are in this module
        if (inModule && 
            (variable->scope() == VariableScope::Module || variable->scope() == VariableScope::ModuleParameter)) {
            if (variable->scopeTarget().compare(mod, Qt::CaseInsensitive) == 0) {
                result.append(variable);
                continue;
            }
        }

        // 3. Circuit scope: only visible if we are NOT inside a module
        // (modules do NOT include the circuit variables above them)
        if (!inModule && !circ.isEmpty() && variable->scope() == VariableScope::Circuit) {
            if (variable->scopeTarget().compare(circ, Qt::CaseInsensitive) == 0) {
                result.append(variable);
                continue;
            }
        }
    }
    return result;
}

VariableDefinition* VariableManager::resolveVariable(const QString& name, const QString& activeCircuit, const QString& activeModule) const
{
    QString trimmed = name.trimmed();
    if (trimmed.startsWith('@') || trimmed.startsWith('$')) {
        trimmed = trimmed.mid(1);
    }
    if (trimmed.isEmpty()) return nullptr;

    QString circ = activeCircuit.isEmpty() ? m_activeCircuit : activeCircuit;
    QString mod = activeModule.isEmpty() ? m_activeModule : activeModule;
    bool inModule = !mod.isEmpty();

    // 1. Check Module scope (parameters & module-internal variables)
    if (inModule) {
        for (VariableDefinition* v : m_variables) {
            if (!v) continue;
            if ((v->scope() == VariableScope::Module || v->scope() == VariableScope::ModuleParameter) &&
                v->scopeTarget().compare(mod, Qt::CaseInsensitive) == 0 &&
                v->name().compare(trimmed, Qt::CaseInsensitive) == 0) {
                return v;
            }
        }
        // Modules do NOT inherit circuit variables above them; check Project scope next:
        for (VariableDefinition* v : m_variables) {
            if (!v) continue;
            if (v->scope() == VariableScope::Project &&
                v->name().compare(trimmed, Qt::CaseInsensitive) == 0) {
                return v;
            }
        }
        return nullptr;
    }

    // 2. Check Circuit scope
    if (!circ.isEmpty()) {
        for (VariableDefinition* v : m_variables) {
            if (!v) continue;
            if (v->scope() == VariableScope::Circuit &&
                v->scopeTarget().compare(circ, Qt::CaseInsensitive) == 0 &&
                v->name().compare(trimmed, Qt::CaseInsensitive) == 0) {
                return v;
            }
        }
    }

    // 3. Check Project scope
    for (VariableDefinition* v : m_variables) {
        if (!v) continue;
        if (v->scope() == VariableScope::Project &&
            v->name().compare(trimmed, Qt::CaseInsensitive) == 0) {
            return v;
        }
    }

    // 4. Fallback to any variable matching name
    return getVariableByName(trimmed);
}

QVariant VariableManager::resolveVariableValue(const QString& name, const QString& activeCircuit, const QString& activeModule, const QVariantMap& instanceOverrides) const
{
    QString trimmed = name.trimmed();
    if (trimmed.startsWith('@') || trimmed.startsWith('$')) {
        trimmed = trimmed.mid(1);
    }
    if (trimmed.isEmpty()) return QVariant();

    // 1. Instance override on a ModuleNode takes highest precedence
    if (instanceOverrides.contains(trimmed)) {
        return instanceOverrides.value(trimmed);
    }

    // 2. Hierarchical scope lookup
    VariableDefinition* vd = resolveVariable(trimmed, activeCircuit, activeModule);
    if (vd) {
        QVariant val = vd->currentValue();
        if (!val.isValid() || (val.typeId() == QMetaType::QString && val.toString().isEmpty())) {
            val = vd->defaultValue();
        }
        return val;
    }

    return QVariant();
}

QStringList VariableManager::getVariableNames() const
{
    QStringList names;
    for (VariableDefinition* variable : m_variables) {
        names.append(variable->name());
    }
    return names;
}

void VariableManager::setVariableValue(const QString& variableId, const QVariant& value)
{
    VariableDefinition* variable = getVariable(variableId);
    if (variable) {
        variable->setDefaultValue(value);
        variable->setCurrentValue(value);
        m_variableValues[variableId] = value;
        emit variableValueChanged(variableId, value);
    }
}

QVariant VariableManager::getVariableValue(const QString& variableId) const
{
    return m_variableValues.value(variableId, QVariant());
}

QMap<QString, VariableEvalResult> VariableManager::evaluateAllVariables()
{
    QMap<QString, QString> rawExpressions;
    for (VariableDefinition* var : m_variables) {
        if (!var || var->name().isEmpty()) continue;
        rawExpressions[var->name()] = var->defaultValue().toString();
    }

    QMap<QString, VariableEvalResult> results = VariableEvaluator::evaluateAll(rawExpressions);

    for (VariableDefinition* var : m_variables) {
        if (!var) continue;
        if (results.contains(var->name())) {
            const VariableEvalResult& res = results[var->name()];
            if (res.isValid) {
                var->setCurrentValue(res.numericValue);
                m_variableValues[var->variableId()] = res.numericValue;
                emit variableValueChanged(var->variableId(), res.numericValue);
            } else {
                var->setCurrentValue(res.displayResult);
                m_variableValues[var->variableId()] = res.displayResult;
                emit variableValueChanged(var->variableId(), res.displayResult);
            }
        }
    }

    return results;
}

QMap<QString, VariableEvalResult> VariableManager::evaluateModuleInstanceVariables(
    const QString& moduleId,
    const QVariantMap& instanceParams) const
{
    QMap<QString, QString> rawExpressions;

    // 1. Project variables (global scope)
    for (VariableDefinition* var : m_variables) {
        if (!var || var->scope() != VariableScope::Project || var->name().isEmpty()) continue;
        rawExpressions[var->name()] = var->defaultValue().toString();
    }

    // 2. Module parameters: instance overrides take precedence over defaults
    for (VariableDefinition* param : getVariablesForScope(VariableScope::ModuleParameter, moduleId)) {
        if (!param || param->name().isEmpty()) continue;
        if (instanceParams.contains(param->name())) {
            rawExpressions[param->name()] = instanceParams.value(param->name()).toString();
        } else {
            rawExpressions[param->name()] = param->defaultValue().toString();
        }
    }
    // Include any additional instance parameters that were passed
    for (auto it = instanceParams.begin(); it != instanceParams.end(); ++it) {
        if (!rawExpressions.contains(it.key())) {
            rawExpressions[it.key()] = it.value().toString();
        }
    }

    // 3. Module internal variables (scope == Module, targeted to moduleId)
    for (VariableDefinition* var : getVariablesForScope(VariableScope::Module, moduleId)) {
        if (!var || var->name().isEmpty()) continue;
        rawExpressions[var->name()] = var->defaultValue().toString();
    }

    // 4. Topologically evaluate all variables for this instance
    return VariableEvaluator::evaluateAll(rawExpressions);
}

bool VariableManager::saveVariables()
{
    if (m_saveTimer && m_saveTimer->isActive()) {
        m_saveTimer->stop();
    }

    if (!ensureVariablesDirectory()) {
        return false;
    }

    QString filePath = getVariableFilePath();
    QFile file(filePath);
    if (!file.open(QFile::WriteOnly)) {
        qWarning() << "Failed to open variables file for writing:" << filePath;
        return false;
    }
    
    QJsonObject rootObject;
    QJsonArray variablesArray;
    
    for (VariableDefinition* variable : m_variables) {
        QJsonObject variableObject = variable->toJson();
        // Add current value to the saved data
        variableObject["savedValue"] = QJsonValue::fromVariant(m_variableValues.value(variable->variableId()));
        variablesArray.append(variableObject);
    }
    
    rootObject["variables"] = variablesArray;
    
    QJsonDocument doc(rootObject);
    qint64 bytesWritten = file.write(doc.toJson());
    file.close();
    
    if (bytesWritten == -1) {
        qWarning() << "Failed to write variables file:" << filePath;
        return false;
    }
    
    qDebug() << "Saved" << m_variables.size() << "variables to:" << filePath;
    return true;
}

void VariableManager::scheduleSaveVariables()
{
    if (!m_saveTimer) {
        m_saveTimer = new QTimer(this);
        m_saveTimer->setSingleShot(true);
        connect(m_saveTimer, &QTimer::timeout, this, [this]() {
            saveVariables();
        });
    }
    m_saveTimer->start(300);
}

bool VariableManager::loadVariables()
{
    QString filePath = getVariableFilePath();
    QFile file(filePath);
    if (!file.open(QFile::ReadOnly)) {
        // File doesn't exist yet, that's okay
        return true;
    }
    
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    
    if (doc.isNull()) {
        qWarning() << "Invalid JSON in variables file:" << filePath;
        return false;
    }
    
    QJsonObject rootObject = doc.object();
    QJsonArray variablesArray = rootObject["variables"].toArray();
    
    for (const QJsonValue& value : variablesArray) {
        QJsonObject variableObject = value.toObject();
        VariableDefinition* variable = VariableDefinition::fromJson(variableObject);
        if (variable && variable->isValid()) {
            // Restore saved value if available
            if (variableObject.contains("savedValue")) {
                QVariant savedValue = variableObject["savedValue"].toVariant();
                variable->setCurrentValue(savedValue);
                m_variableValues[variable->variableId()] = savedValue;
            }
            registerVariable(variable);
        } else {
            qWarning() << "Failed to load variable from file:" << filePath;
            delete variable;
        }
    }
    
    qDebug() << "Loaded" << m_variables.size() << "variables from:" << filePath;
    return true;
}

bool VariableManager::exportVariables(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QFile::WriteOnly)) {
        qWarning() << "Failed to open export file for writing:" << filePath;
        return false;
    }
    
    QJsonObject rootObject;
    QJsonArray variablesArray;
    
    for (const QString& id : m_variableOrder) {
        VariableDefinition* variable = m_variables.value(id, nullptr);
        if (!variable) continue;
        QJsonObject variableObject = variable->toJson();
        variableObject["savedValue"] = QJsonValue::fromVariant(m_variableValues.value(variable->variableId()));
        variablesArray.append(variableObject);
    }
    
    rootObject["variables"] = variablesArray;
    
    QJsonDocument doc(rootObject);
    qint64 bytesWritten = file.write(doc.toJson());
    file.close();
    
    if (bytesWritten == -1) {
        qWarning() << "Failed to write export file:" << filePath;
        return false;
    }
    
    qDebug() << "Exported" << m_variables.size() << "variables to:" << filePath;
    return true;
}

bool VariableManager::importVariables(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QFile::ReadOnly)) {
        qWarning() << "Failed to open import file for reading:" << filePath;
        return false;
    }
    
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    
    if (doc.isNull()) {
        qWarning() << "Invalid JSON in import file:" << filePath;
        return false;
    }
    
    QJsonObject rootObject = doc.object();
    QJsonArray variablesArray = rootObject["variables"].toArray();
    
    int importedCount = 0;
    for (const QJsonValue& value : variablesArray) {
        QJsonObject variableObject = value.toObject();
        VariableDefinition* variable = VariableDefinition::fromJson(variableObject);
        if (variable && variable->isValid()) {
            // Check if variable with same name already exists
            if (getVariableByName(variable->name())) {
                qWarning() << "Variable with name" << variable->name() << "already exists, skipping import";
                delete variable;
                continue;
            }
            
            // Restore saved value if available
            if (variableObject.contains("savedValue")) {
                QVariant savedValue = variableObject["savedValue"].toVariant();
                variable->setCurrentValue(savedValue);
                m_variableValues[variable->variableId()] = savedValue;
            }
            
            registerVariable(variable);
            importedCount++;
        } else {
            qWarning() << "Failed to import variable from file:" << filePath;
            delete variable;
        }
    }
    
    qDebug() << "Imported" << importedCount << "variables from:" << filePath;
    return importedCount > 0;
}

QString VariableManager::getVariablesDirectory() const
{
    if (m_cachedVariablesDir.isEmpty()) {
        QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        m_cachedVariablesDir = QDir(appDataPath).absoluteFilePath("variables");
    }
    return m_cachedVariablesDir;
}

bool VariableManager::ensureVariablesDirectory() const
{
    QString variablesDir = getVariablesDirectory();
    QDir dir(variablesDir);
    
    if (!dir.exists()) {
        if (!dir.mkpath(variablesDir)) {
            qWarning() << "Failed to create variables directory:" << variablesDir;
            return false;
        }
    }
    
    return true;
}

bool VariableManager::validateVariableName(const QString& name) const
{
    if (name.isEmpty() || name.contains(" ") || !name.at(0).isLetter()) {
        return false;
    }
    
    // Check for reserved keywords
    QStringList reservedWords = {"true", "false", "null", "undefined", "if", "else", "for", "while", "function", "return"};
    return !reservedWords.contains(name.toLower());
}

bool VariableManager::isVariableNameAvailable(const QString& name, const QString& excludeId) const
{
    for (VariableDefinition* variable : m_variables) {
        if (!variable) continue;
        if (variable->name().compare(name, Qt::CaseInsensitive) == 0 && variable->variableId() != excludeId) {
            return false;
        }
    }
    return true;
}

bool VariableManager::isVariableNameAvailable(const QString& name, VariableScope scope, const QString& target, const QString& excludeId) const
{
    for (VariableDefinition* variable : m_variables) {
        if (!variable) continue;
        if (variable->variableId() == excludeId) continue;
        if (variable->name().compare(name, Qt::CaseInsensitive) != 0) continue;

        // Collision detection based on scope hierarchy & inheritance:
        // Scope hierarchy: Project -> Circuit -> Parameters (ModuleParameter) -> Module variables
        VariableScope existScope = variable->scope();
        QString existTarget = variable->scopeTarget();

        // 1. Project scope is global:
        // If either candidate or existing is Project scope, they collide!
        if (scope == VariableScope::Project || existScope == VariableScope::Project) {
            return false;
        }

        // 2. Circuit scope collisions:
        // A Circuit variable collides with another Circuit variable in the same circuit.
        if (scope == VariableScope::Circuit && existScope == VariableScope::Circuit) {
            if (target.isEmpty() || existTarget.isEmpty() || target.compare(existTarget, Qt::CaseInsensitive) == 0) {
                return false;
            }
        }
        // Circuit is inherited by internal module variables (not module interface parameters):
        if ((scope == VariableScope::Circuit && existScope == VariableScope::Module) ||
            (scope == VariableScope::Module && existScope == VariableScope::Circuit)) {
            return false;
        }

        // 3. Module & ModuleParameter collisions:
        // Parameters and module variables belong to the same module namespace (same target).
        if ((scope == VariableScope::Module || scope == VariableScope::ModuleParameter) &&
            (existScope == VariableScope::Module || existScope == VariableScope::ModuleParameter)) {
            if (!target.isEmpty() && !existTarget.isEmpty()) {
                if (target.compare(existTarget, Qt::CaseInsensitive) == 0) {
                    return false;
                }
            } else {
                return false;
            }
        }
    }
    return true;
}

QString VariableManager::getVariableFilePath() const
{
    QString variablesDir = getVariablesDirectory();
    return QDir(variablesDir).absoluteFilePath("variables.json");
}






