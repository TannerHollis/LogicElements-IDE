#include "stdafx.h"
#include "LogicElementsIDE.h"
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
#include <QtWidgets/QLabel>

void LogicElementsIDE::syncCircuitUsage()
{
    if (!m_boardPanel) return;

    // After a compile the meters show what it found, with a * once the circuit is another
    const CompileStats& stats = m_projectModel ? m_projectModel->compileStats() : CompileStats();
    if (stats.valid && m_compilationController) {
        m_boardPanel->showStatistics(stats, m_compilationController->fingerprint() != stats.fingerprint);
        updateAllModuleEditorOverlays();
        updateBoardWindow();
        return;
    }

    int dinCount = 0, doutCount = 0, boolRegs = 0, floats = 0, timers = 0, counters = 0;
    int ainCount = 0, aoutCount = 0, intRegs = 0, complexRegs = 0, dspCount = 0;
    bool usesProt = false, usesBus = false, usesDsp = false, usesComplex = false;

    for (int i = 0; i < m_tabWidget->count(); ++i) {
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(m_tabWidget->widget(i));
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

            if (t == "PID" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "DIRECTIONAL_67" || t == "RECLOSE_79" || t == "BREAKER_FAILURE_50BF" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "FREQ_EST" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") usesProt = true;
            if (t == "I2C" || t == "SPI") usesBus = true;
            if (t.contains("FILTER") || t == "MOVING_AVG" || t == "RATE_LIMITER" || t == "DEADBAND" || t == "WASHOUT" || t == "PEAK_DETECTOR" || t == "RMS" || t == "MEDIAN" || t == "DERIVATIVE" || t == "ZERO_CROSSING" || t == "LUT_1D" || t == "LUT" || t == "TOTALIZER" || t == "MIN_MAX_HOLD") {
                usesDsp = true;
                dspCount++;
            }
            if (t == "COMPLEXREGISTER" || t == "COMPLEX_REGISTER" || t == "RECT2POLAR" || t == "POLAR2RECT" || t == "PHASOR_SHIFT" || t == "PHASOR_1P" || t == "PHASOR_3P" || t == "OVERCURRENT" || t == "OVERCURRENT_51" || t == "DIRECTIONAL_67" || t == "BREAKER_FAILURE_50BF" || t == "SYM_COMP" || t == "DIFF_87" || t == "DIST_21" || t == "PHASE_COMP") {
                usesComplex = true;
            }
        }
    }

    int estArena = LogicElements::calculateRegisterArenaBytes(
        static_cast<quint16>(dinCount),
        static_cast<quint16>(doutCount),
        static_cast<quint16>(boolRegs),
        static_cast<quint16>(floats),
        static_cast<quint16>(intRegs),
        static_cast<quint16>(complexRegs),
        static_cast<quint16>(ainCount)
    );
    int estStateImg = timers * 16 + counters * 8 + dspCount * 24;
    int estWorkspace = estArena + estStateImg;

    int estBytes = static_cast<int>(sizeof(LogicElements::BinaryHeader)) + (dinCount + doutCount + boolRegs + floats + intRegs + complexRegs + timers + counters + dspCount) * static_cast<int>(sizeof(LogicElements::BinaryInstruction));
    int nvramBytes = m_projectModel ? static_cast<int>(m_projectModel->calculateTotalNvramBytes()) : 0;

    m_boardPanel->updateUsage(dinCount, doutCount, boolRegs, floats, timers, counters, estBytes,
                              usesProt, usesBus, ainCount,
                              intRegs, complexRegs, estWorkspace,
                              usesDsp, dspCount, usesComplex, nvramBytes, aoutCount);
    m_boardPanel->showEstimate();
    updateAllModuleEditorOverlays();
    updateBoardWindow();
}

void LogicElementsIDE::setupViewSignals(NodeGraphicsView* view)
{
    if (!view) return;
    connect(view, &NodeGraphicsView::lowFpsDetected, this, &LogicElementsIDE::onLowFpsDetected);
    view->setHardwareAcceleration(AppSettings::hardwareAccelerationEnabled(), AppSettings::msaaSamples());
    if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
        sc->setGridStyle(AppSettings::gridStyle());
        sc->setGridSize(AppSettings::gridStepSize());
        sc->setGridVisible(m_toggleGridAction ? m_toggleGridAction->isChecked() : AppSettings::showGrid());
        disconnect(sc, &NodeGraphicsScene::createRegionRequested, this, nullptr);
        connect(sc, &NodeGraphicsScene::createRegionRequested, this, [this](const QPointF& fallbackPos) {
            createRegionFromSelection(fallbackPos);
        });
    }
}

void LogicElementsIDE::onLowFpsDetected(double fps)
{
    // Strictly only when hardware acceleration is disabled
    if (AppSettings::hardwareAccelerationEnabled() || AppSettings::suppressLowFpsPrompt() || !AppSettings::lowFpsPromptEnabled()) {
        return;
    }

    if (m_performanceBanner) {
        m_performanceBanner->showBanner(fps);
    }
}

QList<NodeGraphicsView*> LogicElementsIDE::allGraphicsViews() const
{
    QList<NodeGraphicsView*> views;
    if (!m_tabWidget) return views;
    for (int t = 0; t < m_tabWidget->count(); ++t) {
        QWidget* w = m_tabWidget->widget(t);
        if (auto* v = qobject_cast<NodeGraphicsView*>(w)) {
            if (!views.contains(v)) views.append(v);
        } else if (w) {
            for (auto* childView : w->findChildren<NodeGraphicsView*>()) {
                if (childView && !views.contains(childView)) {
                    views.append(childView);
                }
            }
        }
    }
    return views;
}

void LogicElementsIDE::applyHardwareAccelerationToAllViews()
{
    bool enabled = AppSettings::hardwareAccelerationEnabled();
    int msaa = AppSettings::msaaSamples();
    if (enabled && m_performanceBanner) {
        m_performanceBanner->hideBanner();
    }
    for (auto* v : allGraphicsViews()) {
        v->setHardwareAcceleration(enabled, msaa);
    }
}

void LogicElementsIDE::setGridStyle(AppSettings::GridStyle style)
{
    AppSettings::setGridStyle(style);
    applyGridSettingsToAllViews();
    if (m_gridLinesAction) m_gridLinesAction->setChecked(style == AppSettings::GridStyle::Lines);
    if (m_gridPointsAction) m_gridPointsAction->setChecked(style == AppSettings::GridStyle::Points);
    if (m_gridBothAction) m_gridBothAction->setChecked(style == AppSettings::GridStyle::LinesAndPoints);
}

void LogicElementsIDE::applyGridSettingsToAllViews()
{
    AppSettings::GridStyle style = AppSettings::gridStyle();
    int step = AppSettings::gridStepSize();
    bool show = m_toggleGridAction ? m_toggleGridAction->isChecked() : AppSettings::showGrid();

    auto updateScene = [style, step, show](NodeGraphicsScene* sc) {
        if (!sc) return;
        sc->setGridStyle(style);
        sc->setGridSize(step);
        sc->setGridVisible(show);
    };

    if (m_currentScene) {
        updateScene(m_currentScene);
    }
    for (auto* v : allGraphicsViews()) {
        if (auto* sc = qobject_cast<NodeGraphicsScene*>(v->scene())) {
            updateScene(sc);
        }
    }
}

void LogicElementsIDE::zoomIn() { if (m_canvasActionController) m_canvasActionController->zoomIn(m_currentView); }
void LogicElementsIDE::zoomOut() { if (m_canvasActionController) m_canvasActionController->zoomOut(m_currentView); }
void LogicElementsIDE::zoomFit() { if (m_canvasActionController) m_canvasActionController->zoomFit(m_currentView, m_currentScene); }

void LogicElementsIDE::toggleGrid()
{
    if (m_canvasActionController && m_toggleGridAction) {
        m_canvasActionController->setGridVisible(allGraphicsViews(), m_toggleGridAction->isChecked());
    }
}

void LogicElementsIDE::toggleSnapToGrid()
{
    if (m_canvasActionController && m_toggleSnapAction) {
        m_canvasActionController->setSnapToGrid(allGraphicsViews(), m_toggleSnapAction->isChecked());
    }
}

void LogicElementsIDE::alignLeft()
{
    if (m_canvasActionController) m_canvasActionController->alignLeft(m_currentScene);
}

void LogicElementsIDE::alignRight()
{
    if (m_canvasActionController) m_canvasActionController->alignRight(m_currentScene);
}

void LogicElementsIDE::alignTop()
{
    if (m_canvasActionController) m_canvasActionController->alignTop(m_currentScene);
}

void LogicElementsIDE::alignBottom()
{
    if (m_canvasActionController) m_canvasActionController->alignBottom(m_currentScene);
}

void LogicElementsIDE::alignCenterH()
{
    if (m_canvasActionController) m_canvasActionController->alignCenterH(m_currentScene);
}

void LogicElementsIDE::alignCenterV()
{
    if (m_canvasActionController) m_canvasActionController->alignCenterV(m_currentScene);
}

void LogicElementsIDE::distributeH()
{
    if (m_canvasActionController) m_canvasActionController->distributeH(m_currentScene);
}

void LogicElementsIDE::distributeV()
{
    if (m_canvasActionController) m_canvasActionController->distributeV(m_currentScene);
}

void LogicElementsIDE::snapSelectedToGrid()
{
    if (m_canvasActionController) m_canvasActionController->snapSelectedToGrid(m_currentScene);
}

void LogicElementsIDE::navigateToNode(NodeBase* targetNode)
{
    if (!targetNode) return;

    // 1. Search existing open tabs
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        QWidget* w = m_tabWidget->widget(i);
        NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
        if (!view && w) view = w->findChild<NodeGraphicsView*>();
        if (view && view->scene() == targetNode->scene()) {
            m_tabWidget->setCurrentIndex(i);
            targetNode->scene()->clearSelection();
            targetNode->setSelected(true);
            view->centerOn(targetNode);
            m_propertiesPanel->setNode(targetNode);
            if (m_statusLabel) {
                m_statusLabel->setText(QString("Navigated to tag '%1' in tab '%2'").arg(targetNode->title(), m_tabWidget->tabText(i)));
            }
            return;
        }
    }

    // 2. Search un-opened module definitions in the project
    if (m_projectModel) {
        for (ModuleDefinition* modDef : m_projectModel->modules()) {
            if (modDef && modDef->graph() && modDef->graph()->nodes().contains(targetNode)) {
                openModuleEditor(modDef);
                QWidget* w = m_tabWidget->currentWidget();
                NodeGraphicsView* view = qobject_cast<NodeGraphicsView*>(w);
                if (!view && w) view = w->findChild<NodeGraphicsView*>();
                if (view && targetNode->scene()) {
                    targetNode->scene()->clearSelection();
                    targetNode->setSelected(true);
                    view->centerOn(targetNode);
                    m_propertiesPanel->setNode(targetNode);
                }
                if (m_statusLabel) {
                    m_statusLabel->setText(QString("Opened module '%1' and navigated to tag '%2'").arg(modDef->moduleName(), targetNode->title()));
                }
                return;
            }
        }
    }
}

void LogicElementsIDE::setOverlayMode(OverlayMode mode)
{
    if (m_overlayModeController) {
        m_overlayModeController->setOverlayMode(mode);
    }
}

void LogicElementsIDE::setEventRecorderLevel(int level)
{
    if (m_overlayModeController) {
        m_overlayModeController->setEventRecorderLevel(level);
    }
}

void LogicElementsIDE::onEventRecLevelComboChanged(int index)
{
    if (m_overlayModeController) {
        m_overlayModeController->onEventRecLevelComboChanged(index);
    }
}

void LogicElementsIDE::onOverlayModeComboChanged(int index)
{
    if (m_overlayModeController) {
        m_overlayModeController->onOverlayModeComboChanged(index);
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
