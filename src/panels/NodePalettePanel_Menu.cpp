// The menu that a right click opens in the palette
#include "stdafx.h"
#include "NodePalettePanel.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../settings/AppSettings.h"
#include "../utils/HelpManager.h"
#include <QtCore/QDir>
#include <QtCore/QUrl>
#include <QtGui/QAction>
#include <QtGui/QDesktopServices>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMenu>

namespace {

void addRefreshModules(QMenu& menu)
{
    menu.addAction("Refresh 'My Modules'", [] { ModuleManager::instance()->reloadAllModules(); });
}

void addOpenModulesFolder(QMenu& menu, const QString& label)
{
    menu.addAction(label, [] { QDesktopServices::openUrl(QUrl::fromLocalFile(AppSettings::modulesDirectory())); });
}

void exportModule(const ModuleDefinition& module, QWidget* parent)
{
    const QString initialPath = QDir(AppSettings::lastSaveLocation()).filePath(module.moduleName() + ".module.json");
    const QString fileName = QFileDialog::getSaveFileName(parent, "Export Module", initialPath, "Module Files (*.module.json);;All Files (*.*)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastSaveLocation(fileName);
    ModuleManager::instance()->exportModule(module.moduleId(), fileName);
}

} // namespace

void NodePalettePanel::showTreeMenu(const QPoint& position)
{
    QMenu menu(this);
    fillTreeMenu(menu, m_nodeTree->itemAt(position));
    if (!menu.isEmpty()) menu.exec(m_nodeTree->viewport()->mapToGlobal(position));
}

void NodePalettePanel::fillTreeMenu(QMenu& menu, QTreeWidgetItem* item)
{
    if (!item) {
        addRefreshModules(menu);
        addOpenModulesFolder(menu, "Open 'My Modules' Folder");
        return;
    }
    if (item->data(0, Qt::UserRole).toString() != "node") { // a category
        if (item->text(0) != "My Modules") return;
        addRefreshModules(menu);
        menu.addSeparator();
        addOpenModulesFolder(menu, "Open 'My Modules' Folder");
        return;
    }

    const QString type = item->data(0, Qt::UserRole + 1).toString();
    const QString title = item->text(0);
    const auto addToCanvas = [this, &menu, item](const QString& label) {
        menu.addAction(label, this, [this, item] { onItemDoubleClicked(item, 0); });
        menu.addSeparator();
    };
    if (type.startsWith("Module:", Qt::CaseInsensitive)) {
        ModuleDefinition* module = m_projectModel ? m_projectModel->getModule(type.mid(7)) : nullptr;
        if (!module) return;
        addToCanvas(QString("Add '%1' to Canvas").arg(title));
        addProjectModuleActions(menu, module);
    } else if (type.startsWith("MyModule:", Qt::CaseInsensitive)) {
        ModuleDefinition* module = ModuleManager::instance()->getModule(type.mid(9));
        if (!module) return;
        addToCanvas(QString("Add '%1' to Canvas").arg(title));
        addMyModuleActions(menu, module);
    } else {
        addToCanvas(QString("Add %1 to Canvas").arg(title));
        menu.addAction(QIcon::fromTheme("help-browser"), QString("Help on %1... (F1)").arg(title), [type] { HelpManager::openElementDoc(type); });
    }
}

void NodePalettePanel::addProjectModuleActions(QMenu& menu, ModuleDefinition* module)
{
    menu.addAction("Edit Module...", this, [this, module] { emit editModuleRequested(module); });
    menu.addAction("Save Module to 'My Modules'", this, [this, module] { emit saveModuleToComputerRequested(module); });
    menu.addSeparator();
    menu.addAction("Delete Module", this, [this, module] { emit deleteModuleRequested(module); });
}

void NodePalettePanel::addMyModuleActions(QMenu& menu, ModuleDefinition* module)
{
    addRefreshModules(menu);
    menu.addAction("Export Module File...", this, [this, module] { exportModule(*module, this); });
    addOpenModulesFolder(menu, "Show in 'My Modules' Folder");
    menu.addSeparator();
    menu.addAction("Delete from 'My Modules'", this, [this, module] { emit deleteMyModuleRequested(module); });
}
