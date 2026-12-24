#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QString>
#include "DockLayoutManager.h"
#include "../compiler/CircuitCompiler.h"

class CompilationController;
class JsonSerializer;
class ProjectModel;
class QDockWidget;
class QLabel;
class QWidget;
class SheetController;

/** Writes the circuit and the compiled program to files, and reads a compiled program. Without a path it asks for one */
class ExportController : public QObject
{
    Q_OBJECT

public:
    explicit ExportController(QWidget* window = nullptr, ProjectModel* project = nullptr, JsonSerializer* serializer = nullptr, const IdePanels& panels = {},
                              SheetController* sheets = nullptr, CompilationController* compilation = nullptr,
                              QDockWidget* disasmDock = nullptr, QLabel* statusLabel = nullptr, QObject* parent = nullptr);

    bool exportConfiguration(const QString& targetPath = QString());
    /** Compiles first if there is no program */
    bool exportCHeader(const QString& targetPath = QString());
    bool exportDisassembly(const QString& targetPath = QString());
    /** The program becomes the compiled one, and shows its disassembly. Empty if the file has no valid program */
    QByteArray importBinaryProgram(const QString& filePath = QString());

private:
    QString askWhere(const QString& targetPath, const QString& title, const QString& name, const QString& filter);
    bool writeText(const QString& fileName, const QString& text, const QString& what);
    void showProgram(const QString& fileName, const QByteArray& program, const le_header_t& header, const ProgramMemory& memory);
    void logInfo(const QString& message) const;
    void logError(const QString& message) const;

    QWidget* m_window;
    ProjectModel* m_projectModel;
    JsonSerializer* m_serializer;
    IdePanels m_panels;
    SheetController* m_sheets;
    CompilationController* m_compilation;
    QDockWidget* m_disasmDock;
    QLabel* m_statusLabel;
};
