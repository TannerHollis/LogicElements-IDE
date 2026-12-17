#pragma once

#include <QtCore/QObject>

class LogicElementsStudio;

/**
 * @brief Controller that manages menu creation, actions setup, shortcuts,
 * and menu bar population for the LogicElements CAD IDE.
 */
class MenuActionManager : public QObject
{
    Q_OBJECT

public:
    explicit MenuActionManager(LogicElementsStudio* ui, QObject* parent = nullptr);
    ~MenuActionManager() override = default;

    void createActions();
    void setupFileMenuActions();
    void setupEditMenuActions();
    void setupViewMenuActions();
    void setupMicrocontrollerMenuActions();
    void setupHelpMenuActions();

private:
    LogicElementsStudio* m_ui = nullptr;
};
