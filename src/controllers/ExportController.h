#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QByteArray>

class QWidget;
class QLabel;
class QDockWidget;
class ProjectModel;
class BoardPanel;
class ConsolePanel;
class JsonSerializer;
class InteractiveDisassemblyViewer;

class ExportController : public QObject
{
    Q_OBJECT

public:
    explicit ExportController(QWidget* parentWidget = nullptr, QObject* parent = nullptr);
    ~ExportController() override = default;

    void setContext(ProjectModel* projectModel,
                    BoardPanel* boardPanel,
                    ConsolePanel* consolePanel,
                    JsonSerializer* serializer,
                    InteractiveDisassemblyViewer* disasmViewer,
                    QDockWidget* disasmDock,
                    QLabel* statusLabel);

    bool exportConfiguration(const QString& targetPath = QString());
    bool exportCHeader(const QString& cHeaderSource, const QString& targetPath = QString());
    bool exportDisassembly(const QString& disasmContent, const QString& targetPath = QString());
    QByteArray importBinaryProgram(const QString& filePath = QString());

signals:
    void exportSucceeded(const QString& filePath);
    void binaryImported(const QByteArray& binaryData);

private:
    QWidget* m_parentWidget = nullptr;
    ProjectModel* m_projectModel = nullptr;
    BoardPanel* m_boardPanel = nullptr;
    ConsolePanel* m_consolePanel = nullptr;
    JsonSerializer* m_serializer = nullptr;
    InteractiveDisassemblyViewer* m_disasmViewer = nullptr;
    QDockWidget* m_disasmDock = nullptr;
    QLabel* m_statusLabel = nullptr;
};
