#include "stdafx.h"
#include "OverlayModeController.h"
#include "IdeActions.h"
#include "SheetController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../panels/NodePalettePanel.h"
#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>

OverlayModeController::OverlayModeController(SheetController* sheets, const IdeActions& actions, QComboBox* layerCombo,
                                             NodePalettePanel* palette, QLabel* statusLabel, QObject* parent)
    : QObject(parent)
    , m_sheets(sheets)
    , m_actions(actions)
    , m_layerCombo(layerCombo)
    , m_palette(palette)
    , m_statusLabel(statusLabel)
{
    connect(m_layerCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index >= 0) setOverlayMode(static_cast<OverlayMode>(m_layerCombo->itemData(index).toInt()));
    });
}

void OverlayModeController::attach(NodeGraphicsScene* scene)
{
    scene->setOverlayMode(m_currentOverlayMode);
}

void OverlayModeController::setOverlayMode(OverlayMode mode)
{
    m_currentOverlayMode = mode;
    {
        const QSignalBlocker blocker(m_layerCombo);
        const int index = m_layerCombo->findData(static_cast<int>(mode));
        if (index >= 0) m_layerCombo->setCurrentIndex(index);
    }
    checkAction(mode);

    // Only the circuit can be edited
    const bool isNormal = mode == OverlayMode::Normal;
    m_palette->setEnabled(isNormal);
    m_actions.undo->setEnabled(isNormal);
    m_actions.redo->setEnabled(isNormal);

    for (NodeGraphicsScene* scene : m_sheets->scenes()) scene->setOverlayMode(mode);
    m_statusLabel->setText(QString("Layer: %1").arg(describe(mode)));
}

void OverlayModeController::checkAction(OverlayMode mode)
{
    switch (mode) {
    case OverlayMode::Normal: m_actions.layerNormal->setChecked(true); break;
    case OverlayMode::SER: m_actions.layerSer->setChecked(true); break;
    case OverlayMode::EventRecorderLevel1: m_actions.layerEvents1->setChecked(true); break;
    case OverlayMode::EventRecorderLevel2: m_actions.layerEvents2->setChecked(true); break;
    case OverlayMode::EventRecorderLevel3: m_actions.layerEvents3->setChecked(true); break;
    default: break;
    }
}

QString OverlayModeController::describe(OverlayMode mode)
{
    switch (mode) {
    case OverlayMode::SER:
        return "SER Overlay Active (Click boolean registers to cycle Rising -> Falling -> Both -> Off; circuit editing disabled)";
    case OverlayMode::EventRecorderLevel1:
        return "Event Recorder Level 1 Active (Click registers to toggle Level 1 recording; circuit editing disabled)";
    case OverlayMode::EventRecorderLevel2:
        return "Event Recorder Level 2 Active (Click registers to toggle Level 2 recording; circuit editing disabled)";
    case OverlayMode::EventRecorderLevel3:
        return "Event Recorder Level 3 Active (Click registers to toggle Level 3 recording; circuit editing disabled)";
    default:
        return "Normal View";
    }
}

void OverlayModeController::setEventRecorderLevel(int level)
{
    level = qBound(1, level, 3);
    for (NodeGraphicsScene* scene : m_sheets->scenes()) scene->setEventRecorderLevel(level);
    if (m_currentOverlayMode == OverlayMode::EventRecorder) {
        m_statusLabel->setText(QString("Layer: Event Recorder Overlay Active (Level %1 - Click registers to toggle)").arg(level));
    }
}
