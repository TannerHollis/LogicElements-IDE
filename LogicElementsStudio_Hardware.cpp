#include "stdafx.h"
#include "LogicElementsStudio.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/HardwareController.h"

void LogicElementsStudio::compileCircuit()
{
    if (m_compilationController) {
        CompileResult res = m_compilationController->compileCircuit();
        m_latestBinary = m_compilationController->latestBinary();
        m_latestCHeader = m_compilationController->latestCHeader();
    }
}

void LogicElementsStudio::uploadCircuit()
{
    if (m_hardwareController) {
        m_hardwareController->uploadCircuit();
    }
}

void LogicElementsStudio::onRefreshPortsClicked()
{
    if (m_hardwareController) {
        m_hardwareController->refreshPorts();
    }
}

void LogicElementsStudio::onConnectClicked()
{
    if (m_hardwareController) {
        m_hardwareController->connectOrDisconnect();
    }
}

void LogicElementsStudio::onQueryBoardClicked()
{
    if (m_hardwareController) {
        m_hardwareController->queryBoard();
    }
}

void LogicElementsStudio::onRunClicked()
{
    if (m_hardwareController) {
        m_hardwareController->runPLC();
    }
}

void LogicElementsStudio::onStopClicked()
{
    if (m_hardwareController) {
        m_hardwareController->stopPLC();
    }
}

void LogicElementsStudio::onResetClicked()
{
    if (m_hardwareController) {
        m_hardwareController->resetPLC();
    }
}

void LogicElementsStudio::onToggleLiveMonitoring(bool checked)
{
    if (m_hardwareController) {
        m_hardwareController->toggleLiveMonitoring(checked);
    }
}

void LogicElementsStudio::onSendTerminalCommand()
{
    if (m_hardwareController) {
        m_hardwareController->sendTerminalCommand();
    }
}

void LogicElementsStudio::runSilSimulation()
{
    if (m_hardwareController) {
        m_hardwareController->runSilSimulation();
    }
}

void LogicElementsStudio::onCommsConnected(const QString& port)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsConnected(port);
    }
}

void LogicElementsStudio::onCommsDisconnected()
{
    if (m_hardwareController) {
        m_hardwareController->onCommsDisconnected();
    }
}

void LogicElementsStudio::onCommsError(const QString& error)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsError(error);
    }
}

void LogicElementsStudio::onCapsReceived(const BoardProfile& profile)
{
    if (m_hardwareController) {
        m_hardwareController->onCapsReceived(profile);
    }
}

void LogicElementsStudio::onUploadProgress(int percent, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadProgress(percent, message);
    }
}

void LogicElementsStudio::onUploadFinished(bool success, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadFinished(success, message);
    }
}

void LogicElementsStudio::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_hardwareController) {
        m_hardwareController->setCurrentScene(m_currentScene);
        m_hardwareController->onProcessImageUpdated(din, dout, boolRegs);
    }
}

void LogicElementsStudio::onCliOutputReceived(const QString& text)
{
    if (m_hardwareController) {
        m_hardwareController->onCliOutputReceived(text);
    }
}

