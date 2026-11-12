#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsUI.h"
#include "ProjectUndoController.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>
#include <QtGui/QUndoStack>

void MenuActionManager::setupEditMenuActions()
{
    m_ui->m_undoAction = new QAction("&Undo", m_ui);
    m_ui->m_undoAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/undo.svg"));
    m_ui->m_undoAction->setShortcut(QKeySequence::Undo);
    m_ui->m_undoAction->setToolTip("Undo (Ctrl+Z)");
    m_ui->m_undoAction->setEnabled(false);
    connect(m_ui->m_undoAction, &QAction::triggered, m_ui, &LogicElementsUI::undo);
    
    m_ui->m_redoAction = new QAction("&Redo", m_ui);
    m_ui->m_redoAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/redo.svg"));
    m_ui->m_redoAction->setShortcut(QKeySequence::Redo);
    m_ui->m_redoAction->setToolTip("Redo (Ctrl+Y)");
    m_ui->m_redoAction->setEnabled(false);
    connect(m_ui->m_redoAction, &QAction::triggered, m_ui, &LogicElementsUI::redo);

    m_ui->m_undoStack = m_ui->m_projectUndoController ? m_ui->m_projectUndoController->undoStack() : new QUndoStack(m_ui);
    m_ui->m_undoStack->setUndoLimit(AppSettings::instance()->undoLimit());
    connect(m_ui->m_undoStack, &QUndoStack::canUndoChanged, m_ui->m_undoAction, &QAction::setEnabled);
    connect(m_ui->m_undoStack, &QUndoStack::canRedoChanged, m_ui->m_redoAction, &QAction::setEnabled);
    connect(m_ui->m_undoStack, &QUndoStack::undoTextChanged, m_ui, [this](const QString& text) {
        if (!m_ui->m_undoAction) return;
        if (text.isEmpty()) {
            m_ui->m_undoAction->setText("&Undo");
            m_ui->m_undoAction->setToolTip("Undo (Ctrl+Z)");
        } else {
            m_ui->m_undoAction->setText(QString("&Undo %1").arg(text));
            m_ui->m_undoAction->setToolTip(QString("Undo %1 (Ctrl+Z)").arg(text));
        }
    });
    connect(m_ui->m_undoStack, &QUndoStack::redoTextChanged, m_ui, [this](const QString& text) {
        if (!m_ui->m_redoAction) return;
        if (text.isEmpty()) {
            m_ui->m_redoAction->setText("&Redo");
            m_ui->m_redoAction->setToolTip("Redo (Ctrl+Y)");
        } else {
            m_ui->m_redoAction->setText(QString("&Redo %1").arg(text));
            m_ui->m_redoAction->setToolTip(QString("Redo %1 (Ctrl+Y)").arg(text));
        }
    });

    m_ui->m_exitModuleEditAction = new QAction("Exit Module Edit", m_ui);
    m_ui->m_exitModuleEditAction->setVisible(false);
    connect(m_ui->m_exitModuleEditAction, &QAction::triggered, m_ui, &LogicElementsUI::exitModuleEditMode);

    // Alignment and Organization Actions
    m_ui->m_alignLeftAction = new QAction("Align Left", m_ui);
    m_ui->m_alignLeftAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_left.svg"));
    m_ui->m_alignLeftAction->setShortcut(QKeySequence("Ctrl+Alt+Left"));
    m_ui->m_alignLeftAction->setToolTip("Align selected nodes to the leftmost edge (Ctrl+Alt+Left)");
    connect(m_ui->m_alignLeftAction, &QAction::triggered, m_ui, &LogicElementsUI::alignLeft);

    m_ui->m_alignRightAction = new QAction("Align Right", m_ui);
    m_ui->m_alignRightAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_right.svg"));
    m_ui->m_alignRightAction->setShortcut(QKeySequence("Ctrl+Alt+Right"));
    m_ui->m_alignRightAction->setToolTip("Align selected nodes to the rightmost edge (Ctrl+Alt+Right)");
    connect(m_ui->m_alignRightAction, &QAction::triggered, m_ui, &LogicElementsUI::alignRight);

    m_ui->m_alignTopAction = new QAction("Align Top", m_ui);
    m_ui->m_alignTopAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_top.svg"));
    m_ui->m_alignTopAction->setShortcut(QKeySequence("Ctrl+Alt+Up"));
    m_ui->m_alignTopAction->setToolTip("Align selected nodes to the topmost edge (Ctrl+Alt+Up)");
    connect(m_ui->m_alignTopAction, &QAction::triggered, m_ui, &LogicElementsUI::alignTop);

    m_ui->m_alignBottomAction = new QAction("Align Bottom", m_ui);
    m_ui->m_alignBottomAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_bottom.svg"));
    m_ui->m_alignBottomAction->setShortcut(QKeySequence("Ctrl+Alt+Down"));
    m_ui->m_alignBottomAction->setToolTip("Align selected nodes to the bottommost edge (Ctrl+Alt+Down)");
    connect(m_ui->m_alignBottomAction, &QAction::triggered, m_ui, &LogicElementsUI::alignBottom);

    m_ui->m_alignCenterHAction = new QAction("Align Centers Horizontally", m_ui);
    m_ui->m_alignCenterHAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_center_h.svg"));
    m_ui->m_alignCenterHAction->setShortcut(QKeySequence("Ctrl+Alt+H"));
    m_ui->m_alignCenterHAction->setToolTip("Align centers of selected nodes horizontally (Ctrl+Alt+H)");
    connect(m_ui->m_alignCenterHAction, &QAction::triggered, m_ui, &LogicElementsUI::alignCenterH);

    m_ui->m_alignCenterVAction = new QAction("Align Centers Vertically", m_ui);
    m_ui->m_alignCenterVAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/align_center_v.svg"));
    m_ui->m_alignCenterVAction->setShortcut(QKeySequence("Ctrl+Alt+V"));
    m_ui->m_alignCenterVAction->setToolTip("Align centers of selected nodes vertically (Ctrl+Alt+V)");
    connect(m_ui->m_alignCenterVAction, &QAction::triggered, m_ui, &LogicElementsUI::alignCenterV);

    m_ui->m_distributeHAction = new QAction("Distribute Horizontally", m_ui);
    m_ui->m_distributeHAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/distribute_h.svg"));
    m_ui->m_distributeHAction->setToolTip("Equally space selected nodes horizontally");
    connect(m_ui->m_distributeHAction, &QAction::triggered, m_ui, &LogicElementsUI::distributeH);

    m_ui->m_distributeVAction = new QAction("Distribute Vertically", m_ui);
    m_ui->m_distributeVAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/distribute_v.svg"));
    m_ui->m_distributeVAction->setToolTip("Equally space selected nodes vertically");
    connect(m_ui->m_distributeVAction, &QAction::triggered, m_ui, &LogicElementsUI::distributeV);

    m_ui->m_snapSelectedAction = new QAction("Snap Selection to Grid", m_ui);
    m_ui->m_snapSelectedAction->setIcon(QIcon(":/LogicElementsUI/resources/icons/snap_selection.svg"));
    m_ui->m_snapSelectedAction->setShortcut(QKeySequence("Ctrl+Shift+G"));
    m_ui->m_snapSelectedAction->setToolTip("Snap all selected nodes to nearest grid lines (Ctrl+Shift+G)");
    connect(m_ui->m_snapSelectedAction, &QAction::triggered, m_ui, &LogicElementsUI::snapSelectedToGrid);

    // Edit menu
    QMenu* editMenu = m_ui->menuBar()->addMenu("&Edit");
    editMenu->addAction(m_ui->m_undoAction);
    editMenu->addAction(m_ui->m_redoAction);
    editMenu->addAction("Create Module from Selection...", QKeySequence("Ctrl+M"), m_ui, &LogicElementsUI::createModuleFromSelection);
    editMenu->addSeparator();

    QMenu* alignMenu = editMenu->addMenu("&Align");
    alignMenu->addAction(m_ui->m_alignLeftAction);
    alignMenu->addAction(m_ui->m_alignRightAction);
    alignMenu->addAction(m_ui->m_alignTopAction);
    alignMenu->addAction(m_ui->m_alignBottomAction);
    alignMenu->addSeparator();
    alignMenu->addAction(m_ui->m_alignCenterHAction);
    alignMenu->addAction(m_ui->m_alignCenterVAction);

    QMenu* distMenu = editMenu->addMenu("&Distribute");
    distMenu->addAction(m_ui->m_distributeHAction);
    distMenu->addAction(m_ui->m_distributeVAction);

    editMenu->addSeparator();
    editMenu->addAction(m_ui->m_snapSelectedAction);
}
