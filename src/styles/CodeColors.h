#pragma once

#include "ThemeColors.h"

/// The colors of code, which go with a theme.
struct CodeColors
{
    QColor keyword;
    QColor type;
    QColor function;
    QColor number;
    QColor comment;
    QColor port;
    QColor variable;
    QColor bracket; // behind a pair of brackets
    QColor currentLine;

    static CodeColors of(const ThemeColors& theme);
};
