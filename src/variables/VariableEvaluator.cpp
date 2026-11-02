#include "stdafx.h"
#include "VariableEvaluator.h"
#include "VariableParser.h"
#include <cmath>
#include <QtCore/QVector>

using namespace LogicElements::VariableInternal;

bool VariableEvaluator::isValidIdentifier(const QString& name)
{
    if (name.isEmpty()) return false;
    QChar first = name.at(0);
    if (!first.isLetter() && first != '_') return false;
    for (int i = 1; i < name.length(); ++i) {
        QChar c = name.at(i);
        if (!c.isLetterOrNumber() && c != '_') return false;
    }
    return true;
}

QSet<QString> VariableEvaluator::extractDependencies(const QString& expression)
{
    QSet<QString> deps;
    Lexer lexer(expression);
    Token prevTok;
    Token curTok = lexer.nextToken();

    const QSet<QString>& builtins = getKnownFunctions();

    while (curTok.type != TokenType::End) {
        Token nextTok = lexer.nextToken();

        if (curTok.type == TokenType::PercentVar) {
            deps.insert(curTok.text);
        } else if (curTok.type == TokenType::Identifier) {
            // If next token is '(', it's a function call
            if (nextTok.type != TokenType::LParen) {
                QString idLower = curTok.text.toLower();
                if (!builtins.contains(idLower)) {
                    deps.insert(curTok.text);
                }
            }
        }

        prevTok = curTok;
        curTok = nextTok;
    }

    return deps;
}

VariableEvalResult VariableEvaluator::evaluateSingle(const QString& expression,
                                                     const QMap<QString, double>& resolvedVars)
{
    VariableEvalResult res;
    QString trimmed = expression.trimmed();
    if (trimmed.isEmpty()) {
        res.isValid = true;
        res.numericValue = 0.0;
        res.displayResult = "0";
        return res;
    }

    // Direct scalar check
    bool isDirectDouble = false;
    double directVal = trimmed.toDouble(&isDirectDouble);
    if (isDirectDouble) {
        res.isValid = true;
        res.numericValue = directVal;
        res.displayResult = formatNumber(directVal);
        return res;
    }

    QString errMsg;
    Parser parser(trimmed, resolvedVars);
    double val = parser.parse(errMsg);

    if (!errMsg.isEmpty()) {
        res.isValid = false;
        res.numericValue = 0.0;
        res.displayResult = "#ERR";
        res.errorMessage = errMsg;
    } else {
        res.isValid = true;
        res.numericValue = val;
        res.displayResult = formatNumber(val);
    }

    return res;
}

QMap<QString, VariableEvalResult> VariableEvaluator::evaluateAll(const QMap<QString, QString>& rawExpressions)
{
    QMap<QString, VariableEvalResult> results;
    QMap<QString, QString> normalizedNames; // lowercase -> original
    for (auto it = rawExpressions.begin(); it != rawExpressions.end(); ++it) {
        normalizedNames[it.key().toLower()] = it.key();
    }

    // Dependency graph: node -> set of dependencies (original names)
    QMap<QString, QSet<QString>> depGraph;
    QMap<QString, QString> undefinedVarForNode;

    for (auto it = rawExpressions.begin(); it != rawExpressions.end(); ++it) {
        const QString& varName = it.key();
        const QString& expr = it.value();
        QSet<QString> rawDeps = extractDependencies(expr);

        QSet<QString> actualDeps;
        for (const QString& d : rawDeps) {
            QString dLower = d.toLower();
            if (normalizedNames.contains(dLower)) {
                actualDeps.insert(normalizedNames[dLower]);
            } else {
                undefinedVarForNode[varName] = d;
            }
        }
        depGraph[varName] = actualDeps;
    }

    // Cycle detection & topological sort using 3-state DFS
    // 0 = unvisited, 1 = visiting (in recursion stack), 2 = visited
    QMap<QString, int> state;
    for (auto it = rawExpressions.begin(); it != rawExpressions.end(); ++it) {
        state[it.key()] = 0;
    }

    QSet<QString> cycleNodes;
    QVector<QString> topoOrder;

    auto dfs = [&](auto self, const QString& u, QVector<QString>& path) -> void {
        state[u] = 1;
        path.append(u);

        for (const QString& v : depGraph.value(u)) {
            if (state.value(v, 0) == 1) {
                // Cycle detected! All nodes in the cycle path are part of cycle
                int idx = path.indexOf(v);
                if (idx >= 0) {
                    for (int i = idx; i < path.size(); ++i) {
                        cycleNodes.insert(path[i]);
                    }
                }
            } else if (state.value(v, 0) == 0) {
                self(self, v, path);
            }
        }

        path.removeLast();
        state[u] = 2;
        topoOrder.append(u);
    };

    for (auto it = rawExpressions.begin(); it != rawExpressions.end(); ++it) {
        if (state.value(it.key(), 0) == 0) {
            QVector<QString> path;
            dfs(dfs, it.key(), path);
        }
    }

    // Propagate cycle membership to all nodes that reach cycle nodes
    bool changed = true;
    while (changed) {
        changed = false;
        for (auto it = depGraph.begin(); it != depGraph.end(); ++it) {
            if (!cycleNodes.contains(it.key())) {
                for (const QString& dep : it.value()) {
                    if (cycleNodes.contains(dep)) {
                        cycleNodes.insert(it.key());
                        changed = true;
                        break;
                    }
                }
            }
        }
    }

    // Now evaluate in topological order (topoOrder has dependencies first)
    QMap<QString, double> resolvedValues;

    for (const QString& varName : topoOrder) {
        VariableEvalResult res;

        if (cycleNodes.contains(varName)) {
            res.isValid = false;
            res.displayResult = "#CIRCULAR";
            res.errorMessage = QString("Circular variable reference: %1").arg(varName);
            results[varName] = res;
            continue;
        }

        if (undefinedVarForNode.contains(varName)) {
            QString undef = undefinedVarForNode[varName];
            res.isValid = false;
            res.displayResult = QString("#UNDEFINED: %1").arg(undef);
            res.errorMessage = QString("Undefined variable reference: %1").arg(undef);
            results[varName] = res;
            continue;
        }

        // Check if any dependency failed
        bool depFailed = false;
        for (const QString& dep : depGraph.value(varName)) {
            if (results.contains(dep) && !results[dep].isValid) {
                res.isValid = false;
                res.displayResult = results[dep].displayResult;
                res.errorMessage = results[dep].errorMessage;
                results[varName] = res;
                depFailed = true;
                break;
            }
        }
        if (depFailed) continue;

        // Evaluate single expression
        res = evaluateSingle(rawExpressions.value(varName), resolvedValues);
        if (res.isValid) {
            resolvedValues[varName] = res.numericValue;
        }
        results[varName] = res;
    }

    return results;
}

QString VariableEvaluator::formatNumber(double val)
{
    if (std::isnan(val)) return "#NUM!";
    if (std::isinf(val)) return val > 0 ? "#INF" : "#-INF";

    // Whole integer check
    if (std::floor(val) == val && std::abs(val) < 1e15) {
        return QString::number(static_cast<qint64>(val));
    }

    // Clean floating point formatting with up to 4 decimal places without trailing zeroes
    if (std::abs(val) >= 1e-4 && std::abs(val) < 1e7) {
        QString s = QString::number(val, 'f', 4);
        while (s.contains('.') && (s.endsWith('0') || s.endsWith('.'))) {
            if (s.endsWith('.')) { s.chop(1); break; }
            s.chop(1);
        }
        return s;
    }

    // For very small or very large magnitudes, use compact scientific notation with 4 sig figs
    QString s = QString::number(val, 'g', 4);
    return s;
}
