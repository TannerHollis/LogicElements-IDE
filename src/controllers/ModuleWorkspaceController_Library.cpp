#include "stdafx.h"
#include "ModuleWorkspaceController.h"
#include "SheetController.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../widgets/TitleBar.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtWidgets/QMessageBox>

QString ModuleWorkspaceController::fileInMyModules(const QString& moduleName)
{
    QString name = moduleName.trimmed();
    name.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
    return QDir(AppSettings::modulesDirectory()).filePath(name + ".module.json");
}

/** Names that the saved elements of a module use: in bindings, as a property, or as the title of a variable */
static QSet<QString> variableNamesIn(const QJsonObject& graph)
{
    QSet<QString> names;
    const auto add = [&names](const QString& name) {
        if (!name.trimmed().isEmpty()) names.insert(name.trimmed());
    };
    for (const QJsonValue& value : graph["nodes"].toArray()) {
        const QJsonObject node = value.toObject();
        for (const QJsonValue& bound : node["variable_bindings"].toObject()) add(bound.toString());
        add(node["properties"].toObject()["variableName"].toString());
        const QString type = node["type"].toString();
        if (type == "Variable" || type == "VariableReference") {
            QString title = node["title"].toString().trimmed();
            if (title.endsWith(" Ref")) title.chop(4);
            add(title);
        }
    }
    return names;
}

static QSet<QString> variableNamesIn(const QList<VariableDefinition*>& formulas)
{
    static const QRegularExpression name("[a-zA-Z_][a-zA-Z0-9_]*");
    QSet<QString> names;
    for (const VariableDefinition* variable : formulas) {
        if (!variable) continue;
        auto match = name.globalMatch(variable->expression());
        while (match.hasNext()) names.insert(match.next().captured());
    }
    return names;
}

QList<VariableDefinition*> ModuleWorkspaceController::projectVariablesOf(const ModuleDefinition* module)
{
    QSet<QString> names = variableNamesIn(module->internalGraph());
    names |= variableNamesIn(module->moduleVariables());
    names |= variableNamesIn(module->parameters());

    QList<VariableDefinition*> found;
    for (const QString& name : names) {
        VariableDefinition* variable = VariableManager::instance()->getVariableByName(name);
        if (!variable || found.contains(variable)) continue;
        if (variable->scope() == VariableScope::Project || variable->scope() == VariableScope::Circuit) found.append(variable);
    }
    return found;
}

bool ModuleWorkspaceController::confirmOverwrite(const ModuleDefinition* module, const QString& file)
{
    if (!QFile::exists(file) && !ModuleManager::instance()->getModuleByName(module->moduleName())) return true;
    return QMessageBox::question(m_window, "Overwrite Module",
                                 QString("A module named '%1' already exists in My Modules on your computer.\n\n"
                                         "Do you want to overwrite it?").arg(module->moduleName()),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

void ModuleWorkspaceController::announceConverted(const ModuleDefinition* module, const QList<VariableDefinition*>& variables)
{
    if (variables.isEmpty()) return;
    QStringList lines;
    for (const VariableDefinition* variable : variables) lines << QString(" • %1 (%2)").arg(variable->name(), variable->defaultValue().toString());
    QMessageBox::information(m_window, "Global Variables Converted",
                             QString("Module '%1' uses %2 global variable(s) from project settings:\n\n%3\n\n"
                                     "For exporting, these have been converted into module variables so the module is self-contained.")
                                 .arg(module->moduleName()).arg(variables.size()).arg(lines.join("\n")));
}

/** With the ID that this name already has in My Modules, so that projects with the old one know the new one */
ModuleDefinition* ModuleWorkspaceController::selfContainedCopy(const ModuleDefinition* module, const QString& file, const QList<VariableDefinition*>& variables)
{
    ModuleDefinition* copy = module->clone(module->moduleName());
    QFile saved(file);
    if (const ModuleDefinition* existing = ModuleManager::instance()->getModuleByName(module->moduleName())) {
        copy->setModuleId(existing->moduleId());
    } else if (saved.open(QFile::ReadOnly)) {
        const QString id = QJsonDocument::fromJson(saved.readAll()).object()["module_id"].toString();
        if (!id.isEmpty()) copy->setModuleId(id);
    }
    for (const VariableDefinition* variable : variables) {
        if (copy->hasModuleVariable(variable->name()) || copy->hasParameter(variable->name())) continue;
        const QString description = variable->description().isEmpty() ? "Converted from project settings for module export" : variable->description();
        copy->addModuleVariable(variable->name(), variable->dataType(), variable->defaultValue(), description, variable->expression());
    }
    return copy;
}

void ModuleWorkspaceController::saveModuleToMyModules(ModuleDefinition* module)
{
    if (!module) return;
    QDir().mkpath(AppSettings::modulesDirectory());
    const QString path = fileInMyModules(module->moduleName());
    if (!confirmOverwrite(module, path)) return;

    const QList<VariableDefinition*> variables = projectVariablesOf(module);
    announceConverted(module, variables);
    ModuleDefinition* copy = selfContainedCopy(module, path, variables);

    QFile file(path);
    if (!file.open(QFile::WriteOnly)) {
        QMessageBox::critical(m_window, "Save Error", QString("Failed to write module file:\n%1").arg(path));
        delete copy;
        return;
    }
    file.write(QJsonDocument(copy->toJson()).toJson(QJsonDocument::Indented));
    file.close();

    // Older versions named the file after the ID
    const QString oldFile = QDir(AppSettings::modulesDirectory()).filePath(copy->moduleId() + ".module.json");
    if (oldFile != path && QFile::exists(oldFile)) QFile::remove(oldFile);

    ModuleManager::instance()->registerModule(copy);
    m_panels.palette->populateNodeTree();
    announce(QString("Saved module '%1' to My Modules (%2)").arg(module->moduleName(), path));
    QMessageBox::information(m_window, "Module Saved", QString("Module '%1' was successfully saved to My Modules.").arg(module->moduleName()));
}

void ModuleWorkspaceController::deleteMyModule(ModuleDefinition* module)
{
    if (!module) return;
    const QString name = module->moduleName();
    const QString id = module->moduleId();
    if (QMessageBox::question(m_window, "Delete from My Modules",
                              QString("Are you sure you want to delete module '%1' from My Modules on your computer?\n\n"
                                      "This will permanently delete the file from your computer.").arg(name),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;

    const QDir folder(AppSettings::modulesDirectory());
    for (const QString& path : {fileInMyModules(name), folder.filePath(name + ".module.json"), folder.filePath(id + ".module.json")}) {
        if (!QFile::exists(path)) continue;
        QFile::remove(path);
        break;
    }
    m_sheets->closeModuleTab(m_sheets->moduleTab(id));
    ModuleManager::instance()->unregisterModule(id);
    m_panels.palette->populateNodeTree();
    announce(QString("Deleted module '%1' from My Modules.").arg(name));
}
