#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointF>

class LogicElementsStudio;
class ModuleDefinition;
class ModuleNode;

/**
 * @brief Controller that manages module instances, subcircuit editing tabs,
 * module definition dialogs, make-unique cloning, and My Modules persistence.
 */
class ModuleWorkspaceController : public QObject
{
    Q_OBJECT

public:
    explicit ModuleWorkspaceController(LogicElementsStudio* ui, QObject* parent = nullptr);
    ~ModuleWorkspaceController() override = default;

    void createModuleInstance(ModuleDefinition* module, const QPointF& position);
    void setupModuleNodeConnections(ModuleNode* mod);
    void openModuleDefinitionDialog(ModuleNode* node);
    void openModuleDefinitionDialogForDef(ModuleDefinition* def, int initialTab = 0);
    void onModuleMakeUnique(ModuleNode* node);
    void deleteProjectModule(ModuleDefinition* modDef);
    void saveModuleToMyModules(ModuleDefinition* modDef);
    void deleteMyModule(ModuleDefinition* modDef);
    void openModuleEditor(ModuleDefinition* module, ModuleNode* originInstance = nullptr);
    void createModuleFromSelection();

private:
    LogicElementsStudio* m_ui = nullptr;
};
