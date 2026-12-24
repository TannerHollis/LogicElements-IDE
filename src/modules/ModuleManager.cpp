#include "stdafx.h"
#include "ModuleManager.h"
#include "ModuleDefinition.h"
#include "../settings/AppSettings.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QJsonDocument>
#include <QtCore/QRegularExpression>
#include <QtCore/QDebug>

ModuleManager* ModuleManager::s_instance = nullptr;

ModuleManager::ModuleManager(QObject* parent)
    : QObject(parent)
{
    ensureModulesDirectory();
    loadAllModules();
}

ModuleManager::~ModuleManager()
{
    saveAllModules();
    qDeleteAll(m_modules);
}

ModuleManager* ModuleManager::instance()
{
    if (!s_instance) {
        s_instance = new ModuleManager();
    }
    return s_instance;
}

void ModuleManager::registerModule(ModuleDefinition* module)
{
    if (!module || module->moduleId().isEmpty()) {
        return;
    }
    
    // Remove any existing module with the same ID or same moduleName (prevent duplicate modules of same type)
    QStringList toRemove;
    for (auto it = m_modules.begin(); it != m_modules.end(); ++it) {
        if (it.value() && it.value() != module) {
            if (it.key() == module->moduleId() ||
                it.value()->moduleName().trimmed().compare(module->moduleName().trimmed(), Qt::CaseInsensitive) == 0) {
                toRemove.append(it.key());
            }
        }
    }
    for (const QString& oldId : toRemove) {
        ModuleDefinition* oldMod = m_modules.take(oldId);
        emit moduleUnregistered(oldId);
        delete oldMod;
    }
    
    m_modules[module->moduleId()] = module;
    
    // Connect signals
    connect(module, &ModuleDefinition::moduleChanged, this, [this, module]() {
        emit moduleChanged(module);
    });
    
    qDebug() << "Registered module:" << module->moduleName() << "with ID:" << module->moduleId();
    emit moduleRegistered(module);
}

void ModuleManager::unregisterModule(const QString& moduleId)
{
    QString id = moduleId;
    if (!m_modules.contains(id)) {
        return;
    }
    
    ModuleDefinition* module = m_modules.take(id);
    
    qDebug() << "Unregistered module:" << id;
    emit moduleUnregistered(id);
    
    delete module;
}

ModuleDefinition* ModuleManager::getModule(const QString& moduleId) const
{
    return m_modules.value(moduleId, nullptr);
}

ModuleDefinition* ModuleManager::getModuleByName(const QString& name) const
{
    QString trimmed = name.trimmed();
    for (ModuleDefinition* mod : m_modules) {
        if (mod && mod->moduleName().trimmed().compare(trimmed, Qt::CaseInsensitive) == 0) {
            return mod;
        }
    }
    return nullptr;
}

QList<ModuleDefinition*> ModuleManager::getAllModules() const
{
    return m_modules.values();
}

QStringList ModuleManager::getModuleIds() const
{
    return m_modules.keys();
}

bool ModuleManager::saveModule(ModuleDefinition* module)
{
    if (!module || !validateModule(module)) {
        return false;
    }
    
    QString filePath = getModuleFilePath(module);
    if (filePath.isEmpty()) {
        return false;
    }
    
    QFile file(filePath);
    if (!file.open(QFile::WriteOnly)) {
        qWarning() << "Failed to open module file for writing:" << filePath;
        return false;
    }
    
    QJsonDocument doc(module->toJson());
    qint64 bytesWritten = file.write(doc.toJson());
    file.close();
    
    if (bytesWritten == -1) {
        qWarning() << "Failed to write module file:" << filePath;
        return false;
    }
    
    qDebug() << "Saved module:" << module->moduleName() << "to:" << filePath;
    return true;
}

bool ModuleManager::loadModule(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QFile::ReadOnly)) {
        qWarning() << "Failed to open module file for reading:" << filePath;
        return false;
    }
    
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    
    if (doc.isNull()) {
        qWarning() << "Invalid JSON in module file:" << filePath;
        return false;
    }
    
    ModuleDefinition* module = ModuleDefinition::fromJson(doc.object());
    if (!module) {
        qWarning() << "Failed to parse module from file:" << filePath;
        return false;
    }
    
    if (!validateModule(module)) {
        qWarning() << "Module validation failed for:" << filePath;
        delete module;
        return false;
    }
    
    registerModule(module);
    return true;
}

bool ModuleManager::exportModule(const QString& moduleId, const QString& filePath)
{
    ModuleDefinition* module = getModule(moduleId);
    if (!module) {
        return false;
    }
    
    QFile file(filePath);
    if (!file.open(QFile::WriteOnly)) {
        qWarning() << "Failed to open export file for writing:" << filePath;
        return false;
    }
    
    QJsonDocument doc(module->toJson());
    qint64 bytesWritten = file.write(doc.toJson());
    file.close();
    
    if (bytesWritten == -1) {
        qWarning() << "Failed to write export file:" << filePath;
        return false;
    }
    
    qDebug() << "Exported module:" << module->moduleName() << "to:" << filePath;
    return true;
}

bool ModuleManager::importModule(const QString& filePath)
{
    return loadModule(filePath);
}

QString ModuleManager::getModulesDirectory() const
{
    return AppSettings::modulesDirectory();
}

bool ModuleManager::ensureModulesDirectory() const
{
    QString modulesDir = getModulesDirectory();
    QDir dir(modulesDir);
    
    if (!dir.exists()) {
        if (!dir.mkpath(modulesDir)) {
            qWarning() << "Failed to create modules directory:" << modulesDir;
            return false;
        }
    }
    
    return true;
}

void ModuleManager::loadAllModules()
{
    QString modulesDir = getModulesDirectory();
    QDir dir(modulesDir);
    
    if (!dir.exists()) {
        return;
    }
    
    QStringList filters;
    filters << "*.module.json";
    
    QFileInfoList fileList = dir.entryInfoList(filters, QDir::Files, QDir::Name);
    
    for (const QFileInfo& fileInfo : fileList) {
        QString filePath = fileInfo.absoluteFilePath();
        if (!loadModule(filePath)) {
            qWarning() << "Failed to load module from:" << filePath;
        }
    }
    
    qDebug() << "Loaded" << m_modules.size() << "modules from directory:" << modulesDir;
}

void ModuleManager::reloadAllModules()
{
    QList<QString> oldIds = m_modules.keys();
    for (const QString& id : oldIds) {
        ModuleDefinition* mod = m_modules.take(id);
        emit moduleUnregistered(id);
        delete mod;
    }
    m_modules.clear();
    
    loadAllModules();
    emit modulesReloaded();
}

void ModuleManager::saveAllModules()
{
    for (ModuleDefinition* module : m_modules) {
        saveModule(module);
    }
    
    qDebug() << "Saved" << m_modules.size() << "modules to directory";
}

bool ModuleManager::validateModule(ModuleDefinition* module) const
{
    return module && module->isValid();
}

QStringList ModuleManager::getValidationErrors(ModuleDefinition* module) const
{
    if (!module) {
        return QStringList() << "Module is null";
    }
    
    return module->validationErrors();
}

QString ModuleManager::getModuleFilePath(const QString& moduleId) const
{
    QString modulesDir = getModulesDirectory();
    ModuleDefinition* mod = getModule(moduleId);
    if (mod && !mod->moduleName().trimmed().isEmpty()) {
        QString baseName = mod->moduleName().trimmed();
        baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
        return QDir(modulesDir).absoluteFilePath(QString("%1.module.json").arg(baseName));
    }
    return QDir(modulesDir).absoluteFilePath(QString("%1.module.json").arg(moduleId));
}

QString ModuleManager::getModuleFilePath(ModuleDefinition* module) const
{
    if (!module) {
        return QString();
    }
    QString modulesDir = getModulesDirectory();
    QString baseName = module->moduleName().trimmed();
    if (baseName.isEmpty()) baseName = module->moduleId();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    return QDir(modulesDir).absoluteFilePath(QString("%1.module.json").arg(baseName));
}






