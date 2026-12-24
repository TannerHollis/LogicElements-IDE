#pragma once

#include "../compare/ComparisonReport.h"
#include <QtWidgets/QDialog>
#include <functional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

/**
 * What differs between the open project and a project file, or between two states of its history, as a list. A click on a line jumps to the
 * element. The window only shows: it changes neither project.
 */
class CompareWindow : public QDialog
{
    Q_OBJECT

public:
    /** openProject gives the open project as it is now, with changes that aren't saved */
    explicit CompareWindow(std::function<ProjectSnapshot()> openProject, QWidget* parent = nullptr);

    /** Compares the open project with another one */
    void compareWith(const ProjectSnapshot& other);
    /** Compares two states of the open project, the older one first */
    void compareStates(const ProjectSnapshot& before, const ProjectSnapshot& after);
    /** The open project has changed, so the list may be out of date */
    void markOutdated();
    /** Such as why it can't jump to an element */
    void say(const QString& text);

    const ProjectComparison& comparison() const { return m_comparison; }
    bool showsAll() const;

    /** The two elements of the selected lines are the same one, or the two of the selected line aren't */
    void pairSelected();
    void separateSelected();

    bool saveReport(const QString& path);

    QTreeWidget* tree() const { return m_tree; }
    QCheckBox* allCheck() const { return m_all; }
    QLineEdit* filterEdit() const { return m_filter; }
    QPushButton* compareAgainButton() const { return m_againBtn; }
    QPushButton* pairButton() const { return m_pairBtn; }
    QPushButton* separateButton() const { return m_separateBtn; }
    QPushButton* forgetButton() const { return m_forgetBtn; }
    QLabel* summaryLabel() const { return m_summary; }
    QLabel* noteLabel() const { return m_note; }

signals:
    /** Show an element of the open project. moduleId is empty for one on a sheet */
    void elementClicked(const QString& moduleId, const QString& elementId);
    void otherFileRequested();

private:
    void compareAgain();
    void compare();
    void fill();
    void applyFilter();
    void updateButtons();
    void jumpTo(QTreeWidgetItem* item);
    void exportReport();
    QList<Difference> selectedDifferences() const;

    std::function<ProjectSnapshot()> m_openProject;
    ProjectSnapshot m_left, m_right;
    bool m_inHistory = false; // both are states of the open project
    MatchCorrections m_corrections;
    ProjectComparison m_comparison;
    QList<Difference> m_shown; // the lines of the list, by the number that its items keep

    QLabel* m_summary = nullptr;
    QLabel* m_note = nullptr;
    QCheckBox* m_all = nullptr;
    QLineEdit* m_filter = nullptr;
    QTreeWidget* m_tree = nullptr;
    QPushButton* m_againBtn = nullptr;
    QPushButton* m_pairBtn = nullptr;
    QPushButton* m_separateBtn = nullptr;
    QPushButton* m_forgetBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;
};
