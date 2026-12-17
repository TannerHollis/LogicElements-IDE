#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/HelpController.h"
#include "src/panels/PropertiesPanel.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/nodes/NodeBase.h"

void LogicElementsIDE::openUserManual()
{
    if (m_helpController) {
        m_helpController->openGuide("USER_MANUAL.md");
    }
}

void LogicElementsIDE::openDocumentation()
{
    if (m_helpController) {
        NodeBase* curr = m_propertiesPanel ? m_propertiesPanel->currentNode() : nullptr;
        QList<QGraphicsItem*> selected = m_currentScene ? m_currentScene->selectedItems() : QList<QGraphicsItem*>();
        m_helpController->openContextualDoc(curr, selected);
    }
}

void LogicElementsIDE::openModulesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("MODULES_AND_VARIABLES_GUIDE.md");
    }
}

void LogicElementsIDE::openDspProtectionGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("DSP_AND_PROTECTION_GUIDE.md");
    }
}

void LogicElementsIDE::openCompilerGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMPILER_GUIDE.md");
    }
}

void LogicElementsIDE::openPlatformGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("PLATFORM_GUIDE.md");
    }
}

void LogicElementsIDE::openCustomNodesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("CUSTOM_NODES_GUIDE.md");
    }
}

void LogicElementsIDE::openBoardProfilesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMMUNICATIONS_BOARD_PROFILES.md");
    }
}

void LogicElementsIDE::openDocsFolder()
{
    if (m_helpController) {
        m_helpController->openDocsFolder();
    }
}

void LogicElementsIDE::openAboutDialog()
{
    if (m_helpController) {
        m_helpController->showAboutDialog();
    }
}
