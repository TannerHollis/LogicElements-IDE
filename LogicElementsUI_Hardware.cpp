#include "stdafx.h"
#include "LogicElementsUI.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/HardwareController.h"

void LogicElementsUI::compileCircuit()
{
    if (m_compilationController) {
        CompileResult res = m_compilationController->compileCircuit();
        m_latestBinary = m_compilationController->latestBinary();
        m_latestCHeader = m_compilationController->latestCHeader();
    }
}

void LogicElementsUI::uploadCircuit()
{
    if (m_hardwareController) {
        m_hardwareController->uploadCircuit();
    }
}

void LogicElementsUI::onRefreshPortsClicked()
{
    if (m_hardwareController) {
        m_hardwareController->refreshPorts();
    }
}

void LogicElementsUI::onConnectClicked()
{
    if (m_hardwareController) {
        m_hardwareController->connectOrDisconnect();
    }
}

void LogicElementsUI::onQueryBoardClicked()
{
    if (m_hardwareController) {
        m_hardwareController->queryBoard();
    }
}

void LogicElementsUI::onRunClicked()
{
    if (m_hardwareController) {
        m_hardwareController->runPLC();
    }
}

void LogicElementsUI::onStopClicked()
{
    if (m_hardwareController) {
        m_hardwareController->stopPLC();
    }
}

void LogicElementsUI::onResetClicked()
{
    if (m_hardwareController) {
        m_hardwareController->resetPLC();
    }
}

void LogicElementsUI::onToggleLiveMonitoring(bool checked)
{
    if (m_hardwareController) {
        m_hardwareController->toggleLiveMonitoring(checked);
    }
}

void LogicElementsUI::onSendTerminalCommand()
{
    if (m_hardwareController) {
        m_hardwareController->sendTerminalCommand();
    }
}

void LogicElementsUI::runSilSimulation()
{
    if (m_hardwareController) {
        m_hardwareController->runSilSimulation();
    }
}

void LogicElementsUI::onCommsConnected(const QString& port)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsConnected(port);
    }
}

void LogicElementsUI::onCommsDisconnected()
{
    if (m_hardwareController) {
        m_hardwareController->onCommsDisconnected();
    }
}

void LogicElementsUI::onCommsError(const QString& error)
{
    if (m_hardwareController) {
        m_hardwareController->onCommsError(error);
    }
}

void LogicElementsUI::onCapsReceived(const BoardProfile& profile)
{
    if (m_hardwareController) {
        m_hardwareController->onCapsReceived(profile);
    }
}

void LogicElementsUI::onUploadProgress(int percent, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadProgress(percent, message);
    }
}

void LogicElementsUI::onUploadFinished(bool success, const QString& message)
{
    if (m_hardwareController) {
        m_hardwareController->onUploadFinished(success, message);
    }
}

void LogicElementsUI::onProcessImageUpdated(const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs)
{
    if (m_hardwareController) {
        m_hardwareController->setCurrentScene(m_currentScene);
        m_hardwareController->onProcessImageUpdated(din, dout, boolRegs);
    }
}

void LogicElementsUI::onCliOutputReceived(const QString& text)
{
    if (m_hardwareController) {
        m_hardwareController->onCliOutputReceived(text);
    }
}

