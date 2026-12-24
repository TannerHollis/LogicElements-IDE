#pragma once

#include <QtWidgets/QLineEdit>
#include <QtCore/QMap>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include "../boards/BoardProfile.h"
#include <QtWidgets/QPushButton>

class NodeGraphicsScene;
class NodeFactory;

class ProjectModel;
class ModuleDefinition;

class NodeTreeWidget : public QTreeWidget
{
    Q_OBJECT
public:
    explicit NodeTreeWidget(QWidget* parent = nullptr);
    
protected:
    void startDrag(Qt::DropActions supportedActions) override;
};

class NodePalettePanel : public QWidget
{
    Q_OBJECT

public:
    explicit NodePalettePanel(QWidget* parent = nullptr);
    ~NodePalettePanel();

    void setScene(NodeGraphicsScene* scene);
    NodeGraphicsScene* scene() const { return m_scene; }
    void setProjectModel(ProjectModel* model);
    ProjectModel* projectModel() const { return m_projectModel; }
    void populateNodeTree();
    void refreshProjectModules();
    void setBoardProfile(const BoardProfile& profile);
    const BoardProfile& boardProfile() const { return m_boardProfile; }
    QTreeWidget* nodeTree() const { return m_nodeTree; }
    QLineEdit* searchEdit() const { return m_searchEdit; }
    void filterNodes(const QString& filter);

signals:
    void nodeRequested(const QString& nodeType, const QPointF& position);
    void editModuleRequested(ModuleDefinition* module);
    void deleteModuleRequested(ModuleDefinition* module);
    void saveModuleToComputerRequested(ModuleDefinition* module);
    void deleteMyModuleRequested(ModuleDefinition* module);

private slots:
    void onSearchTextChanged(const QString& text);
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onFilterToggled();

private:
    void setupUI();
    void addCategory(const QString& category);
    void addNodeType(const QString& typeId, const QString& category);
    void updateFilterButtons();
    bool isNodeAllowedByGuardFilters(const QString& typeId, const QString& category) const;
    
    QVBoxLayout* m_layout;
    QLineEdit* m_searchEdit;
    NodeTreeWidget* m_nodeTree;
    
    NodeGraphicsScene* m_scene;
    NodeFactory* m_factory;
    ProjectModel* m_projectModel;
    BoardProfile m_boardProfile;
    
    // Guard feature filter buttons
    QPushButton* m_btnFilterDsp;
    QPushButton* m_btnFilterProtection;
    QPushButton* m_btnFilterAnalog;
    QPushButton* m_btnFilterComplex;
    
    QMap<QString, QTreeWidgetItem*> m_categoryItems;
};
