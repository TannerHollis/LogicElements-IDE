#include "stdafx.h"
#include "MenuActionManager.h"
#include "../../LogicElementsIDE.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

void MenuActionManager::setupHelpMenuActions()
{
    QMenu* helpMenu = m_ui->menuBar()->addMenu("&Help");
    helpMenu->addAction("User Manual and Getting Started Guide", QKeySequence(Qt::Key_F1), m_ui, &LogicElementsIDE::openUserManual);
    helpMenu->addAction("Element Reference Guide", m_ui, &LogicElementsIDE::openDocumentation);
    helpMenu->addSeparator();
    helpMenu->addAction("DSP & Electrical Protection Guide", m_ui, &LogicElementsIDE::openDspProtectionGuide);
    helpMenu->addAction("Hierarchical Modules & Variables Guide", m_ui, &LogicElementsIDE::openModulesGuide);
    helpMenu->addAction("Compiler & VM Architecture Guide", m_ui, &LogicElementsIDE::openCompilerGuide);
    helpMenu->addAction("Target Microcontroller Platforms & Hardware", m_ui, &LogicElementsIDE::openPlatformGuide);
    helpMenu->addAction("Custom Peripheral Nodes Guide", m_ui, &LogicElementsIDE::openCustomNodesGuide);
    helpMenu->addAction("Board Profiles & Communications Guide", m_ui, &LogicElementsIDE::openBoardProfilesGuide);
    helpMenu->addSeparator();
    helpMenu->addAction("Open Documentation Folder...", m_ui, &LogicElementsIDE::openDocsFolder);
    helpMenu->addAction("About LogicElements...", m_ui, &LogicElementsIDE::openAboutDialog);
}
