#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsUI.h"
#include "ProjectUndoController.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>

MenuActionManager::MenuActionManager(LogicElementsUI* ui, QObject* parent)
    : QObject(parent)
    , m_ui(ui)
{
}

void MenuActionManager::createActions()
{
    setupFileMenuActions();
    setupEditMenuActions();
    setupViewMenuActions();
    setupMicrocontrollerMenuActions();
    setupHelpMenuActions();
}

void MenuActionManager::setupFileMenuActions()
{
    m_ui->m_newAction = new QAction("&New Project", m_ui);
    m_ui->m_newAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/new.svg"));
    m_ui->m_newAction->setShortcut(QKeySequence::New);
    m_ui->m_newAction->setToolTip("New Project (Ctrl+N)");
    connect(m_ui->m_newAction, &QAction::triggered, m_ui, &LogicElementsUI::newProject);
    
    m_ui->m_openAction = new QAction("&Open Project...", m_ui);
    m_ui->m_openAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/open.svg"));
    m_ui->m_openAction->setShortcut(QKeySequence::Open);
    m_ui->m_openAction->setToolTip("Open Project (Ctrl+O)");
    connect(m_ui->m_openAction, &QAction::triggered, m_ui, &LogicElementsUI::openProject);
    
    m_ui->m_saveAction = new QAction("&Save", m_ui);
    m_ui->m_saveAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/save.svg"));
    m_ui->m_saveAction->setShortcut(QKeySequence::Save);
    m_ui->m_saveAction->setToolTip("Save Project (Ctrl+S)");
    connect(m_ui->m_saveAction, &QAction::triggered, m_ui, &LogicElementsUI::saveProject);
    
    m_ui->m_saveAsAction = new QAction("Save &As...", m_ui);
    m_ui->m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    m_ui->m_saveAsAction->setToolTip("Save Project As (Ctrl+Shift+S)");
    connect(m_ui->m_saveAsAction, &QAction::triggered, m_ui, &LogicElementsUI::saveProjectAs);

    m_ui->m_loadBoardConfigAction = new QAction("Load &Board Profile (.leconfig)...", m_ui);
    m_ui->m_loadBoardConfigAction->setToolTip("Load a board configuration file (.leconfig) to update pin maps, default aliases, limits, and custom nodes");
    connect(m_ui->m_loadBoardConfigAction, &QAction::triggered, m_ui, [this]() { m_ui->loadBoardConfig(); });

    m_ui->m_projectSettingsAction = new QAction("&Project Settings...", m_ui);
    m_ui->m_projectSettingsAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/project.svg"));
    m_ui->m_projectSettingsAction->setShortcut(QKeySequence("Ctrl+Alt+S"));
    m_ui->m_projectSettingsAction->setToolTip("Project Settings & Target Microcontroller (Ctrl+Alt+S)");
    connect(m_ui->m_projectSettingsAction, &QAction::triggered, m_ui, &LogicElementsUI::openProjectSettings);
    
    m_ui->m_exportAction = new QAction("&Export Circuit JSON...", m_ui);
    m_ui->m_exportAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/export.svg"));
    connect(m_ui->m_exportAction, &QAction::triggered, m_ui, &LogicElementsUI::exportConfiguration);

    m_ui->m_exportHeaderAction = new QAction("Export C Embedded &Header (.h)...", m_ui);
    connect(m_ui->m_exportHeaderAction, &QAction::triggered, m_ui, &LogicElementsUI::exportCHeader);

    m_ui->m_exportDisasmAction = new QAction("Export &Disassembly Listing...", m_ui);
    connect(m_ui->m_exportDisasmAction, &QAction::triggered, m_ui, &LogicElementsUI::exportDisassembly);

    m_ui->m_importBinaryAction = new QAction("&Import Binary Program (.lebin)...", m_ui);
    m_ui->m_importBinaryAction->setToolTip("Import a compiled .lebin binary file to inspect disassembly and flash usage");
    connect(m_ui->m_importBinaryAction, &QAction::triggered, m_ui, [this]() { m_ui->importBinaryProgram(); });

    m_ui->m_importCustomNodesAction = new QAction("Import Custom Nodes...", m_ui);
    connect(m_ui->m_importCustomNodesAction, &QAction::triggered, m_ui, &LogicElementsUI::importCustomNodes);

    m_ui->m_exportCustomNodesAction = new QAction("Export Board Custom Nodes...", m_ui);
    connect(m_ui->m_exportCustomNodesAction, &QAction::triggered, m_ui, &LogicElementsUI::exportCustomNodes);

    m_ui->m_optionsAction = new QAction("&Options...", m_ui);
    m_ui->m_optionsAction->setShortcut(QKeySequence("Ctrl+,"));
    m_ui->m_optionsAction->setToolTip("Configure application preferences, autosave, and storage options (Ctrl+,)");
    m_ui->m_optionsAction->setStatusTip("Configure application preferences, autosave, and storage options");
    connect(m_ui->m_optionsAction, &QAction::triggered, m_ui, &LogicElementsUI::openApplicationOptions);

    // Populate File menu
    QMenu* fileMenu = m_ui->menuBar()->addMenu("&File");
    fileMenu->addAction(m_ui->m_newAction);
    fileMenu->addAction(m_ui->m_openAction);
    m_ui->m_recentProjectsMenu = fileMenu->addMenu("Open &Recent");
    fileMenu->addAction(m_ui->m_saveAction);
    fileMenu->addAction(m_ui->m_saveAsAction);
    fileMenu->addAction(m_ui->m_loadBoardConfigAction);
    fileMenu->addAction(m_ui->m_projectSettingsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_ui->m_importCustomNodesAction);
    fileMenu->addAction(m_ui->m_exportCustomNodesAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_ui->m_exportAction);
    fileMenu->addAction(m_ui->m_exportHeaderAction);
    fileMenu->addAction(m_ui->m_exportDisasmAction);
    fileMenu->addAction(m_ui->m_importBinaryAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_ui->m_optionsAction);
}

// Note: setupEditMenuActions() is implemented in MenuActionManager_Edit.cpp.
// Note: setupViewMenuActions() is implemented in MenuActionManager_View.cpp.
// Note: setupMicrocontrollerMenuActions() is implemented in MenuActionManager_Microcontroller.cpp.
// Note: setupHelpMenuActions() is implemented in MenuActionManager_Help.cpp.
