#pragma once

#include "RecordingConfig.h"
#include "ProjectInfo.h"
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantMap>
#include "../boards/BoardProfile.h"
#include "CompileStats.h"
#include <memory>

class NodeGraph;

class ModuleDefinition;
class ModuleNode;
class VariableManager;

class ProjectModel : public QObject
{
    Q_OBJECT

public:
    explicit ProjectModel(QObject* parent = nullptr);
    ~ProjectModel();

    // Project properties
    ProjectInfo projectInfo() const { return m_projectInfo; }
    void setProjectInfo(const ProjectInfo& info);
    
    QString projectName() const { return m_projectInfo.name; }
    void setProjectName(const QString& name);
    
    QString projectVersion() const { return m_projectInfo.version; }
    void setProjectVersion(const QString& version);
    
    QString targetDevice() const { return m_projectInfo.targetDevice; }
    void setTargetDevice(const QString& device);

    BoardProfile boardProfile() const { return m_boardProfile; }
    /** What the last compile found. Saved with the project; setting it doesn't make the project modified. */
    const CompileStats& compileStats() const { return m_compileStats; }
    void setCompileStats(const CompileStats& stats) { m_compileStats = stats; }
    void setBoardProfile(const BoardProfile& profile);

    int optLevel() const { return m_projectInfo.optLevel; }
    void setOptLevel(int level);

    int scanRateHz() const { return m_projectInfo.scanRateHz; }
    void setScanRateHz(int hz);

    int safetyMarginPct() const { return m_projectInfo.safetyMarginPct; }
    void setSafetyMarginPct(int pct);

    // Advanced Compiler & Container Options
    bool emitChunkedContainer() const { return m_projectInfo.emitChunkedContainer; }
    void setEmitChunkedContainer(bool enable) { m_projectInfo.emitChunkedContainer = enable; setModified(true); }

    bool simplifyBoolean() const { return m_projectInfo.simplifyBoolean; }
    void setSimplifyBoolean(bool simplify) { m_projectInfo.simplifyBoolean = simplify; setModified(true); }

    bool fuseInstructions() const { return m_projectInfo.fuseInstructions; }
    void setFuseInstructions(bool fuse) { m_projectInfo.fuseInstructions = fuse; setModified(true); }

    bool enableMultiRate() const { return m_projectInfo.enableMultiRate; }
    void setEnableMultiRate(bool enable) { m_projectInfo.enableMultiRate = enable; setModified(true); }

    int rateMedDiv() const { return m_projectInfo.rateMedDiv; }
    void setRateMedDiv(int div) { m_projectInfo.rateMedDiv = div; setModified(true); }

    int rateSlowDiv() const { return m_projectInfo.rateSlowDiv; }
    void setRateSlowDiv(int div) { m_projectInfo.rateSlowDiv = div; setModified(true); }

    // Security & Cryptographic Signing
    bool signBinary() const { return m_projectInfo.signBinary; }
    void setSignBinary(bool sign) { m_projectInfo.signBinary = sign; setModified(true); }

    QString ed25519PublicKeyHex() const { return m_projectInfo.ed25519PublicKeyHex; }
    void setEd25519PublicKeyHex(const QString& pk) { m_projectInfo.ed25519PublicKeyHex = pk; setModified(true); }

    QString ed25519SecretKeyHex() const { return m_projectInfo.ed25519SecretKeyHex; }
    void setEd25519SecretKeyHex(const QString& sk) { m_projectInfo.ed25519SecretKeyHex = sk; setModified(true); }

    // Circuit Pin Configuration (aliases & debounce overrides)
    const QMap<QString, QString>& pinAliases() const { return m_pinAliases; }
    void setPinAliases(const QMap<QString, QString>& aliases) { m_pinAliases = aliases; }
    void setPinAlias(const QString& address, const QString& alias) { m_pinAliases[address] = alias; }
    QString getPinAlias(const QString& address) const { return m_pinAliases.value(address); }

    const QMap<QString, int>& pinDebounceOverrides() const { return m_pinDebounces; }
    void setPinDebounceOverrides(const QMap<QString, int>& debounces) { m_pinDebounces = debounces; }
    void setPinDebounce(const QString& address, int debounceMs) { m_pinDebounces[address] = debounceMs; }
    int getPinDebounce(const QString& address, int defaultVal = 20) const { return m_pinDebounces.value(address, defaultVal); }

    // SER & Event Recorder Configurations
    const EventRecorderConfig& eventRecorderConfig() const { return m_eventRecorderConfig; }
    void setEventRecorderConfig(const EventRecorderConfig& cfg);

    const SerConfig& serConfig() const { return m_serConfig; }
    void setSerConfig(const SerConfig& cfg);

    
    /** The variables of its pages and modules, of this project only. They live as long as it does */
    VariableManager* variables() const { return m_variables.get(); }

    // Graph management
    void addGraph(NodeGraph* graph);
    void removeGraph(NodeGraph* graph);
    void removeGraph(const QString& graphName);
    NodeGraph* getGraph(const QString& graphName) const;
    QList<NodeGraph*> graphs() const { return m_graphs; }
    /** The sheets, and the insides of the modules that are open or were */
    QList<NodeGraph*> allGraphs() const;
    QStringList graphNames() const;

    // Module management
    void addModule(ModuleDefinition* module);
    void removeModule(const QString& moduleId);
    ModuleDefinition* getModule(const QString& moduleId) const;
    ModuleDefinition* getModuleByName(const QString& name) const;
    QList<ModuleDefinition*> modules() const { return m_modules; }
    int countModuleInstances(const QString& moduleId) const;
    QList<ModuleNode*> findModuleInstances(const QString& moduleId) const;
    
    // Current graph
    NodeGraph* currentGraph() const { return m_currentGraph; }
    void setCurrentGraph(NodeGraph* graph);
    void setCurrentGraph(const QString& graphName);
    
    // Project state
    bool isModified() const { return m_modified; }
    void setModified(bool modified);
    void markModified() { setModified(true); } ///< For signals
    bool isNewProject() const { return m_newProject; }
    void setNewProject(bool newProject);
    
    QString projectFilePath() const { return m_projectFilePath; }
    void setProjectFilePath(const QString& filePath);
    
    // Serialization
    QVariantMap toVariantMap() const;
    bool fromVariantMap(const QVariantMap& data);
    bool saveToFile(const QString& filePath);
    bool loadFromFile(const QString& filePath);
    
    // Validation
    bool validate() const;
    QStringList getValidationErrors() const;
    
    // Project operations
    void newProject();
    void clearProject();

signals:
    void projectChanged();
    void graphAdded(NodeGraph* graph);
    void graphRemoved(NodeGraph* graph);
    void graphRenamed(const QString& oldName, const QString& newName);
    void currentGraphChanged(NodeGraph* graph);
    void projectModified(bool modified);
    void moduleAdded(ModuleDefinition* module);
    void moduleRemoved(const QString& moduleId);
    void moduleChanged(ModuleDefinition* module);

private:
    void updateModifiedDate();
    QString generateUniqueGraphName(const QString& baseName = "Graph") const;
    
    // Pages, modules, elements and panels only have a QPointer to it, because some of them can outlive the project
    const std::unique_ptr<VariableManager> m_variables;
    ProjectInfo m_projectInfo;
    BoardProfile m_boardProfile;
    CompileStats m_compileStats;
    QList<NodeGraph*> m_graphs;
    QList<ModuleDefinition*> m_modules;
    NodeGraph* m_currentGraph;
    QMap<QString, QString> m_pinAliases;
    QMap<QString, int> m_pinDebounces;
    EventRecorderConfig m_eventRecorderConfig;
    SerConfig m_serConfig;
    
    bool m_modified;
    bool m_newProject;
    QString m_projectFilePath;
};
