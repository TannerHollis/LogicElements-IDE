#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsUI.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

void MenuActionManager::setupMicrocontrollerMenuActions()
{
    QMenu* hwMenu = m_ui->menuBar()->addMenu("&Microcontroller");
    hwMenu->addAction("Compile Circuit", QKeySequence(Qt::Key_F7), m_ui, &LogicElementsUI::compileCircuit);
    hwMenu->addAction("Upload to Flash", QKeySequence(Qt::Key_F5), m_ui, &LogicElementsUI::uploadCircuit);
    hwMenu->addAction("Run SIL Simulation (Desktop)", QKeySequence(Qt::Key_F6), m_ui, &LogicElementsUI::runSilSimulation);
    hwMenu->addAction(m_ui->m_loadBoardConfigAction);
    hwMenu->addAction(m_ui->m_importBinaryAction);
    hwMenu->addSeparator();
    hwMenu->addAction("Start PLC", m_ui, &LogicElementsUI::onRunClicked);
    hwMenu->addAction("Stop PLC", m_ui, &LogicElementsUI::onStopClicked);
    hwMenu->addAction("Reset PLC", m_ui, &LogicElementsUI::onResetClicked);
    hwMenu->addSeparator();
    hwMenu->addAction(m_ui->m_openSerAction);
    hwMenu->addAction(m_ui->m_openEventViewerAction);
}

void MenuActionManager::setupHelpMenuActions()
{
    QMenu* helpMenu = m_ui->menuBar()->addMenu("&Help");
    helpMenu->addAction("User Manual and Getting Started Guide", QKeySequence(Qt::Key_F1), m_ui, &LogicElementsUI::openUserManual);
    helpMenu->addAction("Element Reference Guide", m_ui, &LogicElementsUI::openDocumentation);
    helpMenu->addSeparator();
    helpMenu->addAction("DSP & Electrical Protection Guide", m_ui, &LogicElementsUI::openDspProtectionGuide);
    helpMenu->addAction("Hierarchical Modules & Variables Guide", m_ui, &LogicElementsUI::openModulesGuide);
    helpMenu->addAction("Compiler & VM Architecture Guide", m_ui, &LogicElementsUI::openCompilerGuide);
    helpMenu->addAction("Target Microcontroller Platforms & Hardware", m_ui, &LogicElementsUI::openPlatformGuide);
    helpMenu->addAction("Custom Peripheral Nodes Guide", m_ui, &LogicElementsUI::openCustomNodesGuide);
    helpMenu->addAction("Board Profiles & Communications Guide", m_ui, &LogicElementsUI::openBoardProfilesGuide);
    helpMenu->addSeparator();
    helpMenu->addAction("Open Documentation Folder...", m_ui, &LogicElementsUI::openDocsFolder);
    helpMenu->addAction("About LogicElements...", m_ui, &LogicElementsUI::openAboutDialog);
}
