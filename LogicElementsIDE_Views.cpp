#include "stdafx.h"
#include "src/elements/ElementSpec.h"
#include "LogicElementsIDE.h"
#include "src/controllers/SheetController.h"
#include "src/controllers/ToolBarManager.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/CompilationController.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/SceneGraphBinder.h"
#include "src/panels/PropertiesPanel.h"
#include "src/boards/BoardPanel.h"
#include "src/models/ProjectModel.h"
#include "src/models/NodeGraph.h"
#include "src/modules/ModuleDefinition.h"
#include "src/modules/ModuleNode.h"
#include "src/nodes/NodeBase.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/OverlayModeController.h"
#include "src/settings/AppSettings.h"
#include "src/canvas/OverlayMode.h"
#include "le_process_image.h"
#include <QtWidgets/QLabel>
#include <QtCore/QTimer>

void LogicElementsIDE::watchCircuit(NodeGraph* graph)
{
    if (!graph) return;
    // Not to the window, because a graph also changes while the window is being deleted
    connect(graph, &NodeGraph::graphChanged, m_circuitTimer, qOverload<>(&QTimer::start), Qt::UniqueConnection);
    connect(graph, &NodeGraph::graphChanged, m_projectModel, &ProjectModel::markModified, Qt::UniqueConnection);
}

void LogicElementsIDE::syncCircuitUsage()
{
    if (!panels().board) return;

    // After a compile the meters show what it found, with a * once the circuit is another
    const CompileStats& stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
    if (stats.valid && m_compilationController) {
        panels().board->showStatistics(stats, m_compilationController->fingerprint() != stats.fingerprint);
        m_sheetController->updateAllModuleEditorOverlays();
        updateBoardWindow();
        return;
    }

    int dinCount = 0, doutCount = 0, boolRegs = 0, floats = 0, timers = 0, counters = 0;
    int ainCount = 0, aoutCount = 0, intRegs = 0, complexRegs = 0, dspCount = 0;
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = false;

    for (int i = 0; i < tabWidget()->count(); ++i) {
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(tabWidget()->widget(i));
        if (!view || !view->scene()) continue;

        for (QGraphicsItem* item : view->scene()->items()) {
            NodeBase* n = dynamic_cast<NodeBase*>(item);
            if (!n) continue;
            QString t = n->nodeType().toUpper();
            if (t == "INPUT" || t == "DIGITALINPUT") dinCount++;
            else if (t == "OUTPUT" || t == "DIGITALOUTPUT") doutCount++;
            else if (t == "AIN" || t == "ANALOGINPUT") ainCount++;
            else if (t == "AOUT" || t == "ANALOGOUTPUT") aoutCount++;
            else if (t == "BOOLREGISTER" || t == "BOOL_REGISTER") boolRegs++;
            else if (t == "FLOATREGISTER" || t == "FLOAT_REGISTER") floats++;
            else if (t == "INTREGISTER" || t == "INTEGERREGISTER" || t == "INT_REGISTER") intRegs++;
            else if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER") { complexRegs++; usesComplex = true; }
            else if (t == "TON" || t == "TOF" || t == "TP") timers++;
            else if (t == "CTU" || t == "CTD" || t == "CTUD") counters++;

            if (ElementSpecs::usesProtection(t)) usesProt = true;
            if (t == "I2C" || t == "SPI") usesBus = true;
            if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD") {
                usesDsp = true;
                dspCount++;
            }
            if (ElementSpecs::usesComplex(t)) {
                usesComplex = true;
            }
        }
    }

    le_header_t header{};
    header.digital_in_count = static_cast<quint16>(dinCount);
    header.digital_out_count = static_cast<quint16>(doutCount);
    header.bool_reg_count = static_cast<quint16>(boolRegs);
    header.float_reg_count = static_cast<quint16>(floats);
    header.int_reg_count = static_cast<quint16>(intRegs);
    header.complex_reg_count = static_cast<quint16>(complexRegs);
    header.analog_in_count = static_cast<quint16>(ainCount);
    header.analog_out_count = static_cast<quint16>(aoutCount);
    const int estArena = static_cast<int>(le_process_image_regs_len(&header));
    int estStateImg = timers * 16 + counters * 8 + dspCount * 24;
    int estWorkspace = estArena + estStateImg;

    int estBytes = static_cast<int>(sizeof(header)) + (dinCount + doutCount + boolRegs + floats + intRegs + complexRegs + timers + counters + dspCount) * static_cast<int>(sizeof(le_instruction_t));

    panels().board->updateUsage(dinCount, doutCount, boolRegs, floats, timers, counters, estBytes,
                              usesProt, usesBus, ainCount,
                              intRegs, complexRegs, estWorkspace,
                              usesDsp, dspCount, usesComplex, aoutCount);
    panels().board->showEstimate();
    m_sheetController->updateAllModuleEditorOverlays();
    updateBoardWindow();
}

void LogicElementsIDE::navigateToNode(NodeBase* targetNode)
{
    if (!targetNode) return;

    // 1. Search existing open tabs
    for (int i = 0; i < tabWidget()->count(); ++i) {
        QWidget* w = tabWidget()->widget(i);
        NodeGraphicsView* view = SheetController::viewIn(w);
        if (view && view->scene() == targetNode->scene()) {
            tabWidget()->setCurrentIndex(i);
            targetNode->scene()->clearSelection();
            targetNode->setSelected(true);
            view->centerOn(targetNode);
            panels().properties->setNode(targetNode);
            if (m_toolBarManager->statusLabel()) {
                m_toolBarManager->statusLabel()->setText(QString("Navigated to tag '%1' in tab '%2'").arg(targetNode->title(), tabWidget()->tabText(i)));
            }
            return;
        }
    }

    // 2. Search un-opened module definitions in the project
    if (m_projectModel) {
        for (ModuleDefinition* modDef : m_projectModel->modules()) {
            if (modDef && modDef->graph() && modDef->graph()->nodes().contains(targetNode)) {
                openModuleEditor(modDef);
                QWidget* w = tabWidget()->currentWidget();
                NodeGraphicsView* view = SheetController::viewIn(w);
                if (view && targetNode->scene()) {
                    targetNode->scene()->clearSelection();
                    targetNode->setSelected(true);
                    view->centerOn(targetNode);
                    panels().properties->setNode(targetNode);
                }
                if (m_toolBarManager->statusLabel()) {
                    m_toolBarManager->statusLabel()->setText(QString("Opened module '%1' and navigated to tag '%2'").arg(modDef->moduleName(), targetNode->title()));
                }
                return;
            }
        }
    }
}

void LogicElementsIDE::openSerViewer()
{
    if (!m_serViewer) {
        m_serViewer = new LogicElements::SerViewerDialog(this, m_comms, m_projectModel);
        m_serViewer->setNameSource([this](bool compile) {
            if (compile) compileCircuit();
            return m_compilationController->serPrograms();
        });
    } else {
        m_serViewer->setBoardComms(m_comms);
        m_serViewer->setProjectModel(m_projectModel);
    }
    m_serViewer->show();
    m_serViewer->raise();
    m_serViewer->activateWindow();
}

void LogicElementsIDE::openEventViewer()
{
    if (!m_eventViewer) {
        m_eventViewer = new LogicElements::EventViewerDialog(this, m_comms, m_projectModel);
        m_eventViewer->setNameSource([this](bool compile) {
            if (compile) compileCircuit();
            return m_compilationController->recordedLevels();
        });
    } else {
        m_eventViewer->setBoardComms(m_comms);
        m_eventViewer->setProjectModel(m_projectModel);
    }
    m_eventViewer->show();
    m_eventViewer->raise();
    m_eventViewer->activateWindow();
}
