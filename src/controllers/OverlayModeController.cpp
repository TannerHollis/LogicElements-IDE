#include "stdafx.h"
#include "OverlayModeController.h"
#include "../../LogicElementsIDE.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../panels/NodePalettePanel.h"
#include "../canvas/OverlayMode.h"
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtGui/QAction>
#include <QtCore/QSignalBlocker>

OverlayModeController::OverlayModeController(LogicElementsIDE* ui, QObject* parent)
    : QObject(parent ? parent : ui)
    , m_ui(ui)
    , m_currentOverlayMode(OverlayMode::Normal)
    , m_currentEventRecLevel(1)
{
}

void OverlayModeController::setOverlayMode(OverlayMode mode)
{
    m_currentOverlayMode = mode;
    if (m_ui) {
        m_ui->m_currentOverlayMode = mode;
    }

    // Synchronize toolbar combo without emitting signals
    if (m_ui && m_ui->m_layerModeCombo) {
        QSignalBlocker blocker(m_ui->m_layerModeCombo);
        int idx = m_ui->m_layerModeCombo->findData(static_cast<int>(mode));
        if (idx >= 0) {
            m_ui->m_layerModeCombo->setCurrentIndex(idx);
        }
    }

    // Synchronize View menu actions
    if (m_ui) {
        if (mode == OverlayMode::Normal && m_ui->m_layerNormalAction) {
            m_ui->m_layerNormalAction->setChecked(true);
        } else if (mode == OverlayMode::SER && m_ui->m_layerSerAction) {
            m_ui->m_layerSerAction->setChecked(true);
        } else if (mode == OverlayMode::EventRecorderLevel1 && m_ui->m_layerEventRec1Action) {
            m_ui->m_layerEventRec1Action->setChecked(true);
        } else if (mode == OverlayMode::EventRecorderLevel2 && m_ui->m_layerEventRec2Action) {
            m_ui->m_layerEventRec2Action->setChecked(true);
        } else if (mode == OverlayMode::EventRecorderLevel3 && m_ui->m_layerEventRec3Action) {
            m_ui->m_layerEventRec3Action->setChecked(true);
        }
    }

    // Disable editing actions and palette in overlay modes
    bool isNormal = (mode == OverlayMode::Normal);
    if (m_ui) {
        if (m_ui->m_nodePalettePanel) {
            m_ui->m_nodePalettePanel->setEnabled(isNormal);
        }
        if (m_ui->m_undoAction) {
            m_ui->m_undoAction->setEnabled(isNormal);
        }
        if (m_ui->m_redoAction) {
            m_ui->m_redoAction->setEnabled(isNormal);
        }

        // Apply overlay mode across all scenes in tabs (regular sheets and module editor tabs)
        for (auto* view : m_ui->allGraphicsViews()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
                sc->setOverlayMode(mode);
            }
        }
        if (m_ui->m_currentScene && m_ui->m_currentScene->overlayMode() != mode) {
            m_ui->m_currentScene->setOverlayMode(mode);
        }

        // Update status bar
        QString modeDesc = "Normal View";
        if (mode == OverlayMode::SER) {
            modeDesc = "SER Overlay Active (Click boolean registers to cycle Rising -> Falling -> Both -> Off; circuit editing disabled)";
        } else if (mode == OverlayMode::EventRecorderLevel1) {
            modeDesc = "Event Recorder Level 1 Active (Click registers to toggle Level 1 recording; circuit editing disabled)";
        } else if (mode == OverlayMode::EventRecorderLevel2) {
            modeDesc = "Event Recorder Level 2 Active (Click registers to toggle Level 2 recording; circuit editing disabled)";
        } else if (mode == OverlayMode::EventRecorderLevel3) {
            modeDesc = "Event Recorder Level 3 Active (Click registers to toggle Level 3 recording; circuit editing disabled)";
        }

        if (m_ui->m_statusLabel) {
            m_ui->m_statusLabel->setText(QString("Layer: %1").arg(modeDesc));
        }
    }

    emit overlayModeChanged(mode);
}

void OverlayModeController::setEventRecorderLevel(int level)
{
    if (level < 1) level = 1;
    if (level > 3) level = 3;
    m_currentEventRecLevel = level;
    if (m_ui) {
        m_ui->m_currentEventRecLevel = level;
    }

    if (m_ui && m_ui->m_eventRecLevelCombo) {
        QSignalBlocker blocker(m_ui->m_eventRecLevelCombo);
        int idx = m_ui->m_eventRecLevelCombo->findData(level);
        if (idx >= 0) {
            m_ui->m_eventRecLevelCombo->setCurrentIndex(idx);
        }
    }

    if (m_ui) {
        for (auto* view : m_ui->allGraphicsViews()) {
            if (auto* sc = qobject_cast<NodeGraphicsScene*>(view->scene())) {
                sc->setEventRecorderLevel(level);
            }
        }
        if (m_ui->m_currentScene) {
            m_ui->m_currentScene->setEventRecorderLevel(level);
        }

        if (m_currentOverlayMode == OverlayMode::EventRecorder && m_ui->m_statusLabel) {
            m_ui->m_statusLabel->setText(QString("Layer: Event Recorder Overlay Active (Level %1 - Click registers to toggle)").arg(m_currentEventRecLevel));
        }
    }

    emit eventRecorderLevelChanged(level);
}

void OverlayModeController::onOverlayModeComboChanged(int index)
{
    if (index < 0 || !m_ui || !m_ui->m_layerModeCombo) return;
    OverlayMode mode = static_cast<OverlayMode>(m_ui->m_layerModeCombo->itemData(index).toInt());
    setOverlayMode(mode);
}

void OverlayModeController::onEventRecLevelComboChanged(int index)
{
    if (index < 0 || !m_ui || !m_ui->m_eventRecLevelCombo) return;
    int lvl = m_ui->m_eventRecLevelCombo->itemData(index).toInt();
    setEventRecorderLevel(lvl);
}
