#pragma once

#include "../Common.h"
#include <QtCore/QString>
#include <QtCore/QMap>
#include <QtCore/QSet>

struct VariableEvalResult
{
    bool isValid = false;
    double numericValue = 0.0;
    QString displayResult;      // Formatted number e.g. "6", "5.25" or error e.g. "#CIRCULAR", "#UNDEFINED: X"
    QString errorMessage;       // Detailed description if error
};

class VariableEvaluator
{
public:
    // Extract variable identifiers referenced in an arithmetic or formula expression
    static QSet<QString> extractDependencies(const QString& expression);

    // Evaluate a single expression given already-resolved variable values
    static VariableEvalResult evaluateSingle(const QString& expression,
                                             const QMap<QString, double>& resolvedVars);

    // Topologically evaluate all variables from raw expressions (name -> expression)
    // Detects undefined variables, cycles (#CIRCULAR), math errors (#DIV/0!, #NUM!)
    static QMap<QString, VariableEvalResult> evaluateAll(const QMap<QString, QString>& rawExpressions);

    // Format a numeric double nicely (e.g. 5.0 -> "5", 3.14159 -> "3.14159")
    static QString formatNumber(double val);

    // Validate a variable identifier name according to compiler rules (letters, digits, underscores, starts with letter/underscore)
    static bool isValidIdentifier(const QString& name);
};
