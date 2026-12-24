#pragma once

#include "IdeActions.h"
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtGui/QKeySequence>

class IdeWindow;
class QActionGroup;
class QMenu;

/**
 * @brief Makes the actions of the main window and fills its menu bar with them.
 * It doesn't know what they do: whoever does the work connects to them.
 */
class MenuActionManager : public QObject
{
    Q_OBJECT

public:
    explicit MenuActionManager(IdeWindow* window, QObject* parent = nullptr);
    ~MenuActionManager() override = default;

    const IdeActions& actions() const { return m_actions; }
    QMenu* recentProjectsMenu() const { return m_recentProjectsMenu; }
    QMenu* viewMenu() const { return m_viewMenu; }
    QMenu* panelsMenu() const { return m_panelsMenu; }

    /** Undo and Redo say what they would undo, and are off while there is nothing: if it is empty */
    void nameUndoAndRedo(const QString& undo, const QString& redo);

private:
    void setupFileMenu();
    void setupEditMenu();
    void setupViewMenu();
    void setupMicrocontrollerMenu();
    void setupHelpMenu();

    void createAlignActions();
    void createGridActions();
    void createLayerActions();
    void createViewerActions();
    void createPanelActions();
    void fillGridStyleMenu(QMenu* menu);
    void fillPanelsMenu();
    void fillLayerMenu(QMenu* menu);

    QAction* add(const QString& text, const QString& toolTip = QString(), const QKeySequence& shortcut = QKeySequence(), const QString& icon = QString());
    QAction* addCheckable(const QString& text, QActionGroup* group = nullptr);

    IdeWindow* m_window;
    IdeActions m_actions;
    QMenu* m_recentProjectsMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_panelsMenu = nullptr;
};
