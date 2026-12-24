#include "stdafx.h"
#include "MenuActionManager.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QUndoStack>

void MenuActionManager::setupEditMenu()
{
    IdeActions& a = m_actions;
    a.undo = add("&Undo", "Undo (Ctrl+Z)", QKeySequence::Undo, "undo");
    a.undo->setEnabled(false);
    a.redo = add("&Redo", "Redo (Ctrl+Y)", QKeySequence::Redo, "redo");
    a.redo->setEnabled(false);
    a.createModule = add("Create Module from Selection...", QString(), QKeySequence("Ctrl+M"));
    a.exitModuleEdit = add("Exit Module Edit");
    a.exitModuleEdit->setVisible(false);
    createAlignActions();

    QMenu* menu = m_window->menuBar()->addMenu("&Edit");
    menu->addActions({a.undo, a.redo, a.createModule});
    menu->addSeparator();

    QMenu* alignMenu = menu->addMenu("&Align");
    alignMenu->addActions({a.alignLeft, a.alignRight, a.alignTop, a.alignBottom});
    alignMenu->addSeparator();
    alignMenu->addActions({a.alignCenterH, a.alignCenterV});

    QMenu* distributeMenu = menu->addMenu("&Distribute");
    distributeMenu->addActions({a.distributeH, a.distributeV});

    menu->addSeparator();
    menu->addAction(a.snapSelected);
}

void MenuActionManager::createAlignActions()
{
    IdeActions& a = m_actions;
    a.alignLeft = add("Align Left", "Align selected nodes to the leftmost edge (Ctrl+Alt+Left)", QKeySequence("Ctrl+Alt+Left"), "align_left");
    a.alignRight = add("Align Right", "Align selected nodes to the rightmost edge (Ctrl+Alt+Right)", QKeySequence("Ctrl+Alt+Right"), "align_right");
    a.alignTop = add("Align Top", "Align selected nodes to the topmost edge (Ctrl+Alt+Up)", QKeySequence("Ctrl+Alt+Up"), "align_top");
    a.alignBottom = add("Align Bottom", "Align selected nodes to the bottommost edge (Ctrl+Alt+Down)", QKeySequence("Ctrl+Alt+Down"), "align_bottom");
    a.alignCenterH = add("Align Centers Horizontally", "Align centers of selected nodes horizontally (Ctrl+Alt+H)", QKeySequence("Ctrl+Alt+H"), "align_center_h");
    a.alignCenterV = add("Align Centers Vertically", "Align centers of selected nodes vertically (Ctrl+Alt+V)", QKeySequence("Ctrl+Alt+V"), "align_center_v");
    a.distributeH = add("Distribute Horizontally", "Equally space selected nodes horizontally", QKeySequence(), "distribute_h");
    a.distributeV = add("Distribute Vertically", "Equally space selected nodes vertically", QKeySequence(), "distribute_v");
    a.snapSelected = add("Snap Selection to Grid", "Snap all selected nodes to nearest grid lines (Ctrl+Shift+G)", QKeySequence("Ctrl+Shift+G"), "snap_selection");
}

void MenuActionManager::followUndoStack(QUndoStack* stack)
{
    connect(stack, &QUndoStack::canUndoChanged, m_actions.undo, &QAction::setEnabled);
    connect(stack, &QUndoStack::canRedoChanged, m_actions.redo, &QAction::setEnabled);

    const auto name = [](QAction* action, const QString& verb, const QString& shortcut, const QString& what) {
        const QString text = what.isEmpty() ? verb : verb + ' ' + what;
        action->setText('&' + text);
        action->setToolTip(QString("%1 (%2)").arg(text, shortcut));
    };
    connect(stack, &QUndoStack::undoTextChanged, this, [this, name](const QString& what) { name(m_actions.undo, "Undo", "Ctrl+Z", what); });
    connect(stack, &QUndoStack::redoTextChanged, this, [this, name](const QString& what) { name(m_actions.redo, "Redo", "Ctrl+Y", what); });
}
