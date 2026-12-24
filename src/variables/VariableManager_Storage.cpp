#include "stdafx.h"
#include "VariableManager.h"
#include "VariableDefinition.h"
#include "../settings/AppSettings.h"
#include <QtCore/QFile>
#include <QtCore/QDir>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>
#include <QtCore/QDebug>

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
        // defaultUserDataDirectory() lets LOGICELEMENTS_USER_DIR keep tests away from the file of the user
        QString appDataPath = AppSettings::defaultUserDataDirectory();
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

QString VariableManager::getVariableFilePath() const
{
    QString variablesDir = getVariablesDirectory();
    return QDir(variablesDir).absoluteFilePath("variables.json");
}
