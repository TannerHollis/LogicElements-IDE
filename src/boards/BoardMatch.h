#pragma once

#include <QtCore/QStringList>

class BoardProfile;
struct CompileResult;

/** Compares the board on the cable with the one that the project is for. */
struct BoardMatch
{
    QStringList problems;    // the program can't run there
    QStringList differences; // it may be the wrong board, which the user has to judge

    static bool sameName(const BoardProfile& project, const BoardProfile& connected);
    static BoardMatch compare(const BoardProfile& project, const BoardProfile& connected);
    /** The custom elements in a compiled circuit that the connected board doesn't have. */
    void checkCustomElements(const CompileResult& program, const BoardProfile& connected);
};
