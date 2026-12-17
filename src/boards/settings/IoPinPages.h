#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QTableWidget>
#include "../BoardProfile.h"

class QLabel;

/**
 * @class PinPage
 * @brief The pins of one kind that the board has, with their names from the board and those that the project gives them.
 */
class PinPage : public QWidget
{
    Q_OBJECT

public:
    enum Column { PinColumn, BoardNameColumn, YourNameColumn, DebounceColumn };

    explicit PinPage(PinKind kind, QWidget* parent = nullptr);

    void populate(const BoardProfile& profile);
    void save(BoardProfile& profile);
    QTableWidget* table() const { return m_table; }

private:
    PinKind m_kind;
    QLabel* m_note;
    QTableWidget* m_table;
};
