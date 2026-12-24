#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include "DockLayoutManager.h"

class CompilationController;
class IdeWindow;
class ModuleDefinition;
class ModuleWorkspaceController;
class NodeBase;
class NodeGraph;
class NodeGraphicsScene;
class ProjectModel;
class ProjectUndoController;
class RegionNode;
class SheetController;

/** Puts new elements, modules and regions on the canvas in front */
class PlacementController : public QObject
{
    Q_OBJECT

public:
    PlacementController(IdeWindow* window, ProjectModel* project, SheetController* sheets, const IdePanels& panels, ProjectUndoController* undo,
                        CompilationController* compilation, ModuleWorkspaceController* modules, QObject* parent = nullptr);

    /** For a new canvas: what is dropped on it */
    void attach(NodeGraphicsScene* scene);

    /** nodeType is a type of the catalog, or "Module:" or "MyModule:" with the ID of a module */
    void createNodeAtPosition(const QString& nodeType, const QPointF& position);
    /** Around the selection, or at fallbackPos if there is none. Asks for the subtitle if it isn't given */
    RegionNode* createRegionFromSelection(const QPointF& fallbackPos = QPointF(), const QString& subtitle = QString());

private:
    /** Null if nodeType names no module */
    ModuleDefinition* requestedModule(const QString& nodeType);
    bool placeElement(NodeGraphicsScene* scene, const QString& nodeType, const QPointF& position);
    void followPort(NodeBase* node, ModuleDefinition* module);
    static void keepInModule(const NodeGraphicsScene* scene);
    QString askSubtitle();
    static QRectF regionAround(const NodeGraphicsScene* scene, const QPointF& fallbackPos);
    NodeGraph* graphOf(const NodeGraphicsScene* scene) const;

    IdeWindow* m_window;
    ProjectModel* m_projectModel;
    SheetController* m_sheets;
    IdePanels m_panels;
    ProjectUndoController* m_undo;
    CompilationController* m_compilation;
    ModuleWorkspaceController* m_modules;
};
