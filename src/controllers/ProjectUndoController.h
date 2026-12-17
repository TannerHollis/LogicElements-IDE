#pragma once

#include <QtCore/QObject>
#include <QtCore/QJsonObject>

class QUndoStack;
class LogicElementsStudio;

/**
 * @brief Controller that manages project-level undo/redo snapshots,
 * state change recording, and undo stack integration.
 */
class ProjectUndoController : public QObject
{
    Q_OBJECT

public:
    explicit ProjectUndoController(LogicElementsStudio* ui, QObject* parent = nullptr);
    ~ProjectUndoController() override = default;

    QUndoStack* undoStack() const { return m_undoStack; }

    QJsonObject captureProjectSnapshot();
    void restoreProjectSnapshot(const QJsonObject& snapshot);

    void recordUndoPreState();
    void commitUndoPostState(const QString& actionName);

    void undo();
    void redo();
    void reset();

    bool isRestoringUndo() const { return m_isRestoringUndo; }
    void setUndoLimit(int limit);

private:
    LogicElementsStudio* m_ui = nullptr;
    QUndoStack* m_undoStack = nullptr;
    QJsonObject m_pendingUndoPreState;
    bool m_isRestoringUndo = false;
};
