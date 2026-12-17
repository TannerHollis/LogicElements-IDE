#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsStudio.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

void MenuActionManager::setupMicrocontrollerMenuActions()
{
    QMenu* hwMenu = m_ui->menuBar()->addMenu("&Microcontroller");
    hwMenu->addAction("Compile Circuit", QKeySequence(Qt::Key_F7), m_ui, &LogicElementsStudio::compileCircuit);
    hwMenu->addAction("Upload to Flash", QKeySequence(Qt::Key_F5), m_ui, &LogicElementsStudio::uploadCircuit);
    hwMenu->addAction("Run SIL Simulation (Desktop)", QKeySequence(Qt::Key_F6), m_ui, &LogicElementsStudio::runSilSimulation);
    hwMenu->addAction(m_ui->m_loadBoardConfigAction);
    hwMenu->addAction(m_ui->m_importBinaryAction);
    hwMenu->addSeparator();
    hwMenu->addAction("Start PLC", m_ui, &LogicElementsStudio::onRunClicked);
    hwMenu->addAction("Stop PLC", m_ui, &LogicElementsStudio::onStopClicked);
    hwMenu->addAction("Reset PLC", m_ui, &LogicElementsStudio::onResetClicked);
    hwMenu->addSeparator();
    hwMenu->addAction(m_ui->m_openSerAction);
    hwMenu->addAction(m_ui->m_openEventViewerAction);
}

// Note: setupHelpMenuActions() is implemented in MenuActionManager_Help.cpp.
