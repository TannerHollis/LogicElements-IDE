#pragma once

#include <QtCore/QObject>

class NodeGraphicsScene;
class ModuleDefinition;
class NodeBase;

/**
 * @brief Coordinates module subcircuit editing, serialization, and boundary pin synchronization
 * on a NodeGraphicsScene.
 */
class ModuleCanvasCoordinator : public QObject
{
    Q_OBJECT

public:
    explicit ModuleCanvasCoordinator(NodeGraphicsScene* scene, QObject* parent = nullptr);
    ~ModuleCanvasCoordinator() override = default;

    bool isModuleEditMode() const { return m_moduleEditMode; }
    ModuleDefinition* editingModule() const { return m_editingModule; }

    void setModuleEditMode(bool editMode, ModuleDefinition* module);
    void enterModuleEditMode(ModuleDefinition* module);
    void exitModuleEditMode();

    void loadModuleContent(ModuleDefinition* module);
    void saveModuleContent(ModuleDefinition* module);

    void handleModuleBoundaryNode(NodeBase* node);
    void handleModuleBoundaryNodeRemoval(NodeBase* node);

    void syncEditingModuleFromGraph();

private:
    NodeGraphicsScene* m_scene = nullptr;
    bool m_moduleEditMode = false;
    ModuleDefinition* m_editingModule = nullptr;
};
