#include "stdafx.h"
#include "MenuActionManager.h"
#include "../styles/ThemeManager.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>

MenuActionManager::MenuActionManager(IdeWindow* window, QObject* parent)
    : QObject(parent)
    , m_window(window)
{
    setupFileMenu();
    setupEditMenu();
    setupViewMenu();
    setupMicrocontrollerMenu();
    setupHelpMenu();
}

// The actions belong to the window, so that their shortcuts work in all of it
QAction* MenuActionManager::add(const QString& text, const QString& toolTip, const QKeySequence& shortcut, const QString& icon)
{
    auto* action = new QAction(text, m_window);
    if (!icon.isEmpty()) action->setIcon(themedIcon(icon));
    if (!shortcut.isEmpty()) action->setShortcut(shortcut);
    if (!toolTip.isEmpty()) action->setToolTip(toolTip);
    return action;
}

QAction* MenuActionManager::addCheckable(const QString& text, QActionGroup* group)
{
    QAction* action = add(text);
    action->setCheckable(true);
    if (group) action->setActionGroup(group);
    return action;
}

void MenuActionManager::setupFileMenu()
{
    IdeActions& a = m_actions;
    a.newProject = add("&New Project", "New Project (Ctrl+N)", QKeySequence::New, "new");
    a.openProject = add("&Open Project...", "Open Project (Ctrl+O)", QKeySequence::Open, "open");
    a.save = add("&Save", "Save Project (Ctrl+S)", QKeySequence::Save, "save");
    a.saveAs = add("Save &As...", "Save Project As (Ctrl+Shift+S)", QKeySequence::SaveAs);
    a.saveWithoutHistory = add("Save Without &History...", "Save a copy that doesn't tell what was done before, such as for a customer");
    a.saveWithoutHistory->setObjectName("saveWithoutHistoryAction");
    a.changeBoard = add("Change &Board...", "Choose another board for this project, and see what that means for the circuit");
    a.projectSettings = add("&Project Settings...", "Project Settings & Target Microcontroller (Ctrl+Alt+S)", QKeySequence("Ctrl+Alt+S"), "project");
    a.compare = add("&Compare With...", "List what differs between the open project and another project file");
    a.compare->setObjectName("compareAction");
    a.importCustomNodes = add("Import Custom Nodes...");
    a.exportCustomNodes = add("Export Board Custom Nodes...");
    a.exportCircuit = add("&Export Circuit JSON...", QString(), QKeySequence(), "export_action");
    a.exportHeader = add("Export C Embedded &Header (.h)...");
    a.exportDisassembly = add("Export &Disassembly Listing...");
    a.importBinary = add("&Import Binary Program (.lebin)...", "Import a compiled .lebin binary file to inspect disassembly and flash usage");
    a.options = add("&Options...", "Configure application preferences, autosave, and storage options (Ctrl+,)", QKeySequence("Ctrl+,"));
    a.options->setStatusTip("Configure application preferences, autosave, and storage options");

    QMenu* menu = m_window->menuBar()->addMenu("&File");
    menu->addAction(a.newProject);
    menu->addAction(a.openProject);
    m_recentProjectsMenu = menu->addMenu("Open &Recent");
    menu->addActions({a.save, a.saveAs, a.saveWithoutHistory, a.changeBoard, a.projectSettings});
    menu->addSeparator();
    menu->addAction(a.compare);
    menu->addSeparator();
    menu->addActions({a.importCustomNodes, a.exportCustomNodes});
    menu->addSeparator();
    menu->addActions({a.exportCircuit, a.exportHeader, a.exportDisassembly, a.importBinary});
    menu->addSeparator();
    menu->addAction(a.options);
}

// Note: setupEditMenu() is implemented in MenuActionManager_Edit.cpp.
// Note: setupViewMenu() is implemented in MenuActionManager_View.cpp.
// Note: setupMicrocontrollerMenu() is implemented in MenuActionManager_Microcontroller.cpp.
// Note: setupHelpMenu() is implemented in MenuActionManager_Help.cpp.
