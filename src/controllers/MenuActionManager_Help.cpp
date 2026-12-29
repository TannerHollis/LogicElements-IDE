#include "stdafx.h"
#include "MenuActionManager.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

void MenuActionManager::setupHelpMenu()
{
    IdeActions& a = m_actions;
    a.userManual = add("User Manual and Getting Started Guide", QString(), QKeySequence(Qt::Key_F1));
    a.elementReference = add("Element Reference Guide");
    a.dspGuide = add("DSP & Electrical Protection Guide");
    a.modulesGuide = add("Hierarchical Modules & Variables Guide");
    a.compilerGuide = add("Compiler & VM Architecture Guide");
    a.platformGuide = add("Target Microcontroller Platforms & Hardware");
    a.customNodesGuide = add("Custom Peripheral Nodes Guide");
    a.boardProfilesGuide = add("Board Profiles & Communications Guide");
    a.webGuide = add("Guide on the Web");
    a.licenses = add("Licenses");
    a.about = add("About LogicElements...");

    QMenu* menu = m_window->menuBar()->addMenu("&Help");
    menu->addActions({a.userManual, a.elementReference});
    menu->addSeparator();
    menu->addActions({a.dspGuide, a.modulesGuide, a.compilerGuide, a.platformGuide, a.customNodesGuide, a.boardProfilesGuide});
    menu->addSeparator();
    menu->addActions({a.webGuide, a.licenses, a.about});
}
