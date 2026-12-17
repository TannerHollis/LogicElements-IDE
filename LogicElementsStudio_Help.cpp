#include "stdafx.h"
#include "LogicElementsStudio.h"
#include "src/controllers/HelpController.h"
#include "src/panels/PropertiesPanel.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/nodes/NodeBase.h"

void LogicElementsStudio::openUserManual()
{
    if (m_helpController) {
        m_helpController->openGuide("USER_MANUAL.md");
    }
}

void LogicElementsStudio::openDocumentation()
{
    if (m_helpController) {
        NodeBase* curr = m_propertiesPanel ? m_propertiesPanel->currentNode() : nullptr;
        QList<QGraphicsItem*> selected = m_currentScene ? m_currentScene->selectedItems() : QList<QGraphicsItem*>();
        m_helpController->openContextualDoc(curr, selected);
    }
}

void LogicElementsStudio::openModulesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("MODULES_AND_VARIABLES_GUIDE.md");
    }
}

void LogicElementsStudio::openDspProtectionGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("DSP_AND_PROTECTION_GUIDE.md");
    }
}

void LogicElementsStudio::openCompilerGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMPILER_GUIDE.md");
    }
}

void LogicElementsStudio::openPlatformGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("PLATFORM_GUIDE.md");
    }
}

void LogicElementsStudio::openCustomNodesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("CUSTOM_NODES_GUIDE.md");
    }
}

void LogicElementsStudio::openBoardProfilesGuide()
{
    if (m_helpController) {
        m_helpController->openGuide("COMMUNICATIONS_BOARD_PROFILES.md");
    }
}

void LogicElementsStudio::openDocsFolder()
{
    if (m_helpController) {
        m_helpController->openDocsFolder();
    }
}

void LogicElementsStudio::openAboutDialog()
{
    if (m_helpController) {
        m_helpController->showAboutDialog();
    }
}
