#pragma once

#include <QtCore/QObject>

class LogicElementsStudio;

/**
 * @brief Controller that manages the creation, configuration, and state synchronization
 * of standard, alignment, and microcontroller hardware toolbars, as well as the status bar.
 */
class ToolBarManager : public QObject
{
    Q_OBJECT

public:
    explicit ToolBarManager(LogicElementsStudio* ui, QObject* parent = nullptr);
    ~ToolBarManager() override = default;

    void setupToolBar();
    void setupHardwareToolBar();
    void updateHardwareToolbarState(bool connected);
    void setupStatusBar();

private:
    LogicElementsStudio* m_ui = nullptr;
};
