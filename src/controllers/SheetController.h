#pragma once

#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QString>
#include <functional>

class QTabWidget;
class QWidget;
class ProjectModel;
class ConsolePanel;
class VariablePanel;
class ModuleDefinition;
class LogicElementsStudio;

class SheetController : public QObject
{
    Q_OBJECT

public:
    explicit SheetController(QWidget* parentWidget = nullptr, QObject* parent = nullptr);
    ~SheetController() override = default;

    void setContext(QTabWidget* tabWidget,
                    ProjectModel* projectModel,
                    ConsolePanel* consolePanel,
                    VariablePanel* variablePanel,
                    std::function<void()> updateAddTabButtonPos = nullptr);

    void closeModuleTab(int index);
    void closeOtherTabs(int keepIndex);
    void closeTabsToRight(int fromIndex);
    void renameTab(int index);
    void duplicateTab(int index, LogicElementsStudio* ui);
    void updateModuleEditorOverlay(QWidget* tabContainer, ModuleDefinition* module = nullptr);
    void updateAllModuleEditorOverlays();
    void exitModuleEditMode();

    void showTabBarContextMenu(const QPoint& pos,
                               std::function<void()> onNewPage,
                               std::function<void(int)> onDuplicate);

signals:
    void tabRenamed(int index, const QString& oldName, const QString& newName);
    void tabClosed(int index, const QString& name);

private:
    QWidget* m_parentWidget = nullptr;
    QTabWidget* m_tabWidget = nullptr;
    ProjectModel* m_projectModel = nullptr;
    ConsolePanel* m_consolePanel = nullptr;
    VariablePanel* m_variablePanel = nullptr;
    std::function<void()> m_updateAddTabButtonPos;
};
