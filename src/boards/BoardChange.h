#pragma once

#include <QtCore/QStringList>

class BoardProfile;

/**
 * What changing the board of a project means: what the circuit uses that the new board doesn't have,
 * where the two boards differ, and what the change resets.
 */
struct BoardChange
{
    QStringList problems;    // the circuit doesn't compile for the new board until they are fixed
    QStringList differences; // worth knowing, but nothing breaks
    QStringList resets;      // what the change itself undoes

    /** The same board, apart from the names that a project gives its pins */
    static bool sameBoard(const BoardProfile& a, const BoardProfile& b);
    /** What the board is and can do, for comparing */
    static QByteArray identity(const BoardProfile& board);
    /** What differs between the boards themselves, whatever the circuit */
    static BoardChange compare(const BoardProfile& from, const BoardProfile& to);

    QString toHtml(const QString& from, const QString& to) const;
};
