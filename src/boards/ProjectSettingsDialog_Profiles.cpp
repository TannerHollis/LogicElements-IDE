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
    for (PinPage* page : m_pinPages) page->populate(m_profile);
    if (m_registersPage) m_registersPage->populateRegistersTable(m_projectModel);
    if (m_variablesPage) m_variablesPage->populateVariablesTable();
    if (m_tagsPage) m_tagsPage->populateTagsTable(m_projectModel);
    if (m_customNodesPage) m_customNodesPage->populateCustomNodesTable(m_profile);
    if (m_eventRecorderPage) m_eventRecorderPage->populateEventRecorderSettings(m_projectModel, m_profile);
}

void ProjectSettingsDialog::savePinPages()
{
    for (PinPage* page : m_pinPages) page->save(m_profile);
}

QMap<QString, QString> ProjectSettingsDialog::nameOverrides() const
{
    QMap<QString, QString> names = m_otherNames;
    names.insert(m_profile.nameOverrides());
    return names;
}

QMap<QString, int> ProjectSettingsDialog::debounceOverrides() const
{
    QMap<QString, int> debounces = m_otherDebounces;
    debounces.insert(m_profile.debounceOverrides());
    return debounces;
}

void ProjectSettingsDialog::useBoard(const BoardProfile& board)
{
    savePinPages(); // what is typed counts too
    const QMap<QString, QString> names = nameOverrides();
    const QMap<QString, int> debounces = debounceOverrides();
    m_profile = board.withoutOverrides();
    m_profile.applyOverrides(names, debounces);
    m_otherNames.clear();
    m_otherDebounces.clear();
    for (const QString& address : names.keys()) {
        if (!m_profile.hasPin(address)) m_otherNames[address] = names[address];
    }
    for (const QString& address : debounces.keys()) {
        if (!m_profile.hasPin(address)) m_otherDebounces[address] = debounces[address];
    }
    populateAllPages();
}

void ProjectSettingsDialog::saveAllPages()
{
    savePinPages();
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

    BoardProfile board = m_profile;
    if (id.startsWith("user:")) {
        board = BoardProfile::loadUserConfigs().value(id.mid(5), board);
    } else if (id.startsWith("builtin:")) {
        board = BoardProfile::builtinProfiles().value(id.mid(8), board);
    }
    useBoard(board);
}

void ProjectSettingsDialog::onLoadProfileClicked()
{
    QString initialDir = BoardProfile::userConfigsDirectory();
    QString file = QFileDialog::getOpenFileName(this, "Open Board Configuration", initialDir, "Board Config (*.leconfig *.json)");
    if (!file.isEmpty()) {
        BoardProfile p;
        if (p.loadFromFile(file)) {
            useBoard(p);
            if (m_targetBoardPage && m_targetBoardPage->boardCombo()) {
                int customIdx = m_targetBoardPage->boardCombo()->findData("custom");
                if (customIdx >= 0) m_targetBoardPage->boardCombo()->setCurrentIndex(customIdx);
            }
        } else {
            QMessageBox::warning(this, "Load Error", "Failed to parse board profile .leconfig file.");
        }
    }
}

void ProjectSettingsDialog::onSaveProfileClicked()
{
    savePinPages();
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
        "This removes the names and debounce times that you gave to pins, and loads the board again. Continue?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret == QMessageBox::Yes && m_targetBoardPage && m_targetBoardPage->boardCombo()) {
        m_profile = m_profile.withoutOverrides();
        m_otherNames.clear();
        m_otherDebounces.clear();
        for (PinPage* page : m_pinPages) page->populate(m_profile);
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

QTableWidget* ProjectSettingsDialog::pinTable(PinKind kind) const
{
    return m_pinPages[static_cast<int>(kind)]->table();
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
