#include "stdafx.h"
#include "VariablePanel.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../settings/AppSettings.h"
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtCore/QFile>
#include <QtCore/QTextStream>
#include <QtCore/QDir>
#include <QtCore/QUuid>

// ============================================================================
// Variable Import & Export (JSON / TSV / CSV)
// ============================================================================

void VariablePanel::onImportVariables()
{
    QString initialDir = AppSettings::lastOpenLocation();
    QString fileName = QFileDialog::getOpenFileName(this,
        "Import Variables", initialDir, "Variable Files (*.variables.json *.json *.tsv *.csv);;All Files (*.*)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastOpenLocation(fileName);

    VariableManager* manager = m_variables;
    if (!manager) return;
    if (fileName.endsWith(".tsv", Qt::CaseInsensitive) || fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        QFile file(fileName);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            char sep = fileName.endsWith(".csv", Qt::CaseInsensitive) ? ',' : '\t';
            while (!in.atEnd()) {
                QString line = in.readLine().trimmed();
                if (line.isEmpty()) continue;
                QStringList parts = line.split(sep);
                if (!parts.isEmpty() && !parts[0].isEmpty()) {
                    QString name = parts[0].trimmed();
                    QString expr = parts.size() > 1 ? parts[1].trimmed() : "0.0";
                    QString desc = parts.size() > 2 ? parts[2].trimmed() : "";
                    VariableDefinition* existing = manager->getVariableByName(name);
                    if (existing) {
                        existing->setDefaultValue(expr);
                        existing->setDescription(desc);
                    } else {
                        QString id = QUuid::createUuid().toString();
                        VariableDefinition* nv = new VariableDefinition(id, name, manager);
                        nv->setDefaultValue(expr);
                        nv->setDescription(desc);
                        manager->registerVariable(nv);
                    }
                }
            }
            manager->saveVariables();
            refreshVariables();
            QMessageBox::information(this, "Import Variables", "Variables imported successfully.");
        }
    } else {
        if (manager && manager->importVariables(fileName)) {
            QMessageBox::information(this, "Import Variables", "Variables imported successfully.");
            refreshVariables();
        } else {
            QMessageBox::warning(this, "Import Variables", "Failed to import variables.");
        }
    }
}

void VariablePanel::onExportVariables()
{
    QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath("variables.variables.json");
    QString fileName = QFileDialog::getSaveFileName(this,
        "Export Variables", initialPath,
        "JSON Files (*.variables.json *.json);;TSV Spreadsheet (*.tsv);;CSV (*.csv);;All Files (*.*)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastSaveLocation(fileName);

    VariableManager* manager = m_variables;
    if (!manager) return;
    if (fileName.endsWith(".tsv", Qt::CaseInsensitive) || fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        QFile file(fileName);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
            char sep = fileName.endsWith(".csv", Qt::CaseInsensitive) ? '\t' : ',';
            out << "Variable" << sep << "Expression" << sep << "Description\n";
            for (VariableDefinition* vd : manager->getAllVariables()) {
                if (vd) {
                    out << vd->name() << sep << vd->defaultValue().toString() << sep << vd->description() << "\n";
                }
            }
            file.close();
            QMessageBox::information(this, "Export Variables", "Variables exported successfully.");
        }
    } else {
        if (manager && manager->exportVariables(fileName)) {
            QMessageBox::information(this, "Export Variables", "Variables exported successfully.");
        } else {
            QMessageBox::warning(this, "Export Variables", "Failed to export variables.");
        }
    }
}
