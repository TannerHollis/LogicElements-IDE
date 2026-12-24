#pragma once

#include <QtWidgets/QHBoxLayout>
#include <QtCore/QMap>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

class ModuleDefinition;
class QTreeWidget;
class QTreeWidgetItem;
class QPushButton;
class QLineEdit;

class ModulePanel : public QWidget
{
    Q_OBJECT

public:
    explicit ModulePanel(QWidget* parent = nullptr);
    ~ModulePanel();

    void refreshModules();

signals:
    void moduleEditRequested(ModuleDefinition* module);
    void moduleInstanceRequested(ModuleDefinition* module, const QPointF& position);

private slots:
    void onImportModule();
    void onExportModule();
    void onDeleteModule();
    void onEditModule();
    void onModuleDoubleClicked(QTreeWidgetItem* item, int column);
    void onModuleContextMenu(const QPoint& pos);
    void onSearchTextChanged(const QString& text);

private:
    void setupUI();
    void populateModuleTree();
    void updateModuleTree();
    ModuleDefinition* getModuleFromItem(QTreeWidgetItem* item) const;
    QTreeWidgetItem* createModuleItem(ModuleDefinition* module);
    void filterModules(const QString& filter);

    QVBoxLayout* m_layout;
    QHBoxLayout* m_toolbarLayout;
    QLineEdit* m_searchEdit;
    QPushButton* m_importButton;
    QPushButton* m_exportButton;
    QTreeWidget* m_moduleTree;
    
    QMap<QTreeWidgetItem*, ModuleDefinition*> m_itemToModuleMap;
};






