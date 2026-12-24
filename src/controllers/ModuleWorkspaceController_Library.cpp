#include "stdafx.h"
#include "ModuleWorkspaceController.h"
#include "../../LogicElementsIDE.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/ModulePanel.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../settings/AppSettings.h"
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QStatusBar>
#include <QtCore/QRegularExpression>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QDir>
#include <QtCore/QFile>

void ModuleWorkspaceController::saveModuleToMyModules(ModuleDefinition* modDef)
{
    if (!modDef || !m_ui) return;

    QString modulesDir = AppSettings::modulesDirectory();
    QDir().mkpath(modulesDir);

    QString baseName = modDef->moduleName().trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    QString fileName = baseName + ".module.json";
    QString targetFile = QDir(modulesDir).filePath(fileName);

    bool isOverwriting = QFile::exists(targetFile) || (ModuleManager::instance()->getModuleByName(modDef->moduleName()) != nullptr);
    if (isOverwriting) {
        QMessageBox::StandardButton reply = QMessageBox::question(
            m_ui,
            "Overwrite Module",
            QString("A module named '%1' already exists in My Modules on your computer.\n\n"
                    "Do you want to overwrite it?")
                .arg(modDef->moduleName()),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        );
        if (reply != QMessageBox::Yes) return;
    }

    // Inspect the module for any referenced variables from project / global settings
    QSet<QString> referencedVarNames;
    QJsonObject graphObj = modDef->internalGraph();
    if (graphObj.contains("nodes") && graphObj["nodes"].isArray()) {
        QJsonArray nodesArr = graphObj["nodes"].toArray();
        for (const QJsonValue& nVal : nodesArr) {
            QJsonObject nObj = nVal.toObject();
            if (nObj.contains("variable_bindings") && nObj["variable_bindings"].isObject()) {
                QJsonObject vb = nObj["variable_bindings"].toObject();
                for (auto it = vb.begin(); it != vb.end(); ++it) {
                    QString vName = it.value().toString().trimmed();
                    if (!vName.isEmpty()) referencedVarNames.insert(vName);
                }
            }
            if (nObj.contains("properties") && nObj["properties"].isObject()) {
                QJsonObject props = nObj["properties"].toObject();
                if (props.contains("variableName")) {
                    QString vName = props["variableName"].toString().trimmed();
                    if (!vName.isEmpty()) referencedVarNames.insert(vName);
                }
            }
            QString title = nObj["title"].toString().trimmed();
            if (nObj["type"].toString() == "Variable" || nObj["type"].toString() == "VariableReference") {
                if (title.endsWith(" Ref")) title = title.left(title.length() - 4).trimmed();
                if (!title.isEmpty()) referencedVarNames.insert(title);
            }
        }
    }

    // Also inspect formulas in existing module variables/parameters
    VariableManager* vm = VariableManager::instance();
    if (vm) {
        static const QRegularExpression idRx("[a-zA-Z_][a-zA-Z0-9_]*");
        for (VariableDefinition* v : modDef->moduleVariables()) {
            if (v && !v->expression().isEmpty()) {
                auto matchIt = idRx.globalMatch(v->expression());
                while (matchIt.hasNext()) {
                    referencedVarNames.insert(matchIt.next().captured());
                }
            }
        }
        for (VariableDefinition* p : modDef->parameters()) {
            if (p && !p->expression().isEmpty()) {
                auto matchIt = idRx.globalMatch(p->expression());
                while (matchIt.hasNext()) {
                    referencedVarNames.insert(matchIt.next().captured());
                }
            }
        }
    }

    // Check which of these are global/project variables that need to be packaged with the module
    QList<VariableDefinition*> globalVarsToConvert;
    if (vm) {
        for (const QString& vName : referencedVarNames) {
            VariableDefinition* foundVar = vm->getVariableByName(vName);
            if (foundVar) {
                if (foundVar->scope() == VariableScope::Project || foundVar->scope() == VariableScope::Circuit) {
                    if (!globalVarsToConvert.contains(foundVar)) {
                        globalVarsToConvert.append(foundVar);
                    }
                }
            }
        }
    }

    if (!globalVarsToConvert.isEmpty()) {
        QStringList varList;
        for (VariableDefinition* gv : globalVarsToConvert) {
            varList.append(QString(" • %1 (%2)").arg(gv->name(), gv->defaultValue().toString()));
        }
        QMessageBox::information(
            m_ui,
            "Global Variables Converted",
            QString("Module '%1' uses %2 global variable(s) from project settings:\n\n%3\n\n"
                    "For exporting, these have been converted into module variables so the module is self-contained.")
                .arg(modDef->moduleName())
                .arg(globalVarsToConvert.size())
                .arg(varList.join("\n"))
        );
    }

    ModuleDefinition* globalClone = modDef->clone(modDef->moduleName());

    ModuleDefinition* existingMyMod = ModuleManager::instance()->getModuleByName(modDef->moduleName());
    if (existingMyMod) {
        globalClone->setModuleId(existingMyMod->moduleId());
    } else if (QFile::exists(targetFile)) {
        QFile existingFile(targetFile);
        if (existingFile.open(QFile::ReadOnly)) {
            QJsonDocument exDoc = QJsonDocument::fromJson(existingFile.readAll());
            existingFile.close();
            if (exDoc.isObject() && exDoc.object().contains("module_id")) {
                QString existingId = exDoc.object()["module_id"].toString();
                if (!existingId.isEmpty()) {
                    globalClone->setModuleId(existingId);
                }
            }
        }
    }

    for (VariableDefinition* gv : globalVarsToConvert) {
        if (!globalClone->hasModuleVariable(gv->name()) && !globalClone->hasParameter(gv->name())) {
            globalClone->addModuleVariable(
                gv->name(),
                gv->dataType(),
                gv->defaultValue(),
                gv->description().isEmpty() ? "Converted from project settings for module export" : gv->description(),
                gv->expression()
            );
        }
    }

    QFile file(targetFile);
    if (!file.open(QFile::WriteOnly)) {
        QMessageBox::critical(m_ui, "Save Error", QString("Failed to write module file:\n%1").arg(targetFile));
        delete globalClone;
        return;
    }

    QJsonDocument doc(globalClone->toJson());
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    QString oldIdFile = QDir(modulesDir).filePath(globalClone->moduleId() + ".module.json");
    if (oldIdFile != targetFile && QFile::exists(oldIdFile)) {
        QFile::remove(oldIdFile);
    }

    ModuleManager::instance()->registerModule(globalClone);
    if (m_ui->m_nodePalettePanel) m_ui->m_nodePalettePanel->populateNodeTree();
    if (m_ui->m_modulePanel) m_ui->m_modulePanel->refreshModules();

    QString msg = QString("Saved module '%1' to My Modules (%2)").arg(modDef->moduleName(), targetFile);
    if (m_ui->m_consolePanel) m_ui->m_consolePanel->logInfo(msg);
    if (m_ui->statusBar()) m_ui->statusBar()->showMessage(msg, 4000);
    QMessageBox::information(m_ui, "Module Saved", QString("Module '%1' was successfully saved to My Modules.").arg(modDef->moduleName()));
}

void ModuleWorkspaceController::deleteMyModule(ModuleDefinition* modDef)
{
    if (!modDef || !m_ui) return;

    QString modName = modDef->moduleName();
    QString modId = modDef->moduleId();

    QMessageBox::StandardButton reply = QMessageBox::question(
        m_ui,
        "Delete from My Modules",
        QString("Are you sure you want to delete module '%1' from My Modules on your computer?\n\n"
                "This will permanently delete the file from your computer.")
            .arg(modName),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
    );
    if (reply != QMessageBox::Yes) return;

    QString modulesDir = AppSettings::modulesDirectory();
    QString baseName = modName.trimmed();
    baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    QString filePath = QDir(modulesDir).filePath(baseName + ".module.json");
    if (!QFile::exists(filePath)) {
        filePath = QDir(modulesDir).filePath(modName + ".module.json");
    }
    if (!QFile::exists(filePath)) {
        filePath = QDir(modulesDir).filePath(modId + ".module.json");
    }
    if (QFile::exists(filePath)) {
        QFile::remove(filePath);
    }

    if (m_ui->m_tabWidget) {
        for (int i = m_ui->m_tabWidget->count() - 1; i >= 0; --i) {
            QWidget* w = m_ui->m_tabWidget->widget(i);
            if (w && w->property("isModuleTab").toBool() && w->property("moduleId").toString() == modId) {
                m_ui->closeModuleTab(i);
            }
        }
    }

    ModuleManager::instance()->unregisterModule(modId);
    if (m_ui->m_nodePalettePanel) m_ui->m_nodePalettePanel->populateNodeTree();
    if (m_ui->m_modulePanel) m_ui->m_modulePanel->refreshModules();

    QString msg = QString("Deleted module '%1' from My Modules.").arg(modName);
    if (m_ui->m_consolePanel) m_ui->m_consolePanel->logInfo(msg);
    if (m_ui->statusBar()) m_ui->statusBar()->showMessage(msg, 4000);
}
