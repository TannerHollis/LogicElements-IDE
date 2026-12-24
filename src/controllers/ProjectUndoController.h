#pragma once

#include "../history/ProjectHistory.h"
#include <QtCore/QJsonObject>
#include <QtCore/QObject>

class JsonSerializer;
class NodeGraphicsScene;
class ProjectModel;
class PropertiesPanel;
class SheetController;

/**
 * @brief Undo and redo: writes what is done into the history of the project, and brings its states back.
 */
class ProjectUndoController : public QObject
{
    Q_OBJECT

public:
    ProjectUndoController(ProjectModel* project, JsonSerializer* serializer, SheetController* sheets, PropertiesPanel* properties, QObject* parent = nullptr);

    /** For a new canvas: what is changed on it can be undone */
    void attach(NodeGraphicsScene* scene);

    const ProjectHistory& history() const { return m_history; }
    bool canUndo() const { return m_history.index() > 0; }
    bool canRedo() const { return m_history.index() < m_history.steps().size(); }
    /** What they would undo or redo. Empty if there is nothing */
    QString undoText() const;
    QString redoText() const;

    /** The open project as JSON, without what isn't the user's work */
    QJsonObject captureState();

    void recordUndoPreState();
    void commitUndoPostState(const QString& actionName);
    /** Changes that nobody announced, such as those in the inspector and the variables, become a step of their own */
    void recordOtherChanges();

    void undo();
    void redo();
    /** Brings a state back. That can be undone too, and nothing after it is gone until the next change */
    void goTo(const HistoryPlace& place);

    /** The history of a project that has none yet */
    void reset();
    /** The history in a project file that is open now. Without one, or if it can't be read, it starts here */
    void open(const QJsonObject& file);
    /** The history to write with this project, which can have changes that no step has yet */
    ProjectHistory historyFor(const QJsonObject& project) const;
    /** The project was saved with this history */
    void saved(const ProjectHistory& history);
    void setNote(int mark, const QString& note);

signals:
    /** The project is another one now, with new sheets and elements */
    void restored();
    void historyChanged();
    /** The history of a file can't be used, and why */
    void historyLost(const QString& why);

private:
    HistoryStep stepNow(const QString& action) const;
    void moveTo(const HistoryPlace& place);
    void lose(const QString& why);
    void show(const QJsonObject& state, const QString& sheet);
    void openRestoredSheets(const QString& front);

    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    SheetController* m_sheets;
    PropertiesPanel* m_properties;
    ProjectHistory m_history;
    bool m_isRecording = false; ///< Between recordUndoPreState() and commitUndoPostState()
    bool m_isRestoring = false;
};
