#pragma once

#include <QtGui/QAction>
#include <QtWidgets/QMenu>
#include <QtCore/QPoint>
#include <QtWidgets/QPushButton>
#include <QtCore/QString>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

class ProjectModel;

class ProjectTreePanel : public QWidget
{
    Q_OBJECT

public:
    explicit ProjectTreePanel(QWidget* parent = nullptr);
    ~ProjectTreePanel();

    void setProjectModel(ProjectModel* model);
    ProjectModel* projectModel() const { return m_projectModel; }
    
    void refreshTree();
    void addGraph(const QString& name);
    void removeGraph(const QString& name);
    void renameGraph(const QString& oldName, const QString& newName);

signals:
    void graphSelected(const QString& graphName);
    void graphDoubleClicked(const QString& graphName);
    void moduleDoubleClicked(const QString& moduleId);
    void addGraphRequested();
    void removeGraphRequested(const QString& graphName);
    void renameGraphRequested(const QString& graphName);

private slots:
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onContextMenuRequested(const QPoint& pos);
    void onAddGraphClicked();
    void onRemoveGraphClicked();
    void onRenameGraphClicked();

private:
    void setupUI();
    void setupContextMenu();
    void populateTree();
    QTreeWidgetItem* findGraphItem(const QString& graphName);
    
    QVBoxLayout* m_layout;
    QTreeWidget* m_treeWidget;
    QPushButton* m_addButton;
    QPushButton* m_removeButton;
    
    QMenu* m_contextMenu;
    QAction* m_addAction;
    QAction* m_removeAction;
    QAction* m_renameAction;
    
    ProjectModel* m_projectModel;
    QString m_selectedGraph;
};
