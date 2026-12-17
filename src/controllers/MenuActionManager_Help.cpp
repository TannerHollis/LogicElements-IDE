#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsStudio.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

void MenuActionManager::setupHelpMenuActions()
{
    QMenu* helpMenu = m_ui->menuBar()->addMenu("&Help");
    helpMenu->addAction("User Manual and Getting Started Guide", QKeySequence(Qt::Key_F1), m_ui, &LogicElementsStudio::openUserManual);
    helpMenu->addAction("Element Reference Guide", m_ui, &LogicElementsStudio::openDocumentation);
    helpMenu->addSeparator();
    helpMenu->addAction("DSP & Electrical Protection Guide", m_ui, &LogicElementsStudio::openDspProtectionGuide);
    helpMenu->addAction("Hierarchical Modules & Variables Guide", m_ui, &LogicElementsStudio::openModulesGuide);
    helpMenu->addAction("Compiler & VM Architecture Guide", m_ui, &LogicElementsStudio::openCompilerGuide);
    helpMenu->addAction("Target Microcontroller Platforms & Hardware", m_ui, &LogicElementsStudio::openPlatformGuide);
    helpMenu->addAction("Custom Peripheral Nodes Guide", m_ui, &LogicElementsStudio::openCustomNodesGuide);
    helpMenu->addAction("Board Profiles & Communications Guide", m_ui, &LogicElementsStudio::openBoardProfilesGuide);
    helpMenu->addSeparator();
    helpMenu->addAction("Open Documentation Folder...", m_ui, &LogicElementsStudio::openDocsFolder);
    helpMenu->addAction("About LogicElements...", m_ui, &LogicElementsStudio::openAboutDialog);
}
