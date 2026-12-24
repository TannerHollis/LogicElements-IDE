#pragma once

#include "../history/ProjectHistory.h"
#include <QtCore/QList>
#include <QtWidgets/QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

/**
 * What was done in the project and when it was saved, newest first. A click on a step goes there, as undo and redo do.
 * A save is only selected by a click, because two of them can be compared.
 */
class HistoryPanel : public QWidget
{
    Q_OBJECT

public:
    explicit HistoryPanel(QWidget* parent = nullptr);

    void showHistory(const ProjectHistory& history);
    /** The selected lines, oldest first */
    QList<HistoryPlace> selectedPlaces() const;
    void select(const QList<HistoryPlace>& places);

    QTreeWidget* tree() const { return m_tree; }
    QLineEdit* noteEdit() const { return m_note; }
    QPushButton* goButton() const { return m_goBtn; }
    QPushButton* compareButton() const { return m_compareBtn; }

signals:
    void goToRequested(const HistoryPlace& place);
    /** One place, to compare with the project as it is now, or two */
    void compareRequested(const QList<HistoryPlace>& places);
    void noteChanged(int mark, const QString& note);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void fill();
    QTreeWidgetItem* addLine(const HistoryPlace& place, bool isPresent);
    HistoryPlace placeOf(const QTreeWidgetItem* item) const;
    void goTo(const HistoryPlace& place);
    void takeNote();
    void updateButtons();

    ProjectHistory m_history;
    QList<HistoryPlace> m_places; // the lines, by the number that the items keep
    bool m_isStale = true;        // it is only filled while somebody can see it

    QTreeWidget* m_tree = nullptr;
    QLineEdit* m_note = nullptr;
    QPushButton* m_goBtn = nullptr;
    QPushButton* m_compareBtn = nullptr;
    QLabel* m_hint = nullptr;
};
