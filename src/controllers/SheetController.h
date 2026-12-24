#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtGui/QColor>
#include "DockLayoutManager.h"

class ModuleDefinition;
class NodeGraph;
class NodeGraphicsScene;
class NodeGraphicsView;
class ProjectModel;
class QTabWidget;
class QToolButton;
class QWidget;

/**
 * @brief Owns the tabs in the middle of the main window, with the sheets of the project and the open modules,
 * and knows which one is in front.
 */
class SheetController : public QObject
{
    Q_OBJECT

public:
    SheetController(QWidget* window, ProjectModel* project, const IdePanels& panels, QObject* parent = nullptr);

    QTabWidget* tabWidget() const { return m_tabWidget; }
    NodeGraphicsView* currentView() const;
    NodeGraphicsScene* currentScene() const;
    /** Of the sheets and the open modules */
    QList<NodeGraphicsView*> views() const;
    QList<NodeGraphicsScene*> scenes() const;
    static NodeGraphicsView* viewIn(QWidget* page);

    void createSheet();
    /** Opens a tab for each sheet of the project, and returns false if it has none */
    bool openProjectSheets();
    void makeCurrent(int index);
    /** Closes everything without asking, because another project comes */
    void closeAll();
    void closeSheet(int index);
    void closeOtherTabs(int keepIndex);
    void closeTabsToRight(int fromIndex);
    void renameTab(int index);
    void duplicateTab(int index);
    void syncProjectModel();

    static bool isModuleTab(const QWidget* page);
    /** The tab where this module is open, or -1 */
    int moduleTab(const QString& moduleId) const;
    void openModuleTab(QWidget* page, const QString& name);
    void closeModuleTab(int index);
    void exitModuleEditMode();
    void updateModuleEditorOverlay(QWidget* page, ModuleDefinition* module = nullptr);
    void updateAllModuleEditorOverlays();

    /** Connects the scene of a new tab with its graph, and tells the other controllers about it */
    void bind(NodeGraphicsView* view, NodeGraph* graph);
    void applyTheme(const QColor& canvasBg);

signals:
    /** A sheet or a module got a canvas. It is filled, but no tab shows it yet */
    void canvasCreated(NodeGraphicsView* view, NodeGraph* graph);
    void currentSceneChanged(NodeGraphicsScene* scene);
    /** A sheet was copied. Nothing has counted its elements yet */
    void sheetDuplicated();
    void moduleOpenRequested(ModuleDefinition* module);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void createTabs();
    void showTabBarContextMenu(const QPoint& pos);
    void updateAddTabButtonPosition();
    void onCurrentChanged(int index);
    void setCurrentView(NodeGraphicsView* view);
    void updateVariableContext(int index);
    NodeGraphicsView* createSheetView(NodeGraph* graph);
    void showNewSheet(NodeGraph* graph);
    void renameModule(int index, const QString& newName);
    void renameSheet(int index, const QString& oldName, const QString& newName);
    void duplicateModule(ModuleDefinition* module);
    void duplicateSheet(NodeGraph* graph);
    static NodeGraph* graphOf(const QWidget* page);

    QWidget* m_window;
    ProjectModel* m_projectModel;
    IdePanels m_panels;
    QTabWidget* m_tabWidget = nullptr;
    QToolButton* m_addTabButton = nullptr;
    QPointer<NodeGraphicsView> m_currentView;
    QPointer<NodeGraphicsScene> m_currentScene;
};
