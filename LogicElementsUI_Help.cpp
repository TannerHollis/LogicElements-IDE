#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/controllers/HelpController.h"
#include "src/panels/PropertiesPanel.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/nodes/NodeBase.h"

void LogicElementsUI::openUserManual()
{
    if (m_helpController) {
        m_helpController->openGuide("USER_MANUAL.md");
    }
}

void LogicElementsUI::openDocumentation()
{
    if (m_helpController) {
        NodeBase* curr = m_propertiesPanel ? m_propertiesPanel->currentNode() : nullptr;
        QList<QGraphicsItem*> selected = m_currentScene ? m_currentScene->selectedItems() : QList<QGraphicsItem*>();
        m_helpController->openContextualDoc(curr, selected);
    }
}

void LogicElementsUI::openModulesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("MODULES_AND_VARIABLES_GUIDE.md");
    }
}

void LogicElementsUI::openDspProtectionGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("DSP_AND_PROTECTION_GUIDE.md");
    }
}

void LogicElementsUI::openCompilerGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMPILER_GUIDE.md");
    }
}

void LogicElementsUI::openPlatformGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("PLATFORM_GUIDE.md");
    }
}

void LogicElementsUI::openCustomNodesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("CUSTOM_NODES_GUIDE.md");
    }
}

void LogicElementsUI::openBoardProfilesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMMUNICATIONS_BOARD_PROFILES.md");
    }
}

void LogicElementsUI::openDocsFolder()
{
    if (m_helpController) {
        m_helpController->openDocsFolder();
    }
}

void LogicElementsUI::openAboutDialog()
{
    if (m_helpController) {
        m_helpController->showAboutDialog();
    }
}
