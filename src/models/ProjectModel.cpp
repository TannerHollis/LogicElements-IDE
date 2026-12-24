#include "stdafx.h"
#include "ProjectModel.h"
#include "NodeGraph.h"
#include "../nodes/NodeBase.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../variables/VariableManager.h"
#include "RecordingConfig.h"
#include "ProjectInfo.h"
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDebug>

ProjectModel::ProjectModel(QObject* parent)
    : QObject(parent)
    , m_variables(std::make_unique<VariableManager>())
    , m_currentGraph(nullptr)
    , m_modified(false)
    , m_newProject(true)
{
    // Initialize default project info
    m_projectInfo.name = "Untitled Project";
    m_projectInfo.version = "1.0.0";
    m_projectInfo.description = "Logic Elements Project";
    m_projectInfo.targetDevice = "Generic Microcontroller";
    m_projectInfo.createdDate = QDateTime::currentDateTime();
    m_projectInfo.modifiedDate = QDateTime::currentDateTime();
}

ProjectModel::~ProjectModel()
{
    // Nobody has to hear of each variable that goes: the inspector would build itself anew every time
    m_variables->blockSignals(true);
    qDeleteAll(m_graphs);
    m_graphs.clear();
    m_variables->clearVariables(); // at once, and not module by module with the others worked out again in between
    qDeleteAll(m_modules);
    m_modules.clear();
}

void ProjectModel::setProjectInfo(const ProjectInfo& info)
{
    m_projectInfo = info;
    emit projectChanged();
    setModified(true);
}

void ProjectModel::setProjectName(const QString& name)
{
    if (m_projectInfo.name != name) {
        m_projectInfo.name = name;
        emit projectChanged();
        setModified(true);
    }
}

void ProjectModel::setProjectVersion(const QString& version)
{
    if (m_projectInfo.version != version) {
        m_projectInfo.version = version;
        emit projectChanged();
        setModified(true);
    }
}

void ProjectModel::setTargetDevice(const QString& device)
{
    if (m_projectInfo.targetDevice != device) {
        m_projectInfo.targetDevice = device;
        emit projectChanged();
        setModified(true);
    }
}

void ProjectModel::setBoardProfile(const BoardProfile& profile)
{
    m_boardProfile = profile;
    if (!profile.name().isEmpty()) {
        m_projectInfo.targetDevice = profile.name();
    }
    emit projectChanged();
    setModified(true);
}

void ProjectModel::setOptLevel(int level)
{
    if (m_projectInfo.optLevel != level) {
        m_projectInfo.optLevel = level;
        emit projectChanged();
        setModified(true);
    }
}

void ProjectModel::setScanRateHz(int hz)
{
    if (m_projectInfo.scanRateHz != hz) {
        m_projectInfo.scanRateHz = hz;
        emit projectChanged();
        setModified(true);
    }
}

void ProjectModel::setSafetyMarginPct(int pct)
{
    if (m_projectInfo.safetyMarginPct != pct) {
        m_projectInfo.safetyMarginPct = pct;
        emit projectChanged();
        setModified(true);
    }
}

void ProjectModel::setEventRecorderConfig(const EventRecorderConfig& cfg)
{
    m_eventRecorderConfig = cfg;
    emit projectChanged();
    setModified(true);
}

void ProjectModel::setSerConfig(const SerConfig& cfg)
{
    m_serConfig = cfg;
    emit projectChanged();
    setModified(true);
}


void ProjectModel::addGraph(NodeGraph* graph)
{
    if (!graph || m_graphs.contains(graph)) {
        return;
    }
    
    graph->setVariables(variables());
    m_graphs.append(graph);
    emit graphAdded(graph);
    setModified(true);
    
    // Set as current graph if it's the first one
    if (!m_currentGraph) {
        setCurrentGraph(graph);
    }
}

void ProjectModel::removeGraph(NodeGraph* graph)
{
    if (!graph || !m_graphs.contains(graph)) {
        return;
    }
    
    // If this is the current graph, clear it
    if (m_currentGraph == graph) {
        setCurrentGraph(nullptr);
    }
    
    m_graphs.removeAll(graph);
    emit graphRemoved(graph);
    setModified(true);
    
    delete graph;
}

void ProjectModel::removeGraph(const QString& graphName)
{
    NodeGraph* graph = getGraph(graphName);
    if (graph) {
        removeGraph(graph);
    }
}

NodeGraph* ProjectModel::getGraph(const QString& graphName) const
{
    for (NodeGraph* graph : m_graphs) {
        if (graph->name() == graphName) {
            return graph;
        }
    }
    return nullptr;
}

QList<NodeGraph*> ProjectModel::allGraphs() const
{
    QList<NodeGraph*> graphs = m_graphs;
    for (const ModuleDefinition* module : m_modules) graphs.append(module ? module->graph() : nullptr);
    graphs.removeAll(nullptr);
    return graphs;
}

QStringList ProjectModel::graphNames() const
{
    QStringList names;
    for (NodeGraph* graph : m_graphs) {
        names.append(graph->name());
    }
    return names;
}

void ProjectModel::setCurrentGraph(NodeGraph* graph)
{
    if (m_currentGraph != graph) {
        m_currentGraph = graph;
        emit currentGraphChanged(graph);
    }
}

void ProjectModel::setCurrentGraph(const QString& graphName)
{
    NodeGraph* graph = getGraph(graphName);
    setCurrentGraph(graph);
}

void ProjectModel::setModified(bool modified)
{
    if (m_modified != modified) {
        m_modified = modified;
        if (modified) {
            updateModifiedDate();
        }
        emit projectModified(modified);
    }
}

void ProjectModel::setNewProject(bool newProject)
{
    m_newProject = newProject;
}

void ProjectModel::setProjectFilePath(const QString& filePath)
{
    m_projectFilePath = filePath;
    setNewProject(false);
}

// Note: toVariantMap(), fromVariantMap(), saveToFile(), and loadFromFile()
// are implemented in ProjectModel_Serialization.cpp.

bool ProjectModel::validate() const
{
    return getValidationErrors().isEmpty();
}

QStringList ProjectModel::getValidationErrors() const
{
    QStringList errors;
    
    // Check project info
    if (m_projectInfo.name.isEmpty()) {
        errors.append("Project name cannot be empty");
    }
    
    if (m_projectInfo.version.isEmpty()) {
        errors.append("Project version cannot be empty");
    }
    
    // Check graphs
    QStringList graphNames;
    for (NodeGraph* graph : m_graphs) {
        if (graphNames.contains(graph->name())) {
            errors.append(QString("Duplicate graph name: %1").arg(graph->name()));
        } else {
            graphNames.append(graph->name());
        }
        
        if (!graph->validate()) {
            errors.append(QString("Graph '%1' has validation errors").arg(graph->name()));
        }
    }
    
    return errors;
}

void ProjectModel::newProject()
{
    clearProject();
    
    m_projectInfo.name = "Untitled Project";
    m_projectInfo.version = "1.0.0";
    m_projectInfo.description.clear();
    m_projectInfo.author.clear();
    m_projectInfo.site.clear();
    m_projectInfo.scanRateHz = 0;
    m_projectInfo.targetDevice = "Generic Microcontroller";
    m_projectInfo.createdDate = QDateTime::currentDateTime();
    m_projectInfo.modifiedDate = QDateTime::currentDateTime();
    
    m_projectFilePath.clear();
    setNewProject(true);
    setModified(false);
    
    emit projectChanged();
}

void ProjectModel::clearProject()
{
    m_compileStats = {};
    qDeleteAll(m_graphs);
    m_graphs.clear();
    qDeleteAll(m_modules);
    m_modules.clear();
    m_currentGraph = nullptr;
    m_pinAliases.clear();
    m_pinDebounces.clear();
    
    emit projectChanged();
}

void ProjectModel::addModule(ModuleDefinition* module)
{
    if (!module || m_modules.contains(module)) return;
    
    for (ModuleDefinition* existing : m_modules) {
        if (existing && existing->moduleId() == module->moduleId()) {
            return;
        }
    }
    
    module->setParent(this);
    module->setVariables(variables());
    m_modules.append(module);
    
    connect(module, &ModuleDefinition::moduleChanged, this, [this, module]() {
        setModified(true);
        emit moduleChanged(module);
    });
    
    setModified(true);
    emit moduleAdded(module);
    emit projectChanged();
}

void ProjectModel::removeModule(const QString& moduleId)
{
    for (int i = 0; i < m_modules.size(); ++i) {
        if (m_modules[i] && m_modules[i]->moduleId() == moduleId) {
            ModuleDefinition* mod = m_modules.takeAt(i);
            emit moduleRemoved(moduleId);
            if (mod) mod->deleteLater();
            setModified(true);
            emit projectChanged();
            return;
        }
    }
}

ModuleDefinition* ProjectModel::getModule(const QString& moduleId) const
{
    for (ModuleDefinition* mod : m_modules) {
        if (mod && mod->moduleId() == moduleId) {
            return mod;
        }
    }
    return nullptr;
}

ModuleDefinition* ProjectModel::getModuleByName(const QString& name) const
{
    for (ModuleDefinition* mod : m_modules) {
        if (mod && mod->moduleName().compare(name, Qt::CaseInsensitive) == 0) {
            return mod;
        }
    }
    return nullptr;
}

int ProjectModel::countModuleInstances(const QString& moduleId) const
{
    return findModuleInstances(moduleId).size();
}

QList<ModuleNode*> ProjectModel::findModuleInstances(const QString& moduleId) const
{
    QList<ModuleNode*> instances;
    for (NodeGraph* g : m_graphs) {
        if (!g) continue;
        for (NodeBase* n : g->nodes()) {
            if (auto* modNode = qobject_cast<ModuleNode*>(n)) {
                if (modNode->definition() && modNode->definition()->moduleId() == moduleId) {
                    instances.append(modNode);
                }
            }
        }
    }
    return instances;
}

void ProjectModel::updateModifiedDate()
{
    m_projectInfo.modifiedDate = QDateTime::currentDateTime();
}

QString ProjectModel::generateUniqueGraphName(const QString& baseName) const
{
    QString name = baseName;
    int counter = 1;
    
    while (graphNames().contains(name)) {
        name = QString("%1 %2").arg(baseName).arg(counter);
        counter++;
    }
    
    return name;
}
