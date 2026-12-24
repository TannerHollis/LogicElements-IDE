#pragma once

#include <QtCore/QObject>

struct IdeActions;
class IdeWindow;
class QAction;
class QComboBox;
class QLabel;
class QPushButton;
class QToolBar;

/**
 * @brief Makes the toolbars and the status bar of the main window, and owns what is only there:
 * the actions of the menus are shown again, the rest is offered to whoever does the work.
 */
class ToolBarManager : public QObject
{
    Q_OBJECT

public:
    ToolBarManager(IdeWindow* window, const IdeActions& actions, QObject* parent = nullptr);
    ~ToolBarManager() override = default;

    QComboBox* layerCombo() const { return m_layerCombo; }
    QAction* docsAction() const { return m_docsAction; }

    /** Says how the board on the cable is, and opens Connect & Upload */
    QPushButton* boardButton() const { return m_boardButton; }
    QPushButton* compileButton() const { return m_compileButton; }
    QAction* monitorAction() const { return m_monitorAction; }
    QPushButton* serButton() const { return m_serButton; }
    QPushButton* eventsButton() const { return m_eventsButton; }

    /** What the IDE did last */
    QLabel* statusLabel() const { return m_statusLabel; }
    /** The board of the project, and what is on the cable */
    QLabel* boardStatusLabel() const { return m_boardStatusLabel; }

private:
    void setupMainToolBar(const IdeActions& actions);
    void addLayerCombo(QToolBar* toolBar);
    void setupAlignToolBar(const IdeActions& actions);
    void setupHardwareToolBar();
    void setupStatusBar();

    IdeWindow* m_window;
    QComboBox* m_layerCombo = nullptr;
    QAction* m_docsAction = nullptr;
    QPushButton* m_boardButton = nullptr;
    QPushButton* m_compileButton = nullptr;
    QAction* m_monitorAction = nullptr;
    QPushButton* m_serButton = nullptr;
    QPushButton* m_eventsButton = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_boardStatusLabel = nullptr;
};
