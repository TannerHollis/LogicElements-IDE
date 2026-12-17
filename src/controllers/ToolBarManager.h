#pragma once

#include <QtCore/QObject>

class LogicElementsIDE;

/**
 * @brief Controller that manages the creation, configuration, and state synchronization
 * of standard, alignment, and microcontroller hardware toolbars, as well as the status bar.
 */
class ToolBarManager : public QObject
{
    Q_OBJECT

public:
    explicit ToolBarManager(LogicElementsIDE* ui, QObject* parent = nullptr);
    ~ToolBarManager() override = default;

    void setupToolBar();
    void setupHardwareToolBar();
    void updateHardwareToolbarState(bool connected);
    void setupStatusBar();

private:
    LogicElementsIDE* m_ui = nullptr;
};
