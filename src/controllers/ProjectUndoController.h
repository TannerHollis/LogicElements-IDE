#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QObject>

class JsonSerializer;
class NodeGraphicsScene;
class ProjectModel;
class PropertiesPanel;
class QUndoStack;
class SheetController;

/**
 * @brief Undo and redo: keeps the whole project before and after each change, and puts it back.
 */
class ProjectUndoController : public QObject
{
    Q_OBJECT

public:
    ProjectUndoController(ProjectModel* project, JsonSerializer* serializer, SheetController* sheets, PropertiesPanel* properties, QObject* parent = nullptr);

    QUndoStack* undoStack() const { return m_undoStack; }
    /** For a new canvas: what is changed on it can be undone */
    void attach(NodeGraphicsScene* scene);

    QJsonObject captureProjectSnapshot();
    void restoreProjectSnapshot(const QJsonObject& snapshot);

    void recordUndoPreState();
    void commitUndoPostState(const QString& actionName);

    void undo();
    void redo();
    void reset();
    void applyUndoLimit();

signals:
    /** The project is another one now, with new sheets and elements */
    void restored();

private:
    void openRestoredSheets(int activeIndex, const QString& activeName);

    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    SheetController* m_sheets;
    PropertiesPanel* m_properties;
    QUndoStack* m_undoStack;
    QJsonObject m_pendingUndoPreState;
    bool m_isRestoringUndo = false;
};
