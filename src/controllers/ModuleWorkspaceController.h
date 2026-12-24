#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPair>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include "DockLayoutManager.h"

class CompilationController;
class IdeWindow;
class JsonSerializer;
class ModuleDefinition;
class ModuleNode;
class NodeBase;
class NodeGraph;
class NodeGraphicsScene;
class NodeGraphicsView;
class ProjectModel;
class ProjectUndoController;
class QLabel;
class SheetController;
class VariableDefinition;

/**
 * @brief The modules of the project: opens and edits them, makes them from a selection, places and deletes them,
 * and keeps them in My Modules on this computer.
 */
class ModuleWorkspaceController : public QObject
{
    Q_OBJECT

public:
    ModuleWorkspaceController(IdeWindow* window, ProjectModel* project, JsonSerializer* serializer, SheetController* sheets, const IdePanels& panels,
                              ProjectUndoController* undo, CompilationController* compilation, QLabel* statusLabel, QObject* parent = nullptr);

    /** For a new canvas: its modules open and can be edited */
    void attach(NodeGraphicsScene* scene, NodeGraph* graph);

    void createModuleInstance(ModuleDefinition* module, const QPointF& position);
    void createModuleFromSelection();
    void deleteProjectModule(ModuleDefinition* module);
    void saveModuleToMyModules(ModuleDefinition* module);
    void deleteMyModule(ModuleDefinition* module);

    void openModuleEditor(ModuleDefinition* module);
    /** Shows an element, and opens the module that has it if no tab does */
    void navigateToNode(NodeBase* target);

private:
    using Instance = QPair<NodeGraph*, ModuleNode*>;

    void followModuleNode(NodeBase* node);
    void openModuleDefinitionDialog(ModuleNode* node);
    void editDefinition(ModuleDefinition* module, int initialTab = 0);
    void makeUnique(ModuleNode* node);
    QString askUniqueName(const QString& baseName);

    NodeGraph* graphOf(ModuleDefinition* module);
    QWidget* createEditorPage(ModuleDefinition* module, NodeGraph* graph);
    void keepInterface(ModuleDefinition* module, NodeGraph* graph);
    void placeInModule(NodeGraphicsScene* scene, NodeGraph* graph, const QString& nodeType, const QPointF& position);
    bool showIn(NodeGraphicsView* view, NodeBase* target);

    QList<Instance> instancesOf(ModuleDefinition* module) const;
    bool confirmDelete(const QString& name, int instances);
    static void destroy(const Instance& instance);

    static QString fileInMyModules(const QString& moduleName);
    bool confirmOverwrite(const ModuleDefinition* module, const QString& file);
    /** Variables of the project that the module uses, and has to take along */
    static QList<VariableDefinition*> projectVariablesOf(const ModuleDefinition* module);
    void announceConverted(const ModuleDefinition* module, const QList<VariableDefinition*>& variables);
    static ModuleDefinition* selfContainedCopy(const ModuleDefinition* module, const QString& file, const QList<VariableDefinition*>& variables);

    void announce(const QString& message);

    IdeWindow* m_window;
    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    SheetController* m_sheets;
    IdePanels m_panels;
    ProjectUndoController* m_undo;
    CompilationController* m_compilation;
    QLabel* m_statusLabel;
};
