#pragma once

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>

class ModuleDefinition;

class ModuleManager : public QObject
{
    Q_OBJECT

public:
    static ModuleManager* instance();
    
    // Module management
    void registerModule(ModuleDefinition* module);
    void unregisterModule(const QString& moduleId);
    ModuleDefinition* getModule(const QString& moduleId) const;
    ModuleDefinition* getModuleByName(const QString& name) const;
    QList<ModuleDefinition*> getAllModules() const;
    QStringList getModuleIds() const;
    
    // File operations
    bool saveModule(ModuleDefinition* module);
    bool loadModule(const QString& filePath);
    bool exportModule(const QString& moduleId, const QString& filePath);
    bool importModule(const QString& filePath);
    
    // Directory management
    QString getModulesDirectory() const;
    bool ensureModulesDirectory() const;
    
    // Module loading/saving
    void loadAllModules();
    void reloadAllModules();
    void saveAllModules();
    
    // Module validation
    bool validateModule(ModuleDefinition* module) const;
    QStringList getValidationErrors(ModuleDefinition* module) const;

signals:
    void moduleRegistered(ModuleDefinition* module);
    void moduleUnregistered(const QString& moduleId);
    void moduleChanged(ModuleDefinition* module);
    void modulesReloaded();

private:
    explicit ModuleManager(QObject* parent = nullptr);
    ~ModuleManager();
    
    QString getModuleFilePath(const QString& moduleId) const;
    QString getModuleFilePath(ModuleDefinition* module) const;
    
    QMap<QString, ModuleDefinition*> m_modules;
    static ModuleManager* s_instance;
};






