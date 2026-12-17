#pragma once

#include <QtCore/QObject>

class LogicElementsStudio;

/**
 * @brief Controller that manages dock widgets creation, panel visibility,
 * action states synchronization, reset layout, and window state / geometry persistence.
 */
class DockLayoutManager : public QObject
{
    Q_OBJECT

public:
    explicit DockLayoutManager(LogicElementsStudio* ui, QObject* parent = nullptr);
    ~DockLayoutManager() override = default;

    void setupDockWidgets();
    void setupPanelsMenu();

    void showPropertiesPanel();
    void showBoardPanel();
    void showVariablePanel();
    void showNodePalette();
    void showConsolePanel();
    void showDisasmPanel();
    void showTerminalPanel();

    void resetDockLayout();
    void updateDockActionStates();

    void saveWindowStateAndGeometry();
    void restoreWindowStateAndGeometry();

private:
    LogicElementsStudio* m_ui = nullptr;
};
