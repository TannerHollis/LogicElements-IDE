#include "stdafx.h"
#include "ProjectSettingsDialog.h"
#include "settings/GeneralSettingsPage.h"
#include "settings/TargetBoardPage.h"
#include "settings/IoPinPages.h"
#include "settings/MemoryPages.h"
#include "settings/CustomNodesPage.h"
#include "settings/EventRecorderPage.h"
#include "../models/ProjectModel.h"
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QDir>

void ProjectSettingsDialog::populateAllPages()
{
    if (m_targetBoardPage) m_targetBoardPage->updateSpecsPreview(m_profile);
    if (m_digitalInputsPage) m_digitalInputsPage->populateInputsTable(m_profile);
    if (m_digitalOutputsPage) m_digitalOutputsPage->populateOutputsTable(m_profile);
    if (m_analogIoPage) {
        m_analogIoPage->populateAnalogsTable(m_profile);
        m_analogIoPage->populateAnalogOutputsTable(m_profile);
    }
    if (m_registersPage) m_registersPage->populateRegistersTable(m_projectModel);
    if (m_variablesPage) m_variablesPage->populateVariablesTable();
    if (m_tagsPage) m_tagsPage->populateTagsTable(m_projectModel);
    if (m_customNodesPage) m_customNodesPage->populateCustomNodesTable(m_profile);
    if (m_eventRecorderPage) m_eventRecorderPage->populateEventRecorderSettings(m_projectModel, m_profile);
}

void ProjectSettingsDialog::saveAllPages()
{
    if (m_digitalInputsPage) m_digitalInputsPage->saveInputs(m_profile);
    if (m_digitalOutputsPage) m_digitalOutputsPage->saveOutputs(m_profile);
    if (m_analogIoPage) {
        m_analogIoPage->saveAnalogs(m_profile);
        m_analogIoPage->saveAnalogOutputs(m_profile);
    }
    if (m_registersPage) m_registersPage->saveRegisterSettings();
    if (m_variablesPage) m_variablesPage->saveVariableSettings();
    if (m_eventRecorderPage) m_eventRecorderPage->saveEventRecorderSettings(m_projectModel);
    if (m_generalPage) m_generalPage->saveToProject(m_projectModel);
}

void ProjectSettingsDialog::onAddVariableClicked()
{
    if (m_variablesPage) m_variablesPage->onAddVariableClicked();
}

void ProjectSettingsDialog::onRemoveVariableClicked()
{
    if (m_variablesPage) m_variablesPage->onRemoveVariableClicked();
}

void ProjectSettingsDialog::onAddCustomNodeClicked()
{
    if (m_customNodesPage) m_customNodesPage->addCustomNode(m_profile);
}

void ProjectSettingsDialog::onEditCustomNodeClicked()
{
    if (m_customNodesPage) m_customNodesPage->editCustomNode(m_profile);
}

void ProjectSettingsDialog::onRemoveCustomNodeClicked()
{
    if (m_customNodesPage) m_customNodesPage->removeCustomNode(m_profile);
}

void ProjectSettingsDialog::onImportCustomNodesClicked()
{
    if (m_customNodesPage) m_customNodesPage->importCustomNodes(m_profile);
}

void ProjectSettingsDialog::onExportCustomNodesClicked()
{
    if (m_customNodesPage) m_customNodesPage->exportCustomNodes(m_profile);
}

void ProjectSettingsDialog::onBoardComboChanged(int index)
{
    if (index < 0 || !m_targetBoardPage || !m_targetBoardPage->boardCombo()) return;
    QString id = m_targetBoardPage->boardCombo()->itemData(index).toString();

    if (id.startsWith("user:")) {
        QString key = id.mid(5);
        auto configs = BoardProfile::loadUserConfigs();
        if (configs.contains(key)) {
            m_profile = configs[key];
        }
    } else if (id.startsWith("builtin:")) {
        QString key = id.mid(8);
        auto builtins = BoardProfile::builtinProfiles();
        if (builtins.contains(key)) {
            m_profile = builtins[key];
        }
    } else if (id == "stm32") {
        m_profile = BoardProfile::createDefaultSTM32();
    } else if (id == "rp2040") {
        m_profile = BoardProfile::createDefaultRP2040();
    } else if (id == "avr") {
        m_profile = BoardProfile::createDefaultAVR();
    } else if (id == "sim") {
        m_profile = BoardProfile::createDefaultSimulator();
    }

    if (m_projectModel) {
        for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
            if (!it.value().isEmpty()) {
                m_profile.setPinAlias(it.key(), it.value());
            }
        }
        for (auto it = m_projectModel->pinDebounceOverrides().begin(); it != m_projectModel->pinDebounceOverrides().end(); ++it) {
            m_profile.setPinDebounce(it.key(), it.value());
        }
    }

    populateAllPages();
}

void ProjectSettingsDialog::onLoadProfileClicked()
{
    QString initialDir = BoardProfile::userConfigsDirectory();
    QString file = QFileDialog::getOpenFileName(this, "Open Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        BoardProfile p;
        if (p.loadFromFile(file)) {
            m_profile = p;
            if (m_projectModel) {
                for (auto it = m_projectModel->pinAliases().begin(); it != m_projectModel->pinAliases().end(); ++it) {
                    if (!it.value().isEmpty()) {
                        m_profile.setPinAlias(it.key(), it.value());
                    }
                }
            }
            if (m_targetBoardPage && m_targetBoardPage->boardCombo()) {
                int customIdx = m_targetBoardPage->boardCombo()->findData("custom");
                if (customIdx >= 0) m_targetBoardPage->boardCombo()->setCurrentIndex(customIdx);
            }
            populateAllPages();
        } else {
            QMessageBox::warning(this, "Load Error", "Failed to parse board profile .leconfig file.");
        }
    }
}

void ProjectSettingsDialog::onSaveProfileClicked()
{
    if (m_digitalInputsPage) m_digitalInputsPage->saveInputs(m_profile);
    if (m_digitalOutputsPage) m_digitalOutputsPage->saveOutputs(m_profile);
    if (m_analogIoPage) {
        m_analogIoPage->saveAnalogs(m_profile);
        m_analogIoPage->saveAnalogOutputs(m_profile);
    }
    QString initialPath = QDir(BoardProfile::userConfigsDirectory()).filePath(m_profile.name() + ".leconfig");
    QString file = QFileDialog::getSaveFileName(this, "Export Board Configuration", initialPath, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        if (!m_profile.saveToFile(file)) {
            QMessageBox::warning(this, "Export Error", "Failed to write board configuration file.");
        }
    }
}

void ProjectSettingsDialog::onQueryLiveClicked()
{
    emit queryLiveBoardRequested();
    QMessageBox::information(this, "Live Query", "Querying connected microcontroller for hardware capabilities payload...");
}

void ProjectSettingsDialog::onRestoreDefaultsClicked()
{
    int ret = QMessageBox::question(
        this, "Restore Defaults",
        "Are you sure you want to restore the default configuration for the active board profile?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret == QMessageBox::Yes && m_targetBoardPage && m_targetBoardPage->boardCombo()) {
        onBoardComboChanged(m_targetBoardPage->boardCombo()->currentIndex());
    }
}

QString ProjectSettingsDialog::projectName() const
{
    return m_generalPage ? m_generalPage->projectName() : QString();
}

QString ProjectSettingsDialog::projectVersion() const
{
    return m_generalPage ? m_generalPage->projectVersion() : QString();
}

QString ProjectSettingsDialog::projectDescription() const
{
    return m_generalPage ? m_generalPage->projectDescription() : QString();
}

int ProjectSettingsDialog::selectedOptLevel() const
{
    return m_generalPage ? m_generalPage->selectedOptLevel() : 2;
}

int ProjectSettingsDialog::scanRateHz() const
{
    return m_generalPage ? m_generalPage->scanRateHz() : 0;
}

int ProjectSettingsDialog::safetyMarginPct() const
{
    return m_generalPage ? m_generalPage->safetyMarginPct() : 150;
}

QTableWidget* ProjectSettingsDialog::registersTable() const
{
    return m_registersPage ? m_registersPage->registersTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::tagsTable() const
{
    return m_tagsPage ? m_tagsPage->tagsTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::variablesTable() const
{
    return m_variablesPage ? m_variablesPage->variablesTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::analogOutputsTable() const
{
    return m_analogIoPage ? m_analogIoPage->analogOutputsTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::analogInputsTable() const
{
    return m_analogIoPage ? m_analogIoPage->analogInputsTable() : nullptr;
}

QTabWidget* ProjectSettingsDialog::mainTabWidget() const
{
    return m_analogIoPage ? m_analogIoPage->tabWidget() : nullptr;
}

QTableWidget* ProjectSettingsDialog::eventRecorderRegistersTable(int level) const
{
    return m_eventRecorderPage ? m_eventRecorderPage->levelRegistersTable(level) : nullptr;
}

QTableWidget* ProjectSettingsDialog::eventRecorderTriggerTable() const
{
    return m_eventRecorderPage ? m_eventRecorderPage->triggerTable() : nullptr;
}

QTableWidget* ProjectSettingsDialog::serRegistersTable() const
{
    return m_eventRecorderPage ? m_eventRecorderPage->serRegistersTable() : nullptr;
}
