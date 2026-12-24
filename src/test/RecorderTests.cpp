// Event recorder and sequence of events: settings, reading them from a board, and the viewers
#include "stdafx.h"
#include "../controllers/ModuleWorkspaceController.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardProfile.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../boards/settings/EventRecorderPage.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/OverlayMode.h"
#include "../circuit/CanvasCircuit.h"
#include "../comms/BoardComms.h"
#include "../comms/SerReader.h"
#include "../compiler/CircuitCompiler.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../models/RecordingConfig.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/PropertiesPanel.h"
#include "../serialization/JsonSerializer.h"
#include "../viewers/EventViewerDialog.h"
#include "../viewers/SerViewerDialog.h"
#include "../viewers/WaveformCanvas.h"
#include "../viewers/WaveformPlotWidget.h"
#include "SimulatedBoard.h"
#include "TestSupport.h"
#include "../controllers/OverlayModeController.h"
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>
#include <QtGui/QKeyEvent>
#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <memory>

namespace LogicElements {

/** SER and Event Recorder Overlay & Project Settings */
TEST(SerAndEventRecorderOverlayAndSettings)
{
    // 1. OverlayMode enum and NodeGraphicsScene overlay mode switching
    {
        NodeGraphicsScene scene;
        TEST_ASSERT(scene.overlayMode() == OverlayMode::Normal, "Default scene overlay mode is Normal");

        bool signalFired = false;
        OverlayMode changedTo = OverlayMode::Normal;
        QObject::connect(&scene, &NodeGraphicsScene::overlayModeChanged, [&signalFired, &changedTo](OverlayMode m) {
            signalFired = true;
            changedTo = m;
        });

        scene.setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::SER, "Scene overlay mode switches to SER");
        TEST_ASSERT(signalFired && changedTo == OverlayMode::SER, "overlayModeChanged signal emitted on SER switch");

        signalFired = false;
        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel1, "Scene overlay mode switches to EventRecorderLevel1");
        TEST_ASSERT(signalFired && changedTo == OverlayMode::EventRecorderLevel1, "overlayModeChanged signal emitted on EventRecorderLevel1 switch");

        signalFired = false;
        scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel2, "Scene overlay mode switches to EventRecorderLevel2");

        signalFired = false;
        scene.setOverlayMode(OverlayMode::EventRecorderLevel3);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::EventRecorderLevel3, "Scene overlay mode switches to EventRecorderLevel3");

        scene.setOverlayMode(OverlayMode::Normal);
        TEST_ASSERT(scene.overlayMode() == OverlayMode::Normal, "Scene overlay mode switches back to Normal");
    }

    // 2. NodeBase SER and Event Recorder attributes and badge/highlighting properties
    {
        BoolRegisterNode* node = new BoolRegisterNode();
        node->setAlias("B0");
        TEST_ASSERT(!node->isSerEnabled(), "Node SER is disabled by default");
        TEST_ASSERT(node->serTrigger() == "rising", "Default SER trigger is rising");
        TEST_ASSERT(!node->isEventRecEnabled(), "Node Event Recorder is disabled by default");
        TEST_ASSERT(node->eventRecLevel() == 1, "Default Event Recorder level is 1");
        TEST_ASSERT(!node->isEventRecTrigger(), "Node is not an Event Recorder trigger by default");

        node->setSerEnabled(true);
        node->setSerTrigger("both");
        TEST_ASSERT(node->isSerEnabled(), "Node SER enabled state set to true");
        TEST_ASSERT(node->serTrigger() == "both", "Node SER trigger set to both");

        // Multi-level test: register in both Level 1 and Level 2
        node->setEventRecLevelEnabled(1, true);
        node->setEventRecLevelEnabled(2, true);
        node->setEventRecTrigger(true);
        TEST_ASSERT(node->isEventRecEnabled(), "Node Event Recorder enabled state is true when any level is set");
        TEST_ASSERT(node->isEventRecEnabledForLevel(1), "Node Event Recorder enabled for Level 1");
        TEST_ASSERT(node->isEventRecEnabledForLevel(2), "Node Event Recorder enabled for Level 2");
        TEST_ASSERT(!node->isEventRecEnabledForLevel(3), "Node Event Recorder disabled for Level 3");
        TEST_ASSERT(node->eventRecLevels().contains(1) && node->eventRecLevels().contains(2), "Node reports both active levels");
        TEST_ASSERT(node->isEventRecTrigger(), "Node Event Recorder trigger set to true");

        // Verify paint() execution in all overlay modes does not crash
        QImage img(200, 200, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        QStyleOptionGraphicsItem opt;

        NodeGraphicsScene scene;
        scene.addItem(node);

        scene.setOverlayMode(OverlayMode::Normal);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::SER);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
        node->paint(&p, &opt, nullptr);

        scene.setOverlayMode(OverlayMode::EventRecorderLevel3);
        node->paint(&p, &opt, nullptr);

        p.end();
        TEST_ASSERT(true, "NodeBase paint() executes without crash across Normal, SER, and EventRecorderLevel1..3 modes");
    }

    // 3. ProjectModel SER and Event Recorder configuration & NVRAM budget calculation
    {
        ProjectModel model;
        SerConfig serCfg = model.serConfig();
        TEST_ASSERT(!serCfg.off, "Marked signals are listed unless the project switches that off");
        TEST_ASSERT(serCfg.capacity == 64, "Default ProjectModel SER capacity is 64 events");

        EventRecorderConfig recCfg = model.eventRecorderConfig();
        TEST_ASSERT(recCfg.enabled == false, "Default ProjectModel Event Recorder config is disabled");
        TEST_ASSERT(recCfg.trigger.isEmpty() || recCfg.trigger == "%DIN0", "Default Event Recorder trigger initialized");
        TEST_ASSERT(recCfg.levels.size() == 3, "Event Recorder provides exactly 3 multi-rate recording levels");

        serCfg.capacity = 128;
        model.setSerConfig(serCfg);
        // Records are kept in RAM, so they don't count as NVRAM
        recCfg.enabled = true;
        recCfg.levels[0].length = 100;
        model.setEventRecorderConfig(recCfg);

        BoolRegisterNode flag;
        FloatRegisterNode volts;
        flag.setEventRecLevelEnabled(1, true);
        volts.setEventRecLevelEnabled(1, true);
        volts.setEventRecTrigger(true);
        QList<RecordedLevel> levels = recordedLevels(circuitOf({&flag, &volts}, {}), recCfg);
        // B=1 byte, F=4 bytes -> row = 8 (time) + 1 + 4 = 13 bytes
        TEST_ASSERT(levels.size() == 1 && levels[0].sampleBytes() == 100 * 13, "Memory of a level is length times row size");
        recCfg.off = true;
        TEST_ASSERT(recordedLevels(circuitOf({&flag, &volts}, {}), recCfg).isEmpty(), "Marks don't count while the recorder is switched off");
    }

    // 4. Project Serialization to/from JSON preserving SER and Event Recorder
    {
        ProjectModel sourceModel;
        SerConfig serCfg;
        serCfg.off = true;
        serCfg.capacity = 96;
        sourceModel.setSerConfig(serCfg);

        EventRecorderConfig recCfg;
        recCfg.enabled = true;
        recCfg.trigger = "IN0";
        recCfg.triggerEdge = "falling";
        recCfg.levels[0].enabled = true;
        recCfg.levels[0].length = 50;
        sourceModel.setEventRecorderConfig(recCfg);

        QVariantMap map = sourceModel.toVariantMap();
        TEST_ASSERT(map.contains("ser"), "Variant map contains ser section");
        TEST_ASSERT(map.contains("event_recorder"), "Variant map contains event_recorder section");

        ProjectModel destModel;
        destModel.fromVariantMap(map);
        TEST_ASSERT(destModel.serConfig().off, "Deserialized serConfig switch matches");
        TEST_ASSERT(destModel.serConfig().capacity == 96, "Deserialized serConfig capacity matches 96");
        TEST_ASSERT(destModel.eventRecorderConfig().enabled == true, "Deserialized eventRecorderConfig enabled matches");
        TEST_ASSERT(destModel.eventRecorderConfig().trigger == "IN0", "Deserialized trigger matches IN0");
        TEST_ASSERT(destModel.eventRecorderConfig().triggerEdge == "falling", "Deserialized triggerEdge matches falling");
        TEST_ASSERT(destModel.eventRecorderConfig().levels[0].length == 50, "Deserialized level 1 length matches 50");
    }

    // 5. Circuit Compiler emits top-level ser and event_recorder blocks
    {
        BoolRegisterNode* bNode = new BoolRegisterNode();
        bNode->setAddress("%B0");
        bNode->setAlias("B0");
        bNode->setSerEnabled(true);
        bNode->setSerTrigger("rising");
        bNode->setEventRecEnabled(true);
        bNode->setEventRecLevel(1);

        QList<NodeBase*> nodes;
        nodes.append(bNode);
        QList<NodeConnection*> connections;

        SerConfig sCfg;
        sCfg.capacity = 64;

        EventRecorderConfig rCfg;
        rCfg.enabled = true;
        rCfg.trigger = "B0";
        rCfg.triggerEdge = "rising";
        EventRecLevelConfig l1;
        l1.levelId = 1;
        l1.enabled = true;
        l1.rateDiv = 1;
        l1.length = 100;
        l1.preTrigger = 25;
        rCfg.levels = {l1};

        BoardProfile testBoard("TestBoard");
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(nodes, connections), testBoard, "SER_REC_Test", {}, {}, 0, 150, rCfg, sCfg);
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        QJsonObject json = doc.object();

        TEST_ASSERT(json.contains("ser"), "Compiled JSON output contains top-level 'ser' object");
        TEST_ASSERT(json["ser"].toObject()["enabled"].toBool() == true, "Compiled JSON ser enabled is true");
        TEST_ASSERT(json["ser"].toObject()["capacity"].toInt() == 64, "Compiled JSON ser capacity is 64");
        QJsonArray serChans = json["ser"].toObject()["channels"].toArray();
        TEST_ASSERT(serChans == QJsonArray({QJsonObject{{"address", bNode->nodeId()}, {"trigger", "rising"}}}), "Marked signals go by element name, with their edge");

        TEST_ASSERT(json.contains("event_recorder"), "Compiled JSON output contains top-level 'event_recorder' object");
        QJsonObject recJson = json["event_recorder"].toObject();
        TEST_ASSERT(recJson["enabled"].toBool() == true, "Compiled JSON event_recorder enabled is true");
        TEST_ASSERT(recJson["levels"].toArray().size() == 1, "Compiled JSON event_recorder contains the level");
        QJsonObject level = recJson["levels"].toArray().first().toObject();
        TEST_ASSERT(level["level"].toInt() == 1 && level["length"].toInt() == 100, "Level has its number and length");
        TEST_ASSERT(level["trigger"].toString() == bNode->nodeId(), "Trigger goes by element name, not by alias or register");
        TEST_ASSERT(level["registers"].toArray() == QJsonArray({bNode->nodeId()}), "Signals go by element name");

        delete bNode;
    }

    // 6. PropertiesPanel SER & Event Recorder Controls
    {
        PropertiesPanel panel;
        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setAlias("B1");
        panel.setNode(breg);
        TEST_ASSERT(panel.currentNode() == breg, "PropertiesPanel accepted node");

        // Simulate toggling SER
        breg->setSerEnabled(true);
        breg->setSerTrigger("both");
        breg->setEventRecEnabled(true);
        breg->setEventRecLevel(3);
        breg->setEventRecTrigger(true);

        panel.updateProperties();
        TEST_ASSERT(breg->isSerEnabled(), "Node SER state remains enabled after properties panel update");
        TEST_ASSERT(breg->isEventRecEnabled(), "Node Event Recorder state remains enabled");
        TEST_ASSERT(breg->eventRecLevel() == 3, "Node Event Recorder level remains 3");
        TEST_ASSERT(breg->isEventRecTrigger(), "Node Event Recorder trigger remains true");

        panel.clearNode();
        delete breg;
    }

    // 7. LogicElementsIDE Layer Mode and Overlay Controls
    {
        LogicElementsIDE mainWindow;
        TEST_ASSERT(mainWindow.overlayModeController()->currentOverlayMode() == OverlayMode::Normal, "Default mainWindow overlay mode is Normal");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(mainWindow.overlayModeController()->currentOverlayMode() == OverlayMode::SER, "mainWindow switches to SER overlay mode");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(mainWindow.overlayModeController()->currentOverlayMode() == OverlayMode::EventRecorderLevel1, "mainWindow switches to Event Recorder Level 1 overlay mode");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(mainWindow.overlayModeController()->currentOverlayMode() == OverlayMode::EventRecorderLevel2, "mainWindow switches to Event Recorder Level 2 overlay mode");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::EventRecorderLevel3);
        TEST_ASSERT(mainWindow.overlayModeController()->currentOverlayMode() == OverlayMode::EventRecorderLevel3, "mainWindow switches to Event Recorder Level 3 overlay mode");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::Normal);
        TEST_ASSERT(mainWindow.overlayModeController()->currentOverlayMode() == OverlayMode::Normal, "mainWindow returns to Normal overlay mode");
    }

    // 7b. Overlay Mode Propagation to Module Editor Tabs & Node Interaction
    {
        LogicElementsIDE mainWindow;
        ProjectModel* pm = mainWindow.projectModel();
        ModuleDefinition* modDef = new ModuleDefinition("mod-overlay-tab-test", "ModOverlayTest", pm);
        pm->addModule(modDef);

        // Add a BoolRegister and a Boolean PortInput inside the module
        NodeGraph* mg = modDef->graph();
        if (!mg) {
            mg = new NodeGraph("ModOverlayTest", modDef);
            modDef->setGraph(mg);
        }
        BoolRegisterNode* modBoolReg = new BoolRegisterNode();
        mg->addNode(modBoolReg);
        PortInputNode* modPortIn = new PortInputNode();
        modPortIn->setPortDataType(DataType::Boolean);
        mg->addNode(modPortIn);

        // Open module editor tab
        mainWindow.moduleWorkspaceController()->openModuleEditor(modDef);
        TEST_ASSERT(mainWindow.tabWidget()->count() > 1, "Module editor tab opened");

        // Verify module tab view and scene exist
        QWidget* modTab = mainWindow.tabWidget()->currentWidget();
        TEST_ASSERT(modTab && modTab->property("isModuleTab").toBool(), "Current tab is module tab");
        NodeGraphicsView* modView = modTab->findChild<NodeGraphicsView*>();
        TEST_ASSERT(modView != nullptr, "Module editor contains NodeGraphicsView");
        NodeGraphicsScene* modScene = qobject_cast<NodeGraphicsScene*>(modView->scene());
        TEST_ASSERT(modScene != nullptr, "Module editor view has NodeGraphicsScene");

        // Verify switching overlay modes applies to module editor scene
        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::SER, "Module scene switches to SER overlay mode via mainWindow.setOverlayMode");

        // Test clicking nodes in module scene in SER mode
        TEST_ASSERT(!modBoolReg->isSerEnabled(), "modBoolReg SER initially disabled");
        modScene->onNodeClicked(modBoolReg);
        TEST_ASSERT(modBoolReg->isSerEnabled() && modBoolReg->serTrigger() == "rising", "Click 1 cycles modBoolReg SER to rising in module editor");

        TEST_ASSERT(!modPortIn->isSerEnabled(), "modPortIn SER initially disabled");
        modScene->onNodeClicked(modPortIn);
        TEST_ASSERT(modPortIn->isSerEnabled(), "Click enables boolean PortInput for SER in module editor");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::EventRecorderLevel1, "Module scene switches to EventRecorderLevel1 via mainWindow.setOverlayMode");
        TEST_ASSERT(!modBoolReg->isEventRecEnabledForLevel(1), "modBoolReg EventRec L1 initially disabled");
        modScene->onNodeClicked(modBoolReg);
        TEST_ASSERT(modBoolReg->isEventRecEnabledForLevel(1), "Click enables modBoolReg for Level 1 EventRec in module editor");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::EventRecorderLevel2, "Module scene switches to EventRecorderLevel2 via mainWindow.setOverlayMode");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::EventRecorderLevel3);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::EventRecorderLevel3, "Module scene switches to EventRecorderLevel3 via mainWindow.setOverlayMode");

        mainWindow.overlayModeController()->setOverlayMode(OverlayMode::Normal);
        TEST_ASSERT(modScene->overlayMode() == OverlayMode::Normal, "Module scene returns to Normal overlay mode");
    }

    // 8. EventRecTriggerNode block creation, properties, and NodeFactory registration
    {
        std::unique_ptr<NodeBase> trigNode(NodeFactory::instance()->createNode("EVENT_REC_TRIG"));
        TEST_ASSERT(trigNode != nullptr, "NodeFactory creates EVENT_REC_TRIG node");
        TEST_ASSERT(trigNode->nodeType() == "EVENT_REC_TRIG", "EVENT_REC_TRIG nodeType matches");
        TEST_ASSERT(trigNode->inputPins().size() == 1, "EVENT_REC_TRIG has 1 input pin (TRIG)");
        TEST_ASSERT(trigNode->outputPins().size() == 1, "EVENT_REC_TRIG has 1 output pin (ACTIVE)");
        TEST_ASSERT(trigNode->getProperty("target_level").toInt() == 0, "Default target_level is 0 (all levels)");
        TEST_ASSERT(trigNode->getProperty("trigger_edge").toString() == "rising", "Default trigger_edge is rising");
    }

    // 9. Interactive Scene Overlay Click Cycling & Multi-Level Register Restrictions
    {
        NodeGraphicsScene scene;
        BoolRegisterNode* boolReg = new BoolRegisterNode();
        IntRegisterNode* intReg = new IntRegisterNode();
        NodeBase* andNode = NodeFactory::instance()->createNode("AND");

        scene.addItem(boolReg);
        scene.addItem(intReg);
        scene.addItem(andNode);

        // SER Mode: Only BoolRegisterNode cycles
        scene.setOverlayMode(OverlayMode::SER);
        TEST_ASSERT(!boolReg->isSerEnabled(), "boolReg SER initially disabled");
        scene.onNodeClicked(boolReg); // Off -> Rising
        TEST_ASSERT(boolReg->isSerEnabled() && boolReg->serTrigger() == "rising", "Click 1 cycles SER to rising");
        scene.onNodeClicked(boolReg); // Rising -> Falling
        TEST_ASSERT(boolReg->isSerEnabled() && boolReg->serTrigger() == "falling", "Click 2 cycles SER to falling");
        scene.onNodeClicked(boolReg); // Falling -> Both
        TEST_ASSERT(boolReg->isSerEnabled() && boolReg->serTrigger() == "both", "Click 3 cycles SER to both");
        scene.onNodeClicked(boolReg); // Both -> Off
        TEST_ASSERT(!boolReg->isSerEnabled(), "Click 4 cycles SER to off");

        // Non-boolean registers or logic gates cannot be enabled for SER via click
        scene.onNodeClicked(intReg);
        TEST_ASSERT(!intReg->isSerEnabled(), "intReg SER remains disabled on click");
        scene.onNodeClicked(andNode);
        TEST_ASSERT(!andNode->isSerEnabled(), "andNode SER remains disabled on click");

        // Event Recorder Mode: Multi-level support (Level 1, Level 2, Level 3)
        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        TEST_ASSERT(!intReg->isEventRecEnabledForLevel(1), "intReg EventRec L1 initially disabled");
        scene.onNodeClicked(intReg); // Off -> On at Level 1
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(1), "Click enables intReg for Level 1 EventRec");

        scene.setOverlayMode(OverlayMode::EventRecorderLevel2);
        TEST_ASSERT(!intReg->isEventRecEnabledForLevel(2), "intReg EventRec L2 initially disabled");
        scene.onNodeClicked(intReg); // Off -> On at Level 2
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(2), "Click enables intReg for Level 2 EventRec");
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(1), "intReg remains enabled in Level 1 simultaneously");

        // Toggle off in Level 1 while remaining in Level 2
        scene.setOverlayMode(OverlayMode::EventRecorderLevel1);
        scene.onNodeClicked(intReg); // On at Level 1 -> Off
        TEST_ASSERT(!intReg->isEventRecEnabledForLevel(1), "Click disables intReg from Level 1 EventRec");
        TEST_ASSERT(intReg->isEventRecEnabledForLevel(2), "intReg remains enabled in Level 2 EventRec");

        // Non-register logic gate cannot be enabled for Event Recorder
        scene.onNodeClicked(andNode);
        TEST_ASSERT(!andNode->isEventRecEnabled(), "andNode EventRec remains disabled on click (registers only)");
    }

    // 10. ProjectSettingsDialog Event Recorder & SER Overview Tables
    {
        ProjectModel projModel;
        NodeGraph* graph = new NodeGraph("Main");
        projModel.addGraph(graph);
        TEST_ASSERT(graph != nullptr, "Current graph exists");

        BoolRegisterNode* breg = new BoolRegisterNode();
        breg->setAddress("%B0");
        breg->setAlias("FAULT_A");
        breg->setSerEnabled(true);
        breg->setSerTrigger("both");
        graph->addNode(breg);

        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%F0");
        freg->setAlias("BUS_VOLTS");
        freg->setEventRecEnabled(true);
        freg->setEventRecLevel(1);
        graph->addNode(freg);

        NodeBase* trig = (NodeFactory::instance()->createNode("EVENT_REC_TRIG"));
        TEST_ASSERT(trig != nullptr, "Created EventRecTriggerNode");
        trig->setProperty("target_level", "1");
        trig->setProperty("trigger_edge", "falling");
        graph->addNode(trig);

        BoardProfile profile("TestBoard");
        ProjectSettingsDialog dlg(&projModel, profile);

        TEST_ASSERT(dlg.eventRecorderTriggerTable() != nullptr, "eventRecorderTriggerTable is valid");
        TEST_ASSERT(dlg.eventRecorderTriggerTable()->rowCount() == 1, "Trigger table contains 1 circuit trigger block");
        TEST_ASSERT(dlg.eventRecorderRegistersTable(0) != nullptr, "eventRecorderRegistersTable(0) is valid");
        TEST_ASSERT(dlg.eventRecorderRegistersTable(0)->rowCount() == 1, "Level 1 registers table contains BUS_VOLTS");
        TEST_ASSERT(dlg.serRegistersTable() != nullptr, "serRegistersTable is valid");
        TEST_ASSERT(dlg.serRegistersTable()->rowCount() == 1, "SER registers table contains FAULT_A");

        dlg.accept();
        TEST_ASSERT(projModel.eventRecorderConfig().levels.size() == 3, "Settings saved successfully");
    }

    // 11. Circuit edit prevention in overlay modes
    {
        NodeGraphicsScene scene;
        BoolRegisterNode* boolReg = new BoolRegisterNode();
        scene.addItem(boolReg);
        boolReg->setSelected(true);

        scene.setOverlayMode(OverlayMode::SER);

        // Node deletion via Delete key is blocked
        QKeyEvent delEvent(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QApplication::sendEvent(&scene, &delEvent);
        TEST_ASSERT(boolReg->scene() == &scene, "Node deletion via Delete key blocked in overlay mode");

        // Cut operation is blocked
        scene.cutSelection();
        TEST_ASSERT(boolReg->scene() == &scene, "Cut operation blocked in overlay mode");

        // Module creation is blocked
        scene.createModuleFromSelection();
        TEST_ASSERT(!scene.isInModuleEditMode(), "Module creation blocked in overlay mode");

        // Drag-drop creation is ignored in overlay mode
        QMimeData mimeData;
        mimeData.setData("application/x-nodetype", "AND");
        QGraphicsSceneDragDropEvent dragDropEvent(QEvent::GraphicsSceneDrop);
        dragDropEvent.setMimeData(&mimeData);
        QApplication::sendEvent(&scene, &dragDropEvent);
        TEST_ASSERT(boolReg->scene() == &scene, "Scene items preserved during overlay mode drop attempts");
    }
}

/** Sequence of Events Recorder (SER) Viewer */
TEST(SerViewerAndSessionPersistence)
{
    ProjectModel model;
    model.setPinAlias("%DIN0", "ESTOP");
    model.setPinAlias("%DOUT0", "MOTOR_RUN");
    model.setPinAlias("%B0", "FAULT_FLAG");

    SerViewerDialog dlg(nullptr, nullptr, &model);

    // 1. Check initial dialog configuration
    TEST_ASSERT(dlg.windowTitle().contains("SER"), "SER dialog title contains SER");
    TEST_ASSERT(dlg.tableWidget() != nullptr, "SER table widget exists");
    TEST_ASSERT(dlg.tableWidget()->columnCount() == 7, "SER table has 7 columns");
    TEST_ASSERT(dlg.eventCount() == 0, "Initial event count is 0");
    TEST_ASSERT(dlg.pollingIntervalMs() == 500, "Default polling rate is 500 ms");
    TEST_ASSERT(dlg.isPaused() == false, "Default polling state is active (not paused)");
    TEST_ASSERT(dlg.isOffline() == false, "Default session state is Live (not offline)");

    // 2. Test polling rate selection and pause controls
    dlg.setPollingIntervalMs(1000);
    TEST_ASSERT(dlg.pollingIntervalMs() == 1000, "Polling rate set to 1000 ms");
    dlg.setPaused(true);
    TEST_ASSERT(dlg.isPaused() == true, "SER polling is paused");
    TEST_ASSERT(dlg.pauseButton()->text() == "Resume", "Pause button reflects Resume state");
    dlg.setPaused(false);
    TEST_ASSERT(dlg.isPaused() == false, "SER polling resumed");
    TEST_ASSERT(dlg.pauseButton()->text() == "Pause", "Pause button reflects Pause state");

    // 3. Add SER events
    SerEventItem e1;
    e1.sequenceId = 1;
    e1.timestampUs = 1000000;
    e1.dateTime = QDateTime::currentDateTime();
    e1.address = "%DIN0";
    e1.alias = "ESTOP";
    e1.direction = "Falling";
    e1.value = 0;
    e1.deltaMs = 0.0;

    SerEventItem e2;
    e2.sequenceId = 2;
    e2.timestampUs = 1005000;
    e2.dateTime = QDateTime::currentDateTime().addMSecs(5);
    e2.address = "%DOUT0";
    e2.alias = "MOTOR_RUN";
    e2.direction = "Falling";
    e2.value = 0;
    e2.deltaMs = 5.0;

    SerEventItem e3;
    e3.sequenceId = 3;
    e3.timestampUs = 1012000;
    e3.dateTime = QDateTime::currentDateTime().addMSecs(12);
    e3.address = "%B0";
    e3.alias = "FAULT_FLAG";
    e3.direction = "Rising";
    e3.value = 1;
    e3.deltaMs = 7.0;

    dlg.addEvent(e1);
    dlg.addEvent(e2);
    dlg.addEvent(e3);

    TEST_ASSERT(dlg.eventCount() == 3, "SER dialog has 3 events");
    TEST_ASSERT(dlg.tableWidget()->rowCount() == 3, "SER table widget has 3 rows");

    // Check row contents
    TEST_ASSERT(dlg.tableWidget()->item(0, 0)->text() == "1", "Row 0 sequence is 1");
    TEST_ASSERT(dlg.tableWidget()->item(0, 2)->text() == "ESTOP", "Row 0 alias is ESTOP");
    TEST_ASSERT(dlg.tableWidget()->item(0, 3)->text() == "%DIN0", "Row 0 address is %DIN0");
    TEST_ASSERT(dlg.tableWidget()->item(0, 4)->text().contains("Falling"), "Row 0 direction is Falling");

    TEST_ASSERT(dlg.tableWidget()->item(2, 2)->text() == "FAULT_FLAG", "Row 2 alias is FAULT_FLAG");
    TEST_ASSERT(dlg.tableWidget()->item(2, 4)->text().contains("Rising"), "Row 2 direction is Rising");

    // 4. Test text search filtering
    dlg.searchFilterEdit()->setText("FAULT");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == true, "ESTOP row is hidden when filtering FAULT");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(1) == true, "MOTOR_RUN row is hidden when filtering FAULT");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(2) == false, "FAULT_FLAG row is visible when filtering FAULT");

    dlg.searchFilterEdit()->clear();
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == false, "Row 0 visible after search filter cleared");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(1) == false, "Row 1 visible after search filter cleared");

    // 5. Test direction filtering
    dlg.directionFilterCombo()->setCurrentIndex(1); // Rising Only
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == true, "Falling event row 0 is hidden under Rising filter");
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(2) == false, "Rising event row 2 is visible under Rising filter");

    dlg.directionFilterCombo()->setCurrentIndex(0); // All directions
    TEST_ASSERT(dlg.tableWidget()->isRowHidden(0) == false, "Row 0 visible under All directions");

    // 6. Test session export and import (offline decoupling)
    QString tempExport = QDir::temp().filePath("test_ser_session.leser");
    QFile::remove(tempExport);

    bool exportOk = dlg.exportSession(tempExport);
    TEST_ASSERT(exportOk, "SER session exported successfully");
    TEST_ASSERT(QFile::exists(tempExport), "Exported SER session file exists on disk");

    // Clear dialog
    dlg.clearEvents();
    TEST_ASSERT(dlg.eventCount() == 0, "SER events cleared");
    TEST_ASSERT(dlg.tableWidget()->rowCount() == 0, "Table rows cleared");

    // Import session
    bool importOk = dlg.importSession(tempExport);
    TEST_ASSERT(importOk, "SER session imported successfully");
    TEST_ASSERT(dlg.isOffline() == true, "Imported session enters offline mode (decoupled from device)");
    TEST_ASSERT(dlg.eventCount() == 3, "Imported session restored all 3 events");
    TEST_ASSERT(dlg.tableWidget()->rowCount() == 3, "Imported session restored all 3 table rows");
    TEST_ASSERT(dlg.tableWidget()->item(0, 2)->text() == "ESTOP", "Restored event 0 alias is ESTOP");
    TEST_ASSERT(dlg.tableWidget()->item(2, 2)->text() == "FAULT_FLAG", "Restored event 2 alias is FAULT_FLAG");

    // 7. Test live process image edge detection for digital outputs (%Q)
    dlg.setOffline(false);
    dlg.clearEvents();
    QByteArray din1(2, 0);
    QByteArray dout1(2, 0);
    QByteArray bool1(16, 0);
    dlg.onLiveProcessImageReceived(din1, dout1, bool1); // baseline

    // Toggle DOUT bit 1 (%DOUT1) high
    QByteArray dout2(2, 0);
    dout2[0] = 0x02; // bit 1 = %DOUT1
    dlg.onLiveProcessImageReceived(din1, dout2, bool1);

    TEST_ASSERT(dlg.eventCount() == 1, "Live process image generated 1 event on %DOUT1 rising edge");
    TEST_ASSERT(dlg.tableWidget()->item(0, 3)->text() == "%DOUT1", "Generated event address is %DOUT1");
    TEST_ASSERT(dlg.tableWidget()->item(0, 4)->text().contains("Rising"), "Generated event direction is Rising");

    QFile::remove(tempExport);
}

/** Event Recorder (Oscillography) Viewer & Modular Graphs */
TEST(EventViewerAndModularGraphs)
{
    ProjectModel model;
    model.setPinAlias("%DIN0", "ESTOP");
    model.setPinAlias("%AIN0", "BUS_VOLTS");
    model.setPinAlias("%DOUT0", "TRIP_RELAY");

    EventViewerDialog dlg(nullptr, nullptr, &model);

    // 1. Check initial dialog configuration
    TEST_ASSERT(dlg.windowTitle().contains("Event Recorder"), "Event viewer title contains Event Recorder");
    TEST_ASSERT(dlg.eventsListWidget() != nullptr, "Events list widget exists");
    TEST_ASSERT(dlg.signalsListWidget() != nullptr, "Signals list widget exists");
    TEST_ASSERT(dlg.eventTabWidget() != nullptr, "Event tab widget exists");
    TEST_ASSERT(dlg.eventCount() == 0, "Initial event count is 0");
    TEST_ASSERT(dlg.pollingIntervalMs() == 500, "Default polling interval is 500 ms");
    TEST_ASSERT(dlg.isPaused() == false, "Initial polling state is not paused");

    // 2. Trigger a simulated event
    dlg.triggerSimulatedEvent();
    TEST_ASSERT(dlg.eventCount() == 1, "Simulated event captured and added");
    TEST_ASSERT(dlg.eventsListWidget()->count() == 1, "Events list contains 1 item");
    TEST_ASSERT(dlg.signalsListWidget()->count() >= 3, "Signals list contains captured channels");

    // 3. Verify event opens as a Tab
    TEST_ASSERT(dlg.eventTabWidget()->count() == 1, "Event opened in tab widget");
    auto* tab = qobject_cast<EventTabWidget*>(dlg.eventTabWidget()->widget(0));
    TEST_ASSERT(tab != nullptr, "Event tab widget is valid");
    TEST_ASSERT(tab->graphPlots().size() == 1, "Tab starts with 1 modular graph plot");

    // 4. By default nothing is displayed on the waveform plot until dragged!
    auto* plot1 = tab->graphPlots().first();
    TEST_ASSERT(plot1 != nullptr, "Graph plot 1 is valid");
    TEST_ASSERT(plot1->activeSignalAddresses().isEmpty(), "Graph plot starts empty (nothing displayed by default)");

    // 5. Add/drag signals to plot 1
    plot1->addSignal("%DIN0");
    TEST_ASSERT(plot1->activeSignalAddresses().size() == 1, "Signal %DIN0 added to graph plot 1");
    TEST_ASSERT(plot1->hasSignal("%DIN0") == true, "Plot 1 has %DIN0 signal");

    // Test color customization in legend
    plot1->setSignalColor("%DIN0", QColor("#00E676"));
    TEST_ASSERT(plot1->signalColor("%DIN0") == QColor("#00E676"), "Signal %DIN0 custom color set to emerald green");

    // Test visibility toggle
    TEST_ASSERT(plot1->isSignalVisible("%DIN0") == true, "Signal is initially visible");
    plot1->setSignalVisible("%DIN0", false);
    TEST_ASSERT(plot1->isSignalVisible("%DIN0") == false, "Signal visibility toggled to false");
    plot1->setSignalVisible("%DIN0", true);

    // 6. Test modular graph display addition
    auto* plot2 = tab->addGraphPlot("Analog Telemetry Plot");
    TEST_ASSERT(tab->graphPlots().size() == 2, "Tab now contains 2 modular graph displays");
    TEST_ASSERT(plot2->plotTitle() == "Analog Telemetry Plot", "Plot 2 title matches");
    TEST_ASSERT(plot2->activeSignalAddresses().isEmpty(), "Plot 2 starts empty");

    // Drag analog signal to plot 2
    plot2->addSignal("%AIN0");
    plot2->setSignalColor("%AIN0", QColor("#FFEA00"));
    TEST_ASSERT(plot2->hasSignal("%AIN0") == true, "Plot 2 has %AIN0");
    TEST_ASSERT(plot1->hasSignal("%AIN0") == false, "Plot 1 does not have %AIN0 (signals modularly separated)");

    // 7. Test multiple open event tabs
    dlg.triggerSimulatedEvent();
    TEST_ASSERT(dlg.eventCount() == 2, "Event 2 captured");
    dlg.openEventInTab(dlg.events().at(1).id);
    TEST_ASSERT(dlg.eventTabWidget()->count() == 2, "Both events open simultaneously as tabs");

    TEST_ASSERT(dlg.events().at(0).simulated && dlg.events().at(1).simulated, "Simulated events are marked as simulated");
    TEST_ASSERT(tab->findChild<QLabel*>("eventNotice") != nullptr, "Tab of a simulated event says so");
    TEST_ASSERT(dlg.events().at(0).title.startsWith("Simulated"), "Title of a simulated event says so");

    // Sessions from older versions: triggers without a waveform, and records without the simulated mark
    {
        RecordedEventData seen;
        TEST_ASSERT(!RecordedEventData::fromJson(seen.toJson()).simulated, "A seen trigger stays one after saving");
        QJsonObject old = seen.toJson();
        old.remove("simulated");
        TEST_ASSERT(RecordedEventData::fromJson(old).simulated, "Sessions from before the mark are taken as simulated");
        EventViewerDialog viewer;
        viewer.addEvent(seen);
        TEST_ASSERT(viewer.eventsListWidget()->item(0)->text().contains("no waveform"), "List says that there is no waveform");
    }

    // 8. Test exact session export & import (on-screen view + all unseen signals)
    QString tempExport = QDir::temp().filePath("test_event_session.leevr");
    QFile::remove(tempExport);

    bool exportOk = dlg.exportSession(tempExport);
    TEST_ASSERT(exportOk, "Event session exported successfully");
    TEST_ASSERT(QFile::exists(tempExport), "Exported event session file exists on disk");

    // Clear dialog
    dlg.clearEvents();
    TEST_ASSERT(dlg.eventCount() == 0, "Event dialog cleared");
    TEST_ASSERT(dlg.eventTabWidget()->count() == 0, "All event tabs cleared");

    // Import session
    bool importOk = dlg.importSession(tempExport);
    TEST_ASSERT(importOk, "Event session imported successfully");
    TEST_ASSERT(dlg.isOffline() == true, "Imported event session enters offline mode (decoupled from device)");
    TEST_ASSERT(dlg.eventCount() == 2, "Imported session restored all 2 recorded events");
    TEST_ASSERT(dlg.events().at(0).simulated, "Imported event is still marked as simulated");
    TEST_ASSERT(dlg.eventTabWidget()->count() == 2, "Imported session restored both open tabs");

    // Verify restored tab 0 has exact modular graph layout:
    auto* restoredTab0 = qobject_cast<EventTabWidget*>(dlg.eventTabWidget()->widget(0));
    TEST_ASSERT(restoredTab0 != nullptr, "Restored tab 0 is valid");
    TEST_ASSERT(restoredTab0->graphPlots().size() == 2, "Restored tab 0 has 2 modular graph displays");
    TEST_ASSERT(restoredTab0->graphPlots().at(0)->hasSignal("%DIN0") == true, "Restored plot 0 has %DIN0");
    TEST_ASSERT(restoredTab0->graphPlots().at(0)->signalColor("%DIN0") == QColor("#00E676"), "Restored plot 0 preserved custom color #00E676");
    TEST_ASSERT(restoredTab0->graphPlots().at(1)->hasSignal("%AIN0") == true, "Restored plot 1 has %AIN0");

    // Verify left signal list contains all signals including unseen ones
    TEST_ASSERT(dlg.signalsListWidget()->count() >= 3, "Left signal list restored with all signals (including unseen) ready to drag");

    QFile::remove(tempExport);
}

// Sheet: START latches RUN, COUNT counts scans, and REC TRIG starts a record when RUN switches on.
static NodeGraph* buildRecordedSheet(ProjectModel& model)
{
    auto* graph = new NodeGraph("Main", &model);
    model.addGraph(graph);
    auto* start = new DigitalInputNode();
    start->setProperty("address", "%DIN0");
    start->setProperty("alias", "START");
    auto* other = new DigitalInputNode();
    other->setProperty("address", "%DIN1");
    auto* run = new BoolRegisterNode();
    run->setAddress("%B9"); // the compiler numbers registers itself, so this isn't where RUN ends up
    run->setAlias("RUN");
    auto* spare = new BoolRegisterNode();
    spare->setAddress("%B3");
    spare->setAlias("SPARE");
    auto* block = specNode("EVENT_REC_TRIG");
    for (NodeBase* node : QList<NodeBase*>{start, other, run, spare, block}) graph->addNode(node);
    graph->addConnection(new NodeConnection(start->outputPins().first(), run->inputPins().first()));
    graph->addConnection(new NodeConnection(other->outputPins().first(), spare->inputPins().first()));
    graph->addConnection(new NodeConnection(run->outputPins().first(), block->inputPins().first()));
    run->setEventRecLevelEnabled(1, true);
    spare->setEventRecLevelEnabled(1, true);
    run->setEventRecLevelEnabled(2, true);

    EventRecorderConfig config;
    config.levels[0].length = 40;
    config.levels[0].preTrigger = 10;
    config.levels[1].enabled = true;
    config.levels[1].rateDiv = 4;
    config.levels[1].length = 8;
    config.levels[1].preTrigger = 2;
    model.setEventRecorderConfig(config);
    return graph;
}

/** Event recorder: from the sheet to the viewer, over the serial protocol */
TEST(RecordsFromBoard)
{
    const BoardProfile profile = BoardProfile::createDefaultRP2040();

    // 1. Compile
    ProjectModel model;
    NodeGraph* graph = buildRecordedSheet(model);
    CircuitCompiler compiler;
    CompileResult result = compiler.compile(&model, profile);
    TEST_ASSERT(result.success, QString("Sheet with a recorder compiles: %1").arg(result.errorMessage));
    if (!result.success) return;
    TEST_ASSERT(result.recordedLevels.size() == 2, "Compile result lists both levels");
    TEST_ASSERT(result.recordedLevels[0].compiled.enabled && result.recordedLevels[1].compiled.enabled, "Both levels have registers");
    TEST_ASSERT(result.recordedLevels[0].triggerLabel == "RUN", "Trigger is called by its alias");
    TEST_ASSERT(result.memory.eventRecorder == 40 * 10 + 8 * 9, QString("Samples need 472 bytes (got %1)").arg(result.memory.eventRecorder));
    TEST_ASSERT(result.memory.eventRecorder == result.recordedLevels[0].sampleBytes() + result.recordedLevels[1].sampleBytes(), "Estimate matches the compiler");

    // 2. Download both records through the viewer
    BoardComms comms;
    SimulatedBoard board(comms);
    EventRecordReader* reader = comms.eventRecords();
    TEST_ASSERT(board.load(result.binaryData), "Simulated board loads the program");
    EventViewerDialog viewer(nullptr, &comms, &model);
    viewer.setPaused(true); // the test polls
    int compiles = 0;
    viewer.setNameSource([&](bool compile) {
        compiles += compile;
        return result.recordedLevels;
    });
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(reader->board() == EventRecordReader::Board::Ready && reader->levels().size() == 2, "Viewer sees both levels");
    TEST_ASSERT(viewer.boardState().contains("Level 1: waiting for the trigger"), "Status line says that the board waits");
    TEST_ASSERT(viewer.eventCount() == 0 && !viewer.armButton()->isEnabled(), "Nothing to read and nothing to arm yet");

    // SPARE changes every other scan, RUN switches on once. Each scan takes 1 ms.
    auto play = [&]() {
        for (int i = 0; i < 80; ++i) {
            board.setInput(0, i >= 30);
            board.setInput(1, (i / 2) % 2);
            board.scan();
        }
    };
    play();
    board.damageReply = 4; // this one has to be asked for again
    viewer.pollDevice();
    board.exchange();
    board.damageReply = 0;
    TEST_ASSERT(viewer.eventCount() == 0 && reader->progress() >= 0, "A damaged reply stops the download");
    for (int i = 0; i < 100 && viewer.eventCount() < 2; ++i) {
        QThread::msleep(10);
        QCoreApplication::processEvents();
        board.exchange();
    }
    TEST_ASSERT(viewer.eventCount() == 2, QString("Both records arrive after asking again (got %1)").arg(viewer.eventCount()));
    if (viewer.eventCount() != 2) return;

    const RecordedEventData first = viewer.events().at(0);
    TEST_ASSERT(!first.simulated && !first.unnamed && first.levelId == 1 && compiles == 0, "Record is real and has names");
    TEST_ASSERT(first.triggerAlias == "RUN" && first.triggerEdge == "rising", "Record names its trigger");
    TEST_ASSERT(first.preTriggerSamples == 10 && first.postTriggerSamples == 30, "Record has 10 samples from before the trigger");
    TEST_ASSERT(first.sampleRateHz == 1000, QString("Sample rate comes from the board's clock (got %1)").arg(first.sampleRateHz));
    TEST_ASSERT(qAbs(first.timestamp.msecsTo(QDateTime::currentDateTime())) < 60000, "Trigger has a time of day");
    auto signal = [](const RecordedEventData& ev, const QString& alias) {
        for (const auto& s : ev.signalList) if (s.alias == alias) return s;
        return EventSignalData();
    };
    const EventSignalData run = signal(first, "RUN"), spare = signal(first, "SPARE");
    bool runOk = run.values.size() == 40, spareOk = spare.values.size() == 40, timeOk = run.timestampsUs.size() == 40;
    for (int i = 0; i < 40 && runOk && spareOk && timeOk; ++i) {
        const int scan = i + 20; // the trigger came in scan 30, after 10 samples
        runOk = run.values[i] == (scan >= 30 ? 1.0 : 0.0);
        spareOk = spare.values[i] == ((scan / 2) % 2 ? 1.0 : 0.0);
        timeOk = run.timestampsUs[i] - first.triggerTimeUs == (scan - 30) * 1000;
    }
    TEST_ASSERT(runOk, "Every sample of RUN is what the circuit did");
    TEST_ASSERT(spareOk, "Every sample of SPARE is what the circuit did");
    TEST_ASSERT(timeOk, "Samples are 1 ms apart, and the trigger is at 0");
    const RecordedEventData second = viewer.events().at(1);
    TEST_ASSERT(second.levelId == 2 && second.sampleRateHz == 250 && second.signalList.size() == 1, "Level 2 is four times slower and has its own signals");

    // 3. The board keeps the record until it is armed
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.eventCount() == 2, "A record is read once");
    TEST_ASSERT(viewer.boardState().contains("stopped, record read") && viewer.armButton()->isEnabled(), "Viewer offers to arm again");
    viewer.armButton()->click();
    board.exchange();
    TEST_ASSERT(viewer.boardState().contains("Level 2: waiting for the trigger") && !viewer.armButton()->isEnabled(), "Both levels wait again");
    viewer.autoArmCheck()->setChecked(true);
    play();
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.eventCount() == 4, QString("The next trigger gives new records (got %1)").arg(viewer.eventCount()));
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(reader->levels().size() == 2 && reader->levels()[0].state == LE_EVENT_REC_ARMED, "Viewer arms by itself if asked to");
    TEST_ASSERT(viewer.boardState().contains("Level 1: waiting"), "Status line follows");
    viewer.autoArmCheck()->setChecked(false);

    // 4. Live monitoring and other commands share the connection
    int images = 0, acks = 0;
    QObject::connect(&comms, &BoardComms::processImageUpdated, &viewer, [&]() { ++images; });
    QObject::connect(&comms, &BoardComms::packetAckReceived, &viewer, [&]() { ++acks; });
    play();
    viewer.pollDevice();
    comms.requestProcessImage();
    comms.startPLC();
    board.exchange();
    TEST_ASSERT(images == 1 && acks == 1 && viewer.eventCount() == 6, "Other replies reach their own handlers");

    // 5. A project that isn't the one on the board
    viewer.setNameSource([&](bool compile) {
        compiles += compile;
        QList<RecordedLevel> other = result.recordedLevels;
        for (auto& level : other) level.compiled.channels[0] ^= 1;
        return other;
    });
    viewer.armButton()->click();
    board.exchange();
    play();
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.eventCount() == 8 && compiles == 2, "Viewer compiles the project to look for names");
    const RecordedEventData unnamed = viewer.events().last();
    TEST_ASSERT(unnamed.unnamed && unnamed.signalList.first().alias.startsWith("%B"), "Signals are called by their registers, not by wrong names");
    TEST_ASSERT(RecordedEventData::fromJson(unnamed.toJson()).unnamed, "That survives saving");
    EventTabWidget tab(unnamed);
    TEST_ASSERT(tab.findChild<QLabel*>("eventNotice") && tab.findChild<QLabel*>("eventNotice")->text().contains("No names"), "Tab says why");

    // 6. A program without a recorder, and firmware without one
    EventRecorderConfig off = model.eventRecorderConfig();
    off.off = true;
    model.setEventRecorderConfig(off);
    CompileResult plain = compiler.compile(&model, profile);
    TEST_ASSERT(plain.success && plain.recordedLevels.isEmpty() && plain.memory.eventRecorder == 0, "Switched off, the recorder isn't compiled");
    TEST_ASSERT(board.load(plain.binaryData), "Simulated board loads the plain program");
    viewer.pollDevice();
    board.exchange();
    TEST_ASSERT(viewer.boardState().contains("doesn't record"), "Viewer says that the program doesn't record");
    QByteArray asked;
    comms.setLoopback([&](const QByteArray& packet) { asked = packet; });
    reader->reset();
    viewer.pollDevice();
    TEST_ASSERT(asked.size() > 2, "Viewer asks again after a reset");
    comms.processIncomingBytes(BoardComms::buildPacket(LE_CMD_NACK, static_cast<quint8>(asked.at(2)), QByteArray(1, '\xFF')));
    TEST_ASSERT(viewer.boardState().contains("no event recorder"), "Viewer says that the firmware can't record");
    asked.clear();
    viewer.pollDevice();
    TEST_ASSERT(asked.isEmpty(), "Firmware that can't record isn't asked again");

    // 7. Trigger blocks and levels
    off.off = false;
    model.setEventRecorderConfig(off);
    auto* onlySecond = specNode("EVENT_REC_TRIG");
    onlySecond->setProperty("target_level", 2);
    onlySecond->setProperty("trigger_edge", "falling");
    graph->addNode(onlySecond);
    graph->addConnection(new NodeConnection(graph->nodes().at(1)->outputPins().first(), onlySecond->inputPins().first()));
    CompileResult split = compiler.compile(&model, profile);
    TEST_ASSERT(split.success, QString("Two trigger blocks compile: %1").arg(split.errorMessage));
    TEST_ASSERT(split.recordedLevels[0].triggerLabel == "RUN" && split.recordedLevels[0].compiled.trigger_edge == LE_SER_EDGE_RISING, "Level 1 keeps the common trigger");
    TEST_ASSERT(split.recordedLevels[1].compiled.trigger_address == LE_ADDR_MAKE_DIN(1) &&
                split.recordedLevels[1].compiled.trigger_edge == LE_SER_EDGE_FALLING, "Level 2 uses its own block");

    // 8. Settings survive saving and opening, also more than once
    JsonSerializer serializer;
    ProjectModel reopened;
    TEST_ASSERT(serializer.deserializeProject(&reopened, serializer.serializeProject(&model)), "Project opens again");
    TEST_ASSERT(reopened.eventRecorderConfig() == model.eventRecorderConfig(), "Recorder settings are the same after opening");
    const QJsonDocument snapshot = serializer.serializeProject(&reopened);
    reopened.clearProject();
    TEST_ASSERT(serializer.deserializeProject(&reopened, snapshot) &&
                reopened.eventRecorderConfig() == model.eventRecorderConfig(), "And after undo, which opens a copy");
    CompileResult again = compiler.compile(&reopened, profile);
    TEST_ASSERT(again.success && again.binaryData == split.binaryData, "The reopened project compiles to the same program");

    // 9. Settings page
    ProjectSettingsDialog dialog(&model, profile);
    TEST_ASSERT(dialog.eventRecorderRegistersTable(0)->rowCount() == 2, "Settings list the marked signals");
    QStringList cells;
    for (auto* table : dialog.findChildren<QTableWidget*>())
        for (int r = 0; r < table->rowCount(); ++r)
            for (int c = 0; c < table->columnCount(); ++c) if (auto* item = table->item(r, c)) cells << item->text();
    TEST_ASSERT(cells.contains("All Levels") && !cells.contains("Level 0"), "A trigger block without a level counts for all of them");
    TEST_ASSERT(cells.filter(graph->nodes().at(4)->nodeId()).isEmpty(), "Trigger blocks are listed by title, not by ID");
    graph->nodes().at(3)->setEventRecLevelEnabled(1, false);
    dialog.accept();
    ProjectSettingsDialog after(&model, profile);
    TEST_ASSERT(after.eventRecorderRegistersTable(0)->rowCount() == 1, "A signal that isn't marked any more is gone");
    TEST_ASSERT(!model.eventRecorderConfig().off, "Opening the settings doesn't switch the recorder off");
    QCheckBox* enable = nullptr;
    for (auto* box : after.findChildren<QCheckBox*>()) if (box->text().startsWith("Enable Event Recorder")) enable = box;
    TEST_ASSERT(enable && enable->isChecked(), "Marks count as switched on");
    if (enable) enable->setChecked(false);
    after.accept();
    TEST_ASSERT(model.eventRecorderConfig().off && compiler.compile(&model, profile).recordedLevels.isEmpty(), "The check box switches it off");

    // 10. Complex and integer registers
    BoardRecord record;
    record.status.sample_count = 1;
    record.status.channel_count = 2;
    record.status.row_bytes = 8 + 8 + 4;
    record.status.channels[0] = LE_ADDR_MAKE_CMPLX(2);
    record.status.channels[1] = LE_ADDR_MAKE_INT_REG(5000);
    record.rows = QByteArray(20, 0);
    const float parts[2] = {1.5f, -2.0f};
    const qint32 count = 16777217; // doesn't fit a float
    memcpy(record.rows.data() + 8, parts, 8);
    memcpy(record.rows.data() + 16, &count, 4);
    const RecordedEventData mixed = EventViewerDialog::eventFromRecord(record, nullptr);
    TEST_ASSERT(mixed.signalList.size() == 3 && mixed.signalList[0].address == "%C2.re" && mixed.signalList[0].values.first() == 1.5 &&
                mixed.signalList[1].address == "%C2.im" && mixed.signalList[1].values.first() == -2.0, "A complex register gives two signals");
    TEST_ASSERT(mixed.signalList[2].address == "%N5000" && mixed.signalList[2].values.first() == 16777217.0, "Integers keep every digit");
}

/** Sequence of events: from the sheet to the viewer, over the serial protocol */
TEST(ChangesFromBoard)
{
    const BoardProfile profile = BoardProfile::createDefaultRP2040();
    using Board = SerReader::Board;

    // 1. Compile. START is on two sheets, so it is one signal with both edges.
    ProjectModel model;
    NodeGraph* graph = buildRecordedSheet(model);
    auto* start = graph->nodes().at(0);
    auto* run = graph->nodes().at(2);
    auto* spare = graph->nodes().at(3);
    start->setSerEnabled(true);
    run->setSerEnabled(true);
    run->setSerTrigger("both");
    spare->setSerEnabled(true);
    spare->setSerTrigger("falling");
    auto* second = new NodeGraph("Second", &model);
    model.addGraph(second);
    auto* again = new DigitalInputNode();
    again->setProperty("address", "%DIN0");
    again->setSerEnabled(true);
    again->setSerTrigger("falling");
    auto* out = new DigitalOutputNode();
    out->setProperty("address", "%DOUT0");
    out->setProperty("alias", "LAMP");
    out->setSerEnabled(true);
    out->setSerTrigger("both");
    second->addNode(again);
    second->addNode(out);
    second->addConnection(new NodeConnection(again->outputPins().first(), out->inputPins().first()));

    CircuitCompiler compiler;
    CompileResult result = compiler.compile(&model, profile);
    TEST_ASSERT(result.success, QString("Marked signals compile: %1").arg(result.errorMessage));
    if (!result.success) return;
    TEST_ASSERT(result.ser.watched.size() == 4 && result.ser.compiled.size() == 4, "Four signals, because a pin on two sheets is one");
    TEST_ASSERT(result.ser.watched[0].label == "START" && result.ser.watched[0].edge == "both", "It keeps both edges");
    TEST_ASSERT(result.ser.compiled[0].address == LE_ADDR_MAKE_DIN(0) && result.ser.compiled[3].address == LE_ADDR_MAKE_DOUT(0), "Pins keep their places");
    TEST_ASSERT(result.memory.ser == 64 * 16 + 8 && result.memory.ser == result.ser.ramBytes(), QString("The list needs 1032 bytes (got %1)").arg(result.memory.ser));

    // 2. The viewer reads what the board noted between two polls
    BoardComms comms;
    SimulatedBoard board(comms);
    SerReader* reader = comms.serReader();
    TEST_ASSERT(comms.lastProfile().features().ser, "The board says that it keeps a list");
    TEST_ASSERT(board.load(result.binaryData), "Simulated board loads the program");
    SerViewerDialog viewer(nullptr, &comms, &model);
    viewer.setPaused(true); // the test polls
    int compiles = 0;
    QList<SerProgram> programs = {result.ser};
    viewer.setNameSource([&](bool compile) {
        compiles += compile;
        return programs;
    });
    auto poll = [&]() {
        viewer.pollDevice();
        board.exchange();
    };
    board.scan(5);
    poll();
    TEST_ASSERT(reader->board() == Board::Ready && viewer.eventCount() == 0, "Nothing changed yet");
    TEST_ASSERT(viewer.boardState().contains("watches 4 signals"), "Status line says what the board watches");

    auto pulse = [&](int scansOn, int scansOff) {
        board.setInput(0, true);
        board.scan(scansOn);
        board.setInput(0, false);
        board.scan(scansOff);
    };
    pulse(3, 5); // 3 ms, far too short for a poll every 500 ms
    poll();
    TEST_ASSERT(viewer.eventCount() == 6, QString("A pulse of 3 ms gives two changes on each of three signals (got %1)").arg(viewer.eventCount()));
    if (viewer.eventCount() != 6) return;
    QStringList names;
    for (const auto& e : viewer.events()) names << e.alias + (e.value ? "+" : "-");
    TEST_ASSERT(names == QStringList({"START+", "RUN+", "LAMP+", "START-", "RUN-", "LAMP-"}), QString("In order, by name (got %1)").arg(names.join(' ')));
    const auto& events = viewer.events();
    TEST_ASSERT(events[0].sequenceId == 1 && events[5].sequenceId == 6, "Changes keep the numbers of the board");
    TEST_ASSERT(events[3].timestampUs - events[0].timestampUs == 3000 && events[3].deltaMs == 3.0 && events[1].deltaMs == 0.0, "Times are exact to the scan");
    TEST_ASSERT(qAbs(events[0].dateTime.msecsTo(QDateTime::currentDateTime())) < 60000, "And have a time of day");
    TEST_ASSERT(events[0].byBoard && SerEventItem::fromJson(events[0].toJson()).byBoard && !SerEventItem::fromJson({}).byBoard, "A saved list says whose clock it was");
    TEST_ASSERT(viewer.tableWidget()->item(0, 3)->text() == "%DIN0" && viewer.tableWidget()->item(5, 3)->text() == "%DOUT0", "Table shows the registers");
    TEST_ASSERT(compiles == 0, "Names come from the last compile");
    poll();
    TEST_ASSERT(viewer.eventCount() == 6, "A change is read once");

    // 3. A damaged reply is asked for again, and nothing is lost or doubled
    for (int i = 0; i < 5; ++i) pulse(1, 1); // 30 changes, five replies
    board.damageReply = 4;
    poll();
    board.damageReply = 0;
    TEST_ASSERT(viewer.eventCount() > 6 && viewer.eventCount() < 36, "A damaged reply stops the reading");
    for (int i = 0; i < 100 && viewer.eventCount() < 36; ++i) {
        QThread::msleep(10);
        QCoreApplication::processEvents();
        board.exchange();
    }
    bool inOrder = viewer.eventCount() == 36;
    for (int i = 0; inOrder && i < 36; ++i) inOrder = viewer.events()[i].sequenceId == static_cast<quint32>(i + 1);
    TEST_ASSERT(inOrder, QString("All 36 arrive once and in order (got %1)").arg(viewer.eventCount()));

    // 4. The board goes on alone. A new connection continues where the last one ended.
    pulse(2, 2);
    emit comms.disconnected();
    pulse(2, 2);
    emit comms.connected("test");
    poll();
    TEST_ASSERT(viewer.eventCount() == 48 && viewer.events().last().sequenceId == 48, QString("Changes without a connection aren't lost (got %1)").arg(viewer.eventCount()));
    TEST_ASSERT(reader->missed() == 0, "Nothing is reported as lost");

    // 5. More changes than the board can keep
    for (int i = 0; i < 20; ++i) pulse(1, 1); // 120 changes, room for 64
    poll();
    TEST_ASSERT(viewer.eventCount() == 48 + 64 && viewer.events().last().sequenceId == 168, "The newest 64 are read");
    TEST_ASSERT(reader->missed() == 56 && viewer.boardState().contains("56 older changes"), QString("The viewer says how many are missing (got %1)").arg(reader->missed()));

    // 6. Clearing the window and clearing the board are two things
    viewer.clearEvents();
    poll();
    TEST_ASSERT(viewer.eventCount() == 0 && reader->status().count == 64, "Clearing the window leaves the board alone");
    TEST_ASSERT(viewer.clearBoardButton()->isEnabled(), "The board can be cleared");
    pulse(1, 1); // not read yet, so it has to stay
    viewer.clearBoardButton()->click();
    board.exchange();
    poll();
    TEST_ASSERT(viewer.eventCount() == 6 && reader->status().count == 6 && reader->missed() == 0, "Changes that weren't read yet stay on the board");

    // 7. A saved session, and back to the board
    QTemporaryDir folder;
    const QString file = folder.filePath("list.leser");
    TEST_ASSERT(viewer.exportSession(file) && viewer.importSession(file) && viewer.isOffline(), "The list can be saved and opened");
    pulse(1, 1);
    poll();
    TEST_ASSERT(viewer.eventCount() == 6, "A saved list isn't mixed with new changes");
    viewer.goLiveButton()->click();
    viewer.setPaused(true);
    poll();
    TEST_ASSERT(viewer.eventCount() == 12, QString("Going live shows what the board has (got %1)").arg(viewer.eventCount()));

    // 8. Another program: same numbers, no wrong names
    run->setSerEnabled(false);
    CompileResult other = compiler.compile(&model, profile);
    TEST_ASSERT(other.success && other.ser.watched.size() == 3, "A signal that isn't marked any more is gone");
    TEST_ASSERT(board.load(other.binaryData), "Simulated board loads the other program");
    board.setInput(0, false);
    board.scan(2);
    pulse(1, 1);
    poll();
    TEST_ASSERT(viewer.eventCount() == 16 && compiles == 1, "The viewer compiles the project once to look for names");
    TEST_ASSERT(viewer.events().last().alias == "%DOUT0" && viewer.boardState().contains("No names"), "Signals are called by their registers, not by wrong names");
    TEST_ASSERT(viewer.events().last().sequenceId > viewer.events()[11].sequenceId, "Numbers go on");
    programs.prepend(other.ser);
    pulse(1, 1);
    poll();
    TEST_ASSERT(viewer.events().last().alias == "LAMP" && compiles == 1, "They have names again when the project fits");

    // 9. No marks, or switched off: the IDE compares states, and says so
    SerConfig off;
    off.off = true;
    model.setSerConfig(off);
    CompileResult plain = compiler.compile(&model, profile);
    TEST_ASSERT(plain.success && plain.ser.watched.isEmpty() && plain.memory.ser == 0, "Switched off, the list isn't compiled");
    JsonSerializer serializer;
    ProjectModel reopened, untouched;
    TEST_ASSERT(serializer.deserializeProject(&reopened, serializer.serializeProject(&model)) && reopened.serConfig() == off, "The switch is saved");
    TEST_ASSERT(serializer.deserializeProject(&reopened, serializer.serializeProject(&untouched)) && !reopened.serConfig().off, "A project without the setting gets the default");
    TEST_ASSERT(board.load(plain.binaryData), "Simulated board loads the plain program");
    comms.setActiveChannelCounts(16, 16, 128); // the runtime in this process has room for more pins than the board of the project
    viewer.clearEvents();
    poll();
    poll();
    TEST_ASSERT(reader->board() == Board::NotWatching && viewer.boardState().contains("no marked signals") && !viewer.clearBoardButton()->isEnabled(), "Viewer says that nothing is marked");
    board.setInput(0, true);
    board.scan();
    poll();
    TEST_ASSERT(viewer.eventCount() >= 2 && !viewer.events().first().byBoard, "It still shows changes that it sees itself");

    // 10. Firmware without the commands
    QList<QByteArray> asked;
    comms.setLoopback([&](const QByteArray& packet) { asked.append(packet); });
    reader->reset();
    viewer.pollDevice();
    TEST_ASSERT(asked.size() == 1, "Viewer asks again after a reset");
    comms.processIncomingBytes(BoardComms::buildPacket(LE_CMD_NACK, static_cast<quint8>(asked.last().at(2)), QByteArray(1, '\xFF')));
    TEST_ASSERT(reader->board() == Board::NoList && viewer.boardState().contains("Times are from this computer"), "Viewer says whose times it shows");
    asked.clear();
    viewer.pollDevice();
    TEST_ASSERT(asked.size() == 1 && static_cast<quint8>(asked.last().at(3)) != LE_CMD_GET_SER_STATUS, "Old firmware is only asked for its state");

    // 11. Too many signals
    NodeGraph many("Many");
    for (int i = 0; i < 65; ++i) {
        auto* node = new BoolRegisterNode();
        node->setAlias(QString("B%1").arg(i));
        node->setSerEnabled(true);
        many.addNode(node);
    }
    CompileResult tooMany = compiler.compile(&many, BoardProfile::createDefaultSimulator());
    TEST_ASSERT(!tooMany.success && tooMany.errorMessage.contains("64"), QString("More than 64 signals are reported: %1").arg(tooMany.errorMessage));

    // 12. Settings page
    model.setSerConfig({});
    ProjectSettingsDialog dialog(&model, profile);
    TEST_ASSERT(dialog.serRegistersTable()->rowCount() == 4, "Settings list every mark");
    QString budget;
    for (auto* label : dialog.findChildren<QLabel*>()) if (label->text().contains("RAM for records")) budget = label->text();
    TEST_ASSERT(budget.contains("sequence of events: 1032"), QString("The memory budget counts the list as RAM (got %1)").arg(budget));
}

/** Graphs of the viewer, and saving which ones are open */
TEST(EventTabWidget)
{
    RecordedEventData ev;
    ev.id = "EVT_TEST_100";
    ev.title = "Overcurrent Fault Event";
    ev.timestamp = QDateTime::currentDateTime();
    ev.triggerTimeUs = 500000;
    ev.triggerAddress = "%DIN0";
    ev.triggerAlias = "MAIN_BREAKER";
    ev.triggerEdge = "rising";
    ev.sampleRateHz = 2000;
    ev.preTriggerSamples = 16;
    ev.postTriggerSamples = 32;

    EventSignalData sig1;
    sig1.name = "%DIN0 (TRIP_CMD)";
    sig1.address = "%DIN0";
    sig1.alias = "TRIP_CMD";
    sig1.isDigital = true;
    sig1.timestampsUs = {0, 1000, 2000, 3000};
    sig1.values = {0.0f, 0.0f, 1.0f, 1.0f};
    ev.signalList.append(sig1);

    EventSignalData sig2;
    sig2.name = "%AIN0 (PHASE_A_CURRENT)";
    sig2.address = "%AIN0";
    sig2.alias = "PHASE_A_CURRENT";
    sig2.isDigital = false;
    sig2.timestampsUs = {0, 1000, 2000, 3000};
    sig2.values = {10.5f, 15.2f, 120.0f, 135.5f};
    ev.signalList.append(sig2);

    EventTabWidget tab(ev);
    TEST_ASSERT(tab.eventId() == "EVT_TEST_100", "EventTabWidget has expected event ID");
    TEST_ASSERT(tab.graphPlots().size() == 1, "EventTabWidget initializes with 1 default graph plot");
    TEST_ASSERT(tab.activePlot() != nullptr, "Active plot pointer is valid");

    WaveformPlotWidget* p2 = tab.addGraphPlot("Analog Phase Currents");
    TEST_ASSERT(p2 != nullptr, "addGraphPlot returned new plot widget");
    TEST_ASSERT(tab.graphPlots().size() == 2, "Graph plots count incremented to 2");
    TEST_ASSERT(tab.activePlot() == p2, "Active plot is newly added plot");

    QJsonObject state = tab.saveState();
    TEST_ASSERT(state["event_id"].toString() == "EVT_TEST_100", "Saved state preserves event_id");
    TEST_ASSERT(state["plots"].toArray().size() == 2, "Saved state preserves 2 plots");

    tab.removeGraphPlot(p2);
    TEST_ASSERT(tab.graphPlots().size() == 1, "Plot removed, count decremented to 1");

    tab.restoreState(state);
    TEST_ASSERT(tab.graphPlots().size() == 2, "State restoration recovered both plots");
}

/** Waveform generation, session export/import */
TEST(EventViewerDialogSession)
{
    // Test RecordedEventData serialization roundtrip
    RecordedEventData rev;
    rev.id = "EVT_TEST_42";
    rev.title = "Test Trip Event";
    rev.timestamp = QDateTime::currentDateTime();
    rev.triggerTimeUs = 1234567890;
    rev.triggerAddress = "%DIN0";
    rev.triggerAlias = "ESTOP";
    rev.triggerEdge = "rising";
    rev.levelId = 1;
    rev.sampleRateHz = 1000;
    rev.preTriggerSamples = 8;
    rev.postTriggerSamples = 24;

    EventSignalData sig;
    sig.name = "%DIN0 (ESTOP)";
    sig.address = "%DIN0";
    sig.alias = "ESTOP";
    sig.isDigital = true;
    sig.timestampsUs << 1000 << 2000 << 3000;
    sig.values << 0.0f << 1.0f << 1.0f;
    rev.signalList.append(sig);

    QJsonObject revJson = rev.toJson();
    TEST_ASSERT(revJson["id"].toString() == "EVT_TEST_42", "RecordedEventData toJson serialized id");
    TEST_ASSERT(revJson["trigger_address"].toString() == "%DIN0", "RecordedEventData toJson serialized trigger_address");
    TEST_ASSERT(revJson["trigger_alias"].toString() == "ESTOP", "RecordedEventData toJson serialized trigger_alias");

    RecordedEventData restoredRev = RecordedEventData::fromJson(revJson);
    TEST_ASSERT(restoredRev.id == "EVT_TEST_42", "RecordedEventData fromJson restored id");
    TEST_ASSERT(restoredRev.triggerAddress == "%DIN0", "RecordedEventData fromJson restored triggerAddress");
    TEST_ASSERT(restoredRev.signalList.size() == 1, "RecordedEventData fromJson restored signalList count");
    TEST_ASSERT(restoredRev.signalList.first().alias == "ESTOP", "RecordedEventData fromJson restored signal alias");

    // Test EventViewerDialog session persistence
    EventViewerDialog evDlg;
    TEST_ASSERT(evDlg.eventCount() == 0, "EventViewerDialog initial event count is 0");
    TEST_ASSERT(!evDlg.isPaused(), "EventViewerDialog default isPaused is false");
    evDlg.setPaused(true);
    TEST_ASSERT(evDlg.isPaused(), "EventViewerDialog setPaused(true) updated pause state");
    evDlg.setPaused(false);

    // Add event and trigger simulated capture
    evDlg.addEvent(rev);
    TEST_ASSERT(evDlg.eventCount() == 1, "EventViewerDialog addEvent incremented count to 1");

    evDlg.triggerSimulatedEvent();
    TEST_ASSERT(evDlg.eventCount() == 2, "triggerSimulatedEvent added simulated event capture (count=2)");

    // Export session to file
    QTemporaryDir tempDir;
    QString exportPath = tempDir.filePath("EventViewer_Session.json");
    bool exportOk = evDlg.exportSession(exportPath);
    TEST_ASSERT(exportOk, "EventViewerDialog exportSession returned true");
    TEST_ASSERT(QFile::exists(exportPath), "EventViewerDialog exportSession wrote session file to disk");

    // Import session into a fresh dialog
    EventViewerDialog importedDlg;
    bool importOk = importedDlg.importSession(exportPath);
    TEST_ASSERT(importOk, "EventViewerDialog importSession returned true");
    TEST_ASSERT(importedDlg.eventCount() == 2, "EventViewerDialog importSession restored 2 events");
    TEST_ASSERT(importedDlg.isOffline(), "EventViewerDialog importSession set offline mode");
    TEST_ASSERT(importedDlg.events().first().id == "EVT_TEST_42", "Imported first event matches original eventId");

    importedDlg.clearEvents();
    TEST_ASSERT(importedDlg.eventCount() == 0, "clearEvents reset imported event count to 0");
}

/** SerEventItem serialization, table filtering, session export/import */
TEST(SerViewerDialogSession)
{
    // SerEventItem JSON round-trip
    SerEventItem item;
    item.sequenceId = 101;
    item.timestampUs = 12345678000;
    item.dateTime = QDateTime::currentDateTime();
    item.address = "X001";
    item.alias = "EmergencyStopButton";
    item.direction = "Falling";
    item.value = 0;
    item.deltaMs = 12.5;

    QJsonObject json = item.toJson();
    TEST_ASSERT(json["sequence_id"].toInt() == 101, "SerEventItem toJson sequence_id is 101");
    TEST_ASSERT(json["address"].toString() == "X001", "SerEventItem toJson address is X001");
    TEST_ASSERT(json["alias"].toString() == "EmergencyStopButton", "SerEventItem toJson alias is EmergencyStopButton");
    TEST_ASSERT(json["direction"].toString() == "Falling", "SerEventItem toJson direction is Falling");

    SerEventItem restoredItem = SerEventItem::fromJson(json);
    TEST_ASSERT(restoredItem.sequenceId == 101, "SerEventItem fromJson restored sequenceId");
    TEST_ASSERT(restoredItem.address == "X001", "SerEventItem fromJson restored address");
    TEST_ASSERT(restoredItem.alias == "EmergencyStopButton", "SerEventItem fromJson restored alias");
    TEST_ASSERT(restoredItem.direction == "Falling", "SerEventItem fromJson restored direction");
    TEST_ASSERT(restoredItem.value == 0, "SerEventItem fromJson restored value");

    // SerViewerDialog session and filtering lifecycle
    SerViewerDialog serDlg;
    TEST_ASSERT(serDlg.eventCount() == 0, "SerViewerDialog initial event count is 0");

    SerEventItem item2;
    item2.sequenceId = 102;
    item2.timestampUs = 12345679000;
    item2.dateTime = QDateTime::currentDateTime();
    item2.address = "Y002";
    item2.alias = "MotorContactor";
    item2.direction = "Rising";
    item2.value = 1;
    item2.deltaMs = 1.0;

    serDlg.addEvent(item);
    serDlg.addEvent(item2);
    TEST_ASSERT(serDlg.eventCount() == 2, "SerViewerDialog addEvent populated 2 events");
    TEST_ASSERT(serDlg.tableWidget()->rowCount() == 2, "SerViewerDialog populated 2 table rows");

    // Test filtering
    serDlg.searchFilterEdit()->setText("Emergency");
    serDlg.applyFilters();
    TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(0), "Row 0 (EmergencyStopButton) is visible with 'Emergency' filter");
    TEST_ASSERT(serDlg.tableWidget()->isRowHidden(1), "Row 1 (MotorContactor) is hidden with 'Emergency' filter");

    serDlg.searchFilterEdit()->clear();
    serDlg.directionFilterCombo()->setCurrentIndex(1); // 1 = Rising Only
    serDlg.applyFilters();
    TEST_ASSERT(serDlg.tableWidget()->isRowHidden(0), "Row 0 (Falling) is hidden with 'Rising' direction filter");
    TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(1), "Row 1 (Rising) is visible with 'Rising' direction filter");

    serDlg.directionFilterCombo()->setCurrentIndex(0); // All
    serDlg.applyFilters();
    TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(0), "Row 0 visible after resetting filters");
    TEST_ASSERT(!serDlg.tableWidget()->isRowHidden(1), "Row 1 visible after resetting filters");

    // Session export and import
    QTemporaryDir tempDir;
    QString serSessionPath = tempDir.filePath("SerViewer_Session.json");
    bool serExportOk = serDlg.exportSession(serSessionPath);
    TEST_ASSERT(serExportOk, "SerViewerDialog exportSession returned true");
    TEST_ASSERT(QFile::exists(serSessionPath), "SerViewerDialog session file exists on disk");

    SerViewerDialog importedSerDlg;
    bool serImportOk = importedSerDlg.importSession(serSessionPath);
    TEST_ASSERT(serImportOk, "SerViewerDialog importSession returned true");
    TEST_ASSERT(importedSerDlg.eventCount() == 2, "SerViewerDialog imported 2 events");
    TEST_ASSERT(importedSerDlg.isOffline(), "SerViewerDialog set offline mode on import");
    TEST_ASSERT(importedSerDlg.events()[0].alias == "EmergencyStopButton", "Imported item 0 alias is EmergencyStopButton");
    TEST_ASSERT(importedSerDlg.events()[1].alias == "MotorContactor", "Imported item 1 alias is MotorContactor");
}

/** High-speed oscillography rendering, signal mapping, cursors, and drop routing */
TEST(WaveformCanvas)
{
    WaveformCanvas canvas;
    TEST_ASSERT(canvas.triggerTimeUs() == 0, "WaveformCanvas default triggerTimeUs is 0");
    TEST_ASSERT(canvas.hoverTimeUs() == -1, "WaveformCanvas default hoverTimeUs is -1");
    TEST_ASSERT(!canvas.hasHover(), "WaveformCanvas default hasHover is false");
    TEST_ASSERT(canvas.activeAddresses().isEmpty(), "WaveformCanvas default activeAddresses is empty");
    TEST_ASSERT(canvas.signalMap().isEmpty(), "WaveformCanvas default signalMap is empty");

    // Populate mock signals (digital + analog)
    EventSignalData dSig;
    dSig.name = "%DIN0 (ESTOP)";
    dSig.address = "%DIN0";
    dSig.alias = "ESTOP";
    dSig.isDigital = true;
    dSig.timestampsUs = { 0, 1000, 2500, 5000, 7500 };
    dSig.values = { 0.0f, 1.0f, 1.0f, 0.0f, 0.0f };

    EventSignalData aSig;
    aSig.name = "%AIN0 (Current Phase A)";
    aSig.address = "%AIN0";
    aSig.alias = "IA";
    aSig.isDigital = false;
    aSig.timestampsUs = { 0, 1000, 2500, 5000, 7500 };
    aSig.values = { 0.0f, 12.5f, 25.0f, 18.2f, 5.1f };

    QMap<QString, EventSignalData> sigMap;
    sigMap.insert(dSig.address, dSig);
    sigMap.insert(aSig.address, aSig);

    QStringList activeList = { "%DIN0", "%AIN0" };
    QMap<QString, QColor> colMap;
    colMap.insert("%DIN0", QColor("#FF5722"));
    colMap.insert("%AIN0", QColor("#2196F3"));

    QMap<QString, bool> visMap;
    visMap.insert("%DIN0", true);
    visMap.insert("%AIN0", true);

    canvas.setSignals(sigMap, activeList, colMap, visMap, 2500);

    TEST_ASSERT(canvas.signalMap().size() == 2, "WaveformCanvas signalMap populated with 2 signals");
    TEST_ASSERT(canvas.activeAddresses().size() == 2, "WaveformCanvas activeAddresses populated with 2 signals");
    TEST_ASSERT(canvas.triggerTimeUs() == 2500, "WaveformCanvas triggerTimeUs set to 2500 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs");
    TEST_ASSERT(canvas.colors().value("%DIN0") == QColor("#FF5722"), "WaveformCanvas color map preserved for %DIN0");
    TEST_ASSERT(canvas.visibility().value("%AIN0") == true, "WaveformCanvas visibility preserved for %AIN0");

    // Hover cursor tracking
    canvas.setHoverCursorUs(1800);
    TEST_ASSERT(canvas.hoverTimeUs() == 1800, "WaveformCanvas setHoverCursorUs updated hover cursor to 1800 ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Âµs");

    // Integration with WaveformPlotWidget
    WaveformPlotWidget plot(3);
    TEST_ASSERT(plot.canvas() != nullptr, "WaveformPlotWidget::canvas accessor returns non-null WaveformCanvas");
    TEST_ASSERT(plot.plotIndex() == 3, "WaveformPlotWidget plotIndex matches 3");
}

/** Retained values against the board's storage for kept values, and project settings persistence */
TEST(EventRecorderPageBudget)
{
    EventRecorderPage erPage;
    ProjectModel model;
    BoardProfile profile = BoardProfile::createDefaultSTM32();

    // Populate settings
    erPage.populateEventRecorderSettings(&model, profile);
    TEST_ASSERT(erPage.levelRegistersTable(0) != nullptr, "Level 1 registers table exists");
    TEST_ASSERT(erPage.levelRegistersTable(1) != nullptr, "Level 2 registers table exists");
    TEST_ASSERT(erPage.levelRegistersTable(2) != nullptr, "Level 3 registers table exists");
    TEST_ASSERT(erPage.triggerTable() != nullptr, "Event recorder trigger table exists");
    TEST_ASSERT(erPage.serRegistersTable() != nullptr, "SER registers table exists");

    // Verify budget calculation runs
    erPage.updateMemoryBudget(&model, profile);
    QLabel* budgetLbl = erPage.findChild<QLabel*>();
    TEST_ASSERT(budgetLbl != nullptr, "NVRAM budget preview label found");

    // Add dummy nodes with retentive and SER flags to model graph
    NodeGraph* g = new NodeGraph("MainSheet");
    model.addGraph(g);
    TEST_ASSERT(g != nullptr, "ProjectModel has currentGraph");
    if (g) {
        BoolRegisterNode* bNode = new BoolRegisterNode();
        bNode->setProperty("address", "%B10");
        bNode->setProperty("alias", "ALARM_LATCH");
        bNode->setProperty("retentive", true);
        bNode->setSerEnabled(true);
        bNode->setSerTrigger("both");
        bNode->setEventRecLevelEnabled(1, true);
        g->addNode(bNode);

        erPage.populateEventRecorderSettings(&model, profile);
        TEST_ASSERT(erPage.levelRegistersTable(0)->rowCount() >= 1, "Level 1 table populated with canvas node");
        TEST_ASSERT(erPage.serRegistersTable()->rowCount() >= 1, "SER table populated with canvas node");

        erPage.saveEventRecorderSettings(&model);
        const auto& erCfg = model.eventRecorderConfig();
        TEST_ASSERT(erCfg.levels.size() == 3, "Saved event recorder has 3 levels configured");

        const auto& serCfg = model.serConfig();
        TEST_ASSERT(!serCfg.off, "Opening the settings doesn't switch the list off");
        TEST_ASSERT(serCfg.capacity == 64, "Default SER capacity is 64");
    }
}

} // namespace LogicElements
