#include "stdafx.h"
#include "ExportController.h"
#include "../models/ProjectModel.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../panels/ConsolePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../viewers/InteractiveDisassemblyViewer.h"
#include "../compiler/CircuitCompiler.h"
#include "../Common.h"
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLabel>
#include <QtCore/QFile>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>

ExportController::ExportController(QWidget* parentWidget, QObject* parent)
    : QObject(parent ? parent : parentWidget)
    , m_parentWidget(parentWidget)
{
}

void ExportController::setContext(ProjectModel* projectModel,
                                  BoardPanel* boardPanel,
                                  ConsolePanel* consolePanel,
                                  JsonSerializer* serializer,
                                  InteractiveDisassemblyViewer* disasmViewer,
                                  QDockWidget* disasmDock,
                                  QLabel* statusLabel)
{
    m_projectModel = projectModel;
    m_boardPanel = boardPanel;
    m_consolePanel = consolePanel;
    m_serializer = serializer;
    m_disasmViewer = disasmViewer;
    m_disasmDock = disasmDock;
    m_statusLabel = statusLabel;
}

bool ExportController::exportConfiguration(const QString& targetPath)
{
    if (!m_projectModel || !m_serializer || !m_boardPanel) return false;

    QString fileName = targetPath;
    if (fileName.isEmpty()) {
        QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath("circuit.json");
        fileName = QFileDialog::getSaveFileName(m_parentWidget, "Export LogicElements Circuit JSON", initialPath, "JSON (*.json)");
    }
    if (fileName.isEmpty()) return false;

    AppSettings::setLastSaveLocation(fileName);
    if (m_serializer->exportLogicElementsJson(m_projectModel, m_boardPanel->currentProfile(), fileName)) {
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Successfully exported circuit JSON: %1").arg(fileName));
        }
        emit exportSucceeded(fileName);
        return true;
    } else {
        if (m_consolePanel) {
            m_consolePanel->logError("Failed to export circuit JSON.");
        }
        return false;
    }
}

bool ExportController::exportCHeader(const QString& cHeaderSource, const QString& targetPath)
{
    if (cHeaderSource.isEmpty()) return false;

    QString fileName = targetPath;
    if (fileName.isEmpty()) {
        QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath("le_program.h");
        fileName = QFileDialog::getSaveFileName(m_parentWidget, "Export C Embedded Header", initialPath, "C Headers (*.h)");
    }
    if (fileName.isEmpty()) return false;

    AppSettings::setLastSaveLocation(fileName);
    QFile f(fileName);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(cHeaderSource.toUtf8());
        f.close();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Exported C embedded program header: %1").arg(fileName));
        }
        emit exportSucceeded(fileName);
        return true;
    }
    return false;
}

bool ExportController::exportDisassembly(const QString& disasmContent, const QString& targetPath)
{
    if (disasmContent.isEmpty()) return false;

    QString fileName = targetPath;
    if (fileName.isEmpty()) {
        QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath("disassembly.txt");
        fileName = QFileDialog::getSaveFileName(m_parentWidget, "Export Disassembly Listing", initialPath, "Text Files (*.txt)");
    }
    if (fileName.isEmpty()) return false;

    AppSettings::setLastSaveLocation(fileName);
    QFile f(fileName);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(disasmContent.toUtf8());
        f.close();
        if (m_consolePanel) {
            m_consolePanel->logInfo(QString("Exported disassembly listing: %1").arg(fileName));
        }
        emit exportSucceeded(fileName);
        return true;
    }
    return false;
}

QByteArray ExportController::importBinaryProgram(const QString& filePath)
{
    QString selectedPath = filePath;
    if (selectedPath.isEmpty()) {
        QString initialDir = AppSettings::lastOpenLocation();
        selectedPath = QFileDialog::getOpenFileName(m_parentWidget, "Import Compiled LogicElements Binary (.lebin)", initialDir, "LogicElements Binary (*.lebin);;All Files (*.*)");
    }
    if (selectedPath.isEmpty()) return QByteArray();
    AppSettings::setLastOpenLocation(selectedPath);

    QFile file(selectedPath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Failed to open binary file: %1").arg(selectedPath));
        }
        QMessageBox::warning(m_parentWidget, "Import Failed", QString("Could not open binary file:\n%1").arg(selectedPath));
        return QByteArray();
    }

    QByteArray data = file.readAll();
    file.close();

    if (data.size() < static_cast<int>(sizeof(LogicElements::BinaryHeader))) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Invalid binary file: size (%1 bytes) is smaller than header (%2 bytes)")
                                     .arg(data.size()).arg(sizeof(LogicElements::BinaryHeader)));
        }
        QMessageBox::warning(m_parentWidget, "Invalid Binary", "File is smaller than LogicElements binary header.");
        return QByteArray();
    }

    const auto* hdr = reinterpret_cast<const LogicElements::BinaryHeader*>(data.constData());
    if (hdr->magic != LogicElements::BIN_MAGIC) {
        if (m_consolePanel) {
            m_consolePanel->logError(QString("Invalid binary magic: 0x%1 (expected 0x%2)")
                                     .arg(hdr->magic, 8, 16, QChar('0'))
                                     .arg(LogicElements::BIN_MAGIC, 8, 16, QChar('0')));
        }
        QMessageBox::warning(m_parentWidget, "Invalid Binary", "File does not contain valid LogicElements binary magic (LEB1).");
        return QByteArray();
    }

    // Disassemble program into disassembly viewer
    QString disasm = CircuitCompiler::disassemble(data, hdr->bool_reg_count, hdr->float_reg_count, hdr->int_reg_count);
    if (m_disasmViewer) {
        m_disasmViewer->setPlainText(disasm);
    }
    if (m_disasmDock) {
        m_disasmDock->show();
        m_disasmDock->raise();
    }

    // Update board panel usage bars with accurate metrics from the binary header
    if (m_boardPanel) {
        int dinCount = hdr->digital_in_count;
        int doutCount = hdr->digital_out_count;
        int ainCount = hdr->analog_in_count;
        int boolCount = hdr->bool_reg_count;
        int floatCount = hdr->float_reg_count;
        int intCount = hdr->int_reg_count;
        int cmplxCount = hdr->complex_reg_count;
        int timerCount = 0;
        int counterCount = 0;
        int bytecodeBytes = data.size();

        int regArena = LogicElements::calculateRegisterArenaBytes(dinCount, doutCount, boolCount, floatCount, intCount, cmplxCount, ainCount);
        int totalWorkspace = regArena + hdr->state_img_len;

        m_boardPanel->updateUsage(dinCount, doutCount, boolCount, floatCount, timerCount, counterCount,
                                  bytecodeBytes, false, false, ainCount, intCount, cmplxCount,
                                  totalWorkspace, false, 0, (cmplxCount > 0), 0);
    }

    QString infoMsg = QString("Imported binary program '%1' (%2, %3 instructions, CRC32: 0x%4)")
                      .arg(QFileInfo(selectedPath).fileName())
                      .arg(LogicElements::formatBytes(data.size()))
                      .arg(hdr->instruction_count)
                      .arg(hdr->crc32, 8, 16, QChar('0')).toUpper();

    if (m_consolePanel) {
        m_consolePanel->logInfo(infoMsg);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(infoMsg);
    }

    emit binaryImported(data);
    return data;
}
