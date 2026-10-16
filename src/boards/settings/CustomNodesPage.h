#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QTableWidget>
#include "../BoardProfile.h"

class CustomNodesPage : public QWidget
{
    Q_OBJECT

public:
    explicit CustomNodesPage(QWidget* parent = nullptr);
    ~CustomNodesPage() override = default;

    void populateCustomNodesTable(const BoardProfile& profile);
    QTableWidget* customNodesTable() const { return m_customNodesTable; }

    void addCustomNode(BoardProfile& profile);
    void editCustomNode(BoardProfile& profile);
    void removeCustomNode(BoardProfile& profile);
    void importCustomNodes(BoardProfile& profile);
    void exportCustomNodes(const BoardProfile& profile);

signals:
    void addNodeClicked();
    void editNodeClicked();
    void removeNodeClicked();
    void importNodesClicked();
    void exportNodesClicked();

private:
    void setupUI();
    QTableWidget* m_customNodesTable;
};
