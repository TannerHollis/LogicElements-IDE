#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/HardwareController.h"

void LogicElementsIDE::compileCircuit()
{
    if (m_compilationController) {
        CompileResult res = m_compilationController->compileCircuit();
        m_latestBinary = m_compilationController->latestBinary();
        m_latestCHeader = m_compilationController->latestCHeader();
    }
}

void LogicElementsIDE::uploadCircuit()
{
    if (m_hardwareController) {
        m_hardwareController->uploadCircuit();
    }
}

void LogicElementsIDE::onRefreshPortsClicked()
{
    if (m_hardwareController) {
        m_hardwareController->refreshPorts();
    }
}

void LogicElementsIDE::onConnectClicked()
{
    if (m_hardwareController) {
        m_hardwareController->connectOrDisconnect();
    }
}

void LogicElementsIDE::onQueryBoardClicked()
{
    if (m_hardwareController) {
        m_hardwareController->queryBoard();
    }
}

void LogicElementsIDE::onRunClicked()
{
    if (m_hardwareController) {
        m_hardwareController->runPLC();
    }
}

void LogicElementsIDE::onStopClicked()
{
    if (m_hardwareController) {
        m_hardwareController->stopPLC();
    }
}

void LogicElementsIDE::onResetClicked()
{
    if (m_hardwareController) {
        m_hardwareController->resetPLC();
    }
}

void LogicElementsIDE::onToggleLiveMonitoring(bool checked)
{
    if (m_hardwareController) {
        m_hardwareController->toggleLiveMonitoring(checked);
    }
}

void LogicElementsIDE::onSendTerminalCommand()
{
    if (m_hardwareController) {
        m_hardwareController->sendTerminalCommand();
    }
}

void LogicElementsIDE::runSilSimulation()
{
    if (m_hardwareController) {
        m_hardwareController->runSilSimulation();
    }
}

void LogicElementsIDE::onCommsConnected(const QString& port)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsConnected(port);
    }
}

void LogicElementsIDE::onCommsDisconnected()
{
    if (m_hardwareController) {
        m_hardwareController->onCommsDisconnected();
    }
}

void LogicElementsIDE::onCommsError(const QString& error)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsError(error);
    }
}

void LogicElementsIDE::onCapsReceived(const BoardProfile& profile)
{
    if (m_hardwareController) {
        m_hardwareController->onCapsReceived(profile);
    }
}

void LogicElementsIDE::onUploadProgress(int percent, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadProgress(percent, message);
    }
}

void LogicElementsIDE::onUploadFinished(bool success, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadFinished(success, message);
    }
}

void LogicElementsIDE::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_hardwareController) {
        m_hardwareController->setCurrentScene(m_currentScene);
        m_hardwareController->onProcessImageUpdated(din, dout, boolRegs);
    }
}

void LogicElementsIDE::onCliOutputReceived(const QString& text)
{
    if (m_hardwareController) {
        m_hardwareController->onCliOutputReceived(text);
    }
}

