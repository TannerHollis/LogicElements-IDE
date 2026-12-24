#include "stdafx.h"
#include "ExportController.h"
#include "CompilationController.h"
#include "SheetController.h"
#include "../boards/BoardPanel.h"
#include "../models/ProjectModel.h"
#include "../panels/ConsolePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../utils/FormatBytes.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "le_binary.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>

ExportController::ExportController(QWidget* window, ProjectModel* project, JsonSerializer* serializer, const IdePanels& panels, SheetController* sheets,
                                   CompilationController* compilation, QDockWidget* disasmDock, QLabel* statusLabel, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_projectModel(project)
    , m_serializer(serializer)
    , m_panels(panels)
    , m_sheets(sheets)
    , m_compilation(compilation)
    , m_disasmDock(disasmDock)
    , m_statusLabel(statusLabel)
{
}

void ExportController::logInfo(const QString& message) const { if (m_panels.console) m_panels.console->logInfo(message); }
void ExportController::logError(const QString& message) const { if (m_panels.console) m_panels.console->logError(message); }

QString ExportController::askWhere(const QString& targetPath, const QString& title, const QString& name, const QString& filter)
{
    const QString fileName = !targetPath.isEmpty() ? targetPath
        : QFileDialog::getSaveFileName(m_window, title, QDir(AppSettings::lastSaveLocation()).filePath(name), filter);
    if (!fileName.isEmpty()) AppSettings::setLastSaveLocation(fileName);
    return fileName;
}

bool ExportController::writeText(const QString& fileName, const QString& text, const QString& what)
{
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    file.write(text.toUtf8());
    logInfo(QString("Exported %1: %2").arg(what, fileName));
    return true;
}

bool ExportController::exportConfiguration(const QString& targetPath)
{
    if (!m_projectModel) return false;
    m_sheets->syncProjectModel();
    const QString fileName = askWhere(targetPath, "Export LogicElements Circuit JSON", "circuit.json", "JSON (*.json)");
    if (fileName.isEmpty()) return false;
    if (!m_serializer->exportLogicElementsJson(m_projectModel, m_panels.board->currentProfile(), fileName)) {
        logError("Failed to export circuit JSON.");
        return false;
    }
    logInfo(QString("Successfully exported circuit JSON: %1").arg(fileName));
    return true;
}

bool ExportController::exportCHeader(const QString& targetPath)
{
    if (!m_compilation) return false;
    if (m_compilation->latestCHeader().isEmpty()) m_compilation->compileCircuit();
    const QString header = m_compilation->latestCHeader();
    if (header.isEmpty()) return false;
    const QString fileName = askWhere(targetPath, "Export C Embedded Header", "le_program.h", "C Headers (*.h)");
    return !fileName.isEmpty() && writeText(fileName, header, "C embedded program header");
}

bool ExportController::exportDisassembly(const QString& targetPath)
{
    if (!m_compilation) return false;
    if (m_compilation->latestBinary().isEmpty()) m_compilation->compileCircuit();
    const QString listing = m_panels.disassembly->toPlainText();
    if (listing.isEmpty()) return false;
    const QString fileName = askWhere(targetPath, "Export Disassembly Listing", "disassembly.txt", "Text Files (*.txt)");
    return !fileName.isEmpty() && writeText(fileName, listing, "disassembly listing");
}

QByteArray ExportController::importBinaryProgram(const QString& filePath)
{
    const QString fileName = !filePath.isEmpty() ? filePath
        : QFileDialog::getOpenFileName(m_window, "Import Compiled LogicElements Binary (.lebin)", AppSettings::lastOpenLocation(),
                                       "LogicElements Binary (*.lebin);;All Files (*.*)");
    if (fileName.isEmpty()) return QByteArray();
    AppSettings::setLastOpenLocation(fileName);

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        logError(QString("Failed to open binary file: %1").arg(fileName));
        QMessageBox::warning(m_window, "Import Failed", QString("Could not open binary file:\n%1").arg(fileName));
        return QByteArray();
    }
    const QByteArray program = file.readAll();

    le_header_t header;
    ProgramMemory memory;
    const le_status_t status = CircuitCompiler::readMemory(program, header, memory);
    if (status != LE_OK) {
        logError(QString("Invalid binary file: validation failed (status code %1)").arg(status));
        QMessageBox::warning(m_window, "Invalid Binary", "File does not contain valid LogicElements binary program.");
        return QByteArray();
    }
    showProgram(fileName, program, header, memory);
    if (m_compilation) m_compilation->setLatestBinary(program);
    return program;
}

void ExportController::showProgram(const QString& fileName, const QByteArray& program, const le_header_t& header, const ProgramMemory& memory)
{
    if (m_panels.disassembly) {
        m_panels.disassembly->setPlainText(CircuitCompiler::disassemble(program, header.bool_reg_count, header.float_reg_count, header.int_reg_count));
    }
    if (m_disasmDock) {
        m_disasmDock->show();
        m_disasmDock->raise();
    }
    if (m_panels.board) { // the header doesn't say how many timers and counters there are
        m_panels.board->updateUsage(header.digital_in_count, header.digital_out_count, header.bool_reg_count, header.float_reg_count, 0, 0,
                                    program.size(), false, false, header.analog_in_count, header.int_reg_count, header.complex_reg_count,
                                    memory.total(), false, 0, header.complex_reg_count > 0, header.analog_out_count);
    }
    const QString message = QString("Imported binary program '%1' (%2, %3 instructions, CRC32: 0x%4)")
                                .arg(QFileInfo(fileName).fileName())
                                .arg(LogicElements::formatBytes(program.size()))
                                .arg(header.instruction_count)
                                .arg(header.crc32, 8, 16, QChar('0')).toUpper();
    logInfo(message);
    if (m_statusLabel) m_statusLabel->setText(message);
}
