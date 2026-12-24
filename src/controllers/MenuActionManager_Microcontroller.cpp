#include "stdafx.h"
#include "MenuActionManager.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMenu>
#include <QtGui/QAction>

void MenuActionManager::setupMicrocontrollerMenu()
{
    IdeActions& a = m_actions;
    a.connectAndUpload = add("Connect && Upload...", QString(), QKeySequence("Ctrl+B"));
    a.compile = add("Compile Circuit", QString(), QKeySequence(Qt::Key_F7));
    a.upload = add("Upload to Flash", QString(), QKeySequence(Qt::Key_F5));
    a.simulate = add("Run SIL Simulation (Desktop)", QString(), QKeySequence(Qt::Key_F6));
    a.startPlc = add("Start PLC");
    a.stopPlc = add("Stop PLC");
    a.resetPlc = add("Reset PLC");

    QMenu* menu = m_window->menuBar()->addMenu("&Microcontroller");
    menu->addAction(a.connectAndUpload);
    menu->addSeparator();
    menu->addActions({a.compile, a.upload, a.simulate, a.changeBoard, a.importBinary});
    menu->addSeparator();
    menu->addActions({a.startPlc, a.stopPlc, a.resetPlc});
    menu->addSeparator();
    menu->addActions({a.openSer, a.openEvents});
}
