#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>
#include "DockLayoutManager.h"
#include "../boards/BoardChange.h"
#include "../boards/BoardProfile.h"

class BoardComms;
class CompilationController;
class HardwareController;
class ProjectModel;
class ProjectSettingsDialog;
class QWidget;
class SheetController;
struct CustomNodeDefinition;

/** The board that the project is for: changes it, says what that means for the circuit, and has its custom elements */
class BoardController : public QObject
{
    Q_OBJECT

public:
    BoardController(QWidget* window, ProjectModel* project, const IdePanels& panels, SheetController* sheets, BoardComms* comms,
                    CompilationController* compilation, HardwareController* hardware, QObject* parent = nullptr);

    /** Project Settings, which is where the user changes the board. proposed is chosen in it, and kind says where it comes from */
    void changeBoard(const BoardProfile* proposed = nullptr, const QString& kind = QString());
    /** Makes this the board of the project, everywhere: the panels, the palette, the names of the pins and the custom elements.
        Without asking: changeBoard is the way for the user. */
    void useBoard(BoardProfile board);
    /** Undo can bring back a project with another board, or with other names of the pins */
    void useBoardOfProject();
    /** What changing to this board means for the circuit */
    BoardChange reviewBoardChange(const BoardProfile& to);
    /** Open while the board is being changed, for tests */
    ProjectSettingsDialog* changeBoardDialog() const { return m_changeBoardDialog; }

    void syncCustomNodes(const BoardProfile& board);
    void importCustomNodes();
    void exportCustomNodes();

signals:
    /** Project Settings can also give the project another name */
    void projectRenamed();

private:
    bool runDialog(ProjectSettingsDialog& dlg);
    void takeSettings(const ProjectSettingsDialog& dlg);
    void announceChange(const BoardProfile& from, const BoardProfile& to, const BoardChange& change);
    QStringList newCompileProblems(const BoardProfile& from, const BoardProfile& to);
    void synchronizeAllNodeAliases(const BoardProfile& board);
    void repaintSheets();
    void onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes);

    QWidget* m_window;
    ProjectModel* m_projectModel;
    IdePanels m_panels;
    SheetController* m_sheets;
    BoardComms* m_comms;
    CompilationController* m_compilation;
    HardwareController* m_hardware;
    ProjectSettingsDialog* m_changeBoardDialog = nullptr;
};
