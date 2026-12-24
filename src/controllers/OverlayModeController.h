#pragma once

#include <QtCore/QObject>
#include "../canvas/OverlayMode.h"

class LogicElementsIDE;

/**
 * @brief Controller that manages IDE overlay modes (Normal, SER, Event Recorder Level 1-3),
 * toolbar combos, action states, and canvas scene layer synchronization.
 */
class OverlayModeController : public QObject
{
    Q_OBJECT

public:
    explicit OverlayModeController(LogicElementsIDE* ui, QObject* parent = nullptr);
    ~OverlayModeController() override = default;

    OverlayMode currentOverlayMode() const { return m_currentOverlayMode; }
    int currentEventRecLevel() const { return m_currentEventRecLevel; }

    void setOverlayMode(OverlayMode mode);
    void setEventRecorderLevel(int level);

    void onOverlayModeComboChanged(int index);
    void onEventRecLevelComboChanged(int index);

signals:
    void overlayModeChanged(OverlayMode mode);
    void eventRecorderLevelChanged(int level);

private:
    LogicElementsIDE* m_ui = nullptr;
    OverlayMode m_currentOverlayMode = OverlayMode::Normal;
    int m_currentEventRecLevel = 1;
};
