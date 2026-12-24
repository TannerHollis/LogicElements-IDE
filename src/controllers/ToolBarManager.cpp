#include "stdafx.h"
#include "ToolBarManager.h"
#include "IdeActions.h"
#include "../canvas/OverlayMode.h"
#include "../styles/ThemeManager.h"
#include "../widgets/TitleBar.h"
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtGui/QAction>

ToolBarManager::ToolBarManager(IdeWindow* window, const IdeActions& actions, QObject* parent)
    : QObject(parent)
    , m_window(window)
{
    setupMainToolBar(actions);
    setupAlignToolBar(actions);
    setupHardwareToolBar();
    setupStatusBar();
}

void ToolBarManager::setupMainToolBar(const IdeActions& actions)
{
    QToolBar* toolBar = m_window->addToolBar("Main");
    toolBar->setObjectName("MainToolBar");
    toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolBar->setIconSize(QSize(18, 18));
    toolBar->addActions({actions.newProject, actions.openProject, actions.save, actions.projectSettings});
    toolBar->addSeparator();
    toolBar->addActions({actions.undo, actions.redo});
    toolBar->addSeparator();
    toolBar->addActions({actions.zoomIn, actions.zoomOut, actions.zoomFit});
    toolBar->addSeparator();
    toolBar->addActions({actions.showGrid, actions.snapToGrid, actions.exitModuleEdit});
    toolBar->addSeparator();
    addLayerCombo(toolBar);
    toolBar->addSeparator();
    m_docsAction = toolBar->addAction(themedIcon("docs"), "Docs (F1)");
    m_docsAction->setToolTip("Open Documentation and Element Reference Guide (F1)");
}

void ToolBarManager::addLayerCombo(QToolBar* toolBar)
{
    auto* label = new QLabel(" Layer: ", m_window);
    label->setProperty("role", "muted");
    toolBar->addWidget(label);

    m_layerCombo = new QComboBox(m_window);
    m_layerCombo->addItem("Normal View", static_cast<int>(OverlayMode::Normal));
    m_layerCombo->addItem("SER Overlay", static_cast<int>(OverlayMode::SER));
    m_layerCombo->addItem("Event Recorder Level 1", static_cast<int>(OverlayMode::EventRecorderLevel1));
    m_layerCombo->addItem("Event Recorder Level 2", static_cast<int>(OverlayMode::EventRecorderLevel2));
    m_layerCombo->addItem("Event Recorder Level 3", static_cast<int>(OverlayMode::EventRecorderLevel3));
    m_layerCombo->setToolTip("Switch active layer overlay mode (Normal, SER, or Event Recorder Levels 1-3)");
    toolBar->addWidget(m_layerCombo);
}

void ToolBarManager::setupAlignToolBar(const IdeActions& actions)
{
    QToolBar* toolBar = m_window->addToolBar("Align & Organize");
    toolBar->setObjectName("AlignToolBar");
    toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolBar->setIconSize(QSize(18, 18));
    toolBar->addActions({actions.alignLeft, actions.alignCenterH, actions.alignRight});
    toolBar->addSeparator();
    toolBar->addActions({actions.alignTop, actions.alignCenterV, actions.alignBottom});
    toolBar->addSeparator();
    toolBar->addActions({actions.distributeH, actions.distributeV});
    toolBar->addSeparator();
    toolBar->addAction(actions.snapSelected);
}

void ToolBarManager::setupHardwareToolBar()
{
    QToolBar* toolBar = m_window->addToolBar("Hardware Control");
    toolBar->setObjectName("HardwareToolBar");
    toolBar->setIconSize(QSize(18, 18));

    m_boardButton = new QPushButton(m_window);
    m_boardButton->setObjectName("boardButton");
    m_boardButton->setIcon(themedIcon("upload"));
    m_boardButton->setToolTip("Connect && Upload (Ctrl+B): connect to the board, check it, and upload");
    toolBar->addWidget(m_boardButton);
    toolBar->addSeparator();

    m_compileButton = new QPushButton("Compile", m_window);
    m_compileButton->setIcon(themedIcon("compile"));
    m_compileButton->setToolTip("Compile Circuit to VM Bytecode (F7)");
    toolBar->addWidget(m_compileButton);
    toolBar->addSeparator();

    m_monitorAction = new QAction("Live Telemetry", m_window);
    m_monitorAction->setCheckable(true);
    m_monitorAction->setToolTip("Toggle real-time live telemetry stream");
    toolBar->addAction(m_monitorAction);
    toolBar->addSeparator();

    m_serButton = new QPushButton("SER", m_window);
    m_serButton->setToolTip("Open Sequence of Events Recorder (Ctrl+Shift+S)");
    toolBar->addWidget(m_serButton);

    m_eventsButton = new QPushButton("Events", m_window);
    m_eventsButton->setToolTip("Open Event Recorder Oscillography (Ctrl+Shift+E)");
    toolBar->addWidget(m_eventsButton);
}

void ToolBarManager::setupStatusBar()
{
    m_statusLabel = new QLabel("Ready");
    m_window->statusBar()->addWidget(m_statusLabel);
    m_boardStatusLabel = new QLabel("Board: STM32F401RE | Disconnected");
    m_window->statusBar()->addPermanentWidget(m_boardStatusLabel);
    m_window->statusBar()->addPermanentWidget(new QLabel("(0, 0)"));
}
