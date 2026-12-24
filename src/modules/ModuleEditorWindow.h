#pragma once

#include <QtGui/QAction>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QWidget>
#include "../widgets/TitleBar.h"

class ModuleDefinition;
class NodeGraphicsScene;
class NodeGraphicsView;

class ModuleEditorWindow : public IdeWindow
{
    Q_OBJECT

public:
    explicit ModuleEditorWindow(ModuleDefinition* module, QWidget* parent = nullptr);
    ~ModuleEditorWindow();

    ModuleDefinition* moduleDefinition() const { return m_moduleDefinition; }

signals:
    void moduleSaved(ModuleDefinition* module);
    void moduleClosed(ModuleDefinition* module);

private slots:
    void onSaveModule();
    void onCloseModule();
    void onModuleChanged();

private:
    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void loadModuleContent();
    void saveModuleContent();

    ModuleDefinition* m_moduleDefinition;
    
    // UI elements
    NodeGraphicsScene* m_scene;
    NodeGraphicsView* m_view;
    QMenuBar* m_menuBar;
    QToolBar* m_toolBar;
    QStatusBar* m_statusBar;
    
    // Actions
    QAction* m_saveAction;
    QAction* m_closeAction;
};






