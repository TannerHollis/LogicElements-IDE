#include "stdafx.h"
#include "VariableEvaluator.h"
#include <cmath>
#include <QtCore/QRegularExpression>
#include <QtCore/QVector>
#include <QtCore/QStack>

namespace {

enum class TokenType {
    End,
    Number,
    Identifier,
    PercentVar,
    Plus,
    Minus,
    Star,
    Slash,
    Caret,
    LParen,
    RParen,
    Comma,
    Question,         // ?
    Colon,            // :
    Exclamation,      // !
    EqualEqual,       // == or =
    ExclamationEqual, // != or <>
    Less,             // <
    LessEqual,        // <=
    Greater,          // >
    GreaterEqual,     // >=
    AmpAmp,           // && or &
    PipePipe          // || or |
};

struct Token {
    TokenType type = TokenType::End;
    QString text;
    double numberValue = 0.0;
    int pos = 0;
};

class Lexer {
public:
    explicit Lexer(const QString& src) : m_src(src), m_pos(0) {}

    Token nextToken() {
        skipWhitespace();
        if (m_pos >= m_src.length()) {
            return Token{TokenType::End, QString(), 0.0, m_pos};
        }

        int startPos = m_pos;
        QChar ch = m_src.at(m_pos);

        // Check for %VAR% syntax
        if (ch == '%') {
            m_pos++;
            int nameStart = m_pos;
            while (m_pos < m_src.length() && m_src.at(m_pos) != '%') {
                m_pos++;
            }
            if (m_pos < m_src.length() && m_src.at(m_pos) == '%') {
                QString varName = m_src.mid(nameStart, m_pos - nameStart).trimmed();
                m_pos++; // consume trailing %
                return Token{TokenType::PercentVar, varName, 0.0, startPos};
            } else {
                // Unterminated %, fallback
                return Token{TokenType::PercentVar, m_src.mid(nameStart).trimmed(), 0.0, startPos};
            }
        }

        // Logical / bitwise / equality operators with multi-char lookahead
        if (ch == '&') {
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '&') {
                m_pos += 2;
                return Token{TokenType::AmpAmp, "&&", 0.0, startPos};
            }
            m_pos++;
            return Token{TokenType::AmpAmp, "&", 0.0, startPos};
        }
        if (ch == '|') {
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '|') {
                m_pos += 2;
                return Token{TokenType::PipePipe, "||", 0.0, startPos};
            }
            m_pos++;
            return Token{TokenType::PipePipe, "|", 0.0, startPos};
        }
        if (ch == '=') {
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '=') {
                m_pos += 2;
                return Token{TokenType::EqualEqual, "==", 0.0, startPos};
            }
            m_pos++;
            return Token{TokenType::EqualEqual, "=", 0.0, startPos};
        }
        if (ch == '!') {
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '=') {
                m_pos += 2;
                return Token{TokenType::ExclamationEqual, "!=", 0.0, startPos};
            }
            m_pos++;
            return Token{TokenType::Exclamation, "!", 0.0, startPos};
        }
        if (ch == '<') {
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '=') {
                m_pos += 2;
                return Token{TokenType::LessEqual, "<=", 0.0, startPos};
            }
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '>') {
                m_pos += 2;
                return Token{TokenType::ExclamationEqual, "<>", 0.0, startPos};
            }
            m_pos++;
            return Token{TokenType::Less, "<", 0.0, startPos};
        }
        if (ch == '>') {
            if (m_pos + 1 < m_src.length() && m_src.at(m_pos + 1) == '=') {
                m_pos += 2;
                return Token{TokenType::GreaterEqual, ">=", 0.0, startPos};
            }
            m_pos++;
            return Token{TokenType::Greater, ">", 0.0, startPos};
        }
        if (ch == '?') { m_pos++; return Token{TokenType::Question, "?", 0.0, startPos}; }
        if (ch == ':') { m_pos++; return Token{TokenType::Colon, ":", 0.0, startPos}; }

        // Single character arithmetic operators
        if (ch == '+') { m_pos++; return Token{TokenType::Plus, "+", 0.0, startPos}; }
        if (ch == '-') { m_pos++; return Token{TokenType::Minus, "-", 0.0, startPos}; }
        if (ch == '*') { m_pos++; return Token{TokenType::Star, "*", 0.0, startPos}; }
        if (ch == '/') { m_pos++; return Token{TokenType::Slash, "/", 0.0, startPos}; }
        if (ch == '^') { m_pos++; return Token{TokenType::Caret, "^", 0.0, startPos}; }
        if (ch == '(') { m_pos++; return Token{TokenType::LParen, "(", 0.0, startPos}; }
        if (ch == ')') { m_pos++; return Token{TokenType::RParen, ")", 0.0, startPos}; }
        if (ch == ',') { m_pos++; return Token{TokenType::Comma, ",", 0.0, startPos}; }

        // Numbers: digits or leading decimal dot followed by digits
        if (ch.isDigit() || (ch == '.' && m_pos + 1 < m_src.length() && m_src.at(m_pos + 1).isDigit())) {
            int numStart = m_pos;
            bool hasDot = (ch == '.');
            m_pos++;
            while (m_pos < m_src.length()) {
                QChar c = m_src.at(m_pos);
                if (c.isDigit()) {
                    m_pos++;
                } else if (c == '.' && !hasDot) {
                    hasDot = true;
                    m_pos++;
                } else if ((c == 'e' || c == 'E') && m_pos + 1 < m_src.length()) {
                    int lookahead = m_pos + 1;
                    if (m_src.at(lookahead) == '+' || m_src.at(lookahead) == '-') {
                        lookahead++;
                    }
                    if (lookahead < m_src.length() && m_src.at(lookahead).isDigit()) {
                        m_pos = lookahead + 1;
                        while (m_pos < m_src.length() && m_src.at(m_pos).isDigit()) {
                            m_pos++;
                        }
                    }
                    break;
                } else {
                    break;
                }
            }
            QString numStr = m_src.mid(numStart, m_pos - numStart);
            bool ok = false;
            double val = numStr.toDouble(&ok);
            return Token{TokenType::Number, numStr, ok ? val : 0.0, startPos};
        }

        // Identifier (letters, underscore, followed by letters/digits/underscores)
        if (ch.isLetter() || ch == '_') {
            int idStart = m_pos;
            while (m_pos < m_src.length()) {
                QChar c = m_src.at(m_pos);
                if (c.isLetterOrNumber() || c == '_') {
                    m_pos++;
                } else {
                    break;
                }
            }
            QString id = m_src.mid(idStart, m_pos - idStart);
            return Token{TokenType::Identifier, id, 0.0, startPos};
        }

        // Unknown character, skip
        m_pos++;
        return Token{TokenType::End, QString(ch), 0.0, startPos};
    }

private:
    void skipWhitespace() {
        while (m_pos < m_src.length() && m_src.at(m_pos).isSpace()) {
            m_pos++;
        }
    }

    QString m_src;
    int m_pos;
};

// Parser for expression grammar
class Parser {
public:
    Parser(const QString& expr, const QMap<QString, double>& vars)
        : m_lexer(expr), m_vars(vars), m_hasError(false)
    {
        advance();
    }

    double parse(QString& errorMsg) {
        if (m_current.type == TokenType::End) {
            errorMsg = "Empty expression";
            return 0.0;
        }

        double res = parseTernary();
        if (m_hasError) {
            errorMsg = m_errorMessage;
            return 0.0;
        }

        if (m_current.type != TokenType::End) {
            m_hasError = true;
            m_errorMessage = QString("Unexpected token '%1'").arg(m_current.text);
            errorMsg = m_errorMessage;
            return 0.0;
        }

        return res;
    }

private:
    void advance() {
        m_current = m_lexer.nextToken();
    }

    double parseTernary() {
        double cond = parseLogicalOr();
        if (!m_hasError && m_current.type == TokenType::Question) {
            advance(); // consume '?'
            double trueVal = parseTernary();
            if (m_hasError) return 0.0;
            if (m_current.type == TokenType::Colon) {
                advance(); // consume ':'
                double falseVal = parseTernary();
                if (m_hasError) return 0.0;
                return (std::abs(cond) > 1e-15) ? trueVal : falseVal;
            } else {
                m_hasError = true;
                m_errorMessage = "Missing ':' in ternary conditional operator (cond ? expr1 : expr2)";
                return 0.0;
            }
        }
        return cond;
    }

    double parseLogicalOr() {
        double val = parseLogicalAnd();
        while (!m_hasError && m_current.type == TokenType::PipePipe) {
            advance();
            double right = parseLogicalAnd();
            bool bVal = (std::abs(val) > 1e-15) || (std::abs(right) > 1e-15);
            val = bVal ? 1.0 : 0.0;
        }
        return val;
    }

    double parseLogicalAnd() {
        double val = parseEquality();
        while (!m_hasError && m_current.type == TokenType::AmpAmp) {
            advance();
            double right = parseEquality();
            bool bVal = (std::abs(val) > 1e-15) && (std::abs(right) > 1e-15);
            val = bVal ? 1.0 : 0.0;
        }
        return val;
    }

    double parseEquality() {
        double val = parseRelational();
        while (!m_hasError && (m_current.type == TokenType::EqualEqual || m_current.type == TokenType::ExclamationEqual)) {
            TokenType op = m_current.type;
            advance();
            double right = parseRelational();
            if (op == TokenType::EqualEqual) {
                val = (std::abs(val - right) < 1e-12) ? 1.0 : 0.0;
            } else {
                val = (std::abs(val - right) >= 1e-12) ? 1.0 : 0.0;
            }
        }
        return val;
    }

    double parseRelational() {
        double val = parseExpression();
        while (!m_hasError && (m_current.type == TokenType::Less ||
                               m_current.type == TokenType::LessEqual ||
                               m_current.type == TokenType::Greater ||
                               m_current.type == TokenType::GreaterEqual)) {
            TokenType op = m_current.type;
            advance();
            double right = parseExpression();
            if (op == TokenType::Less) {
                val = (val < right) ? 1.0 : 0.0;
            } else if (op == TokenType::LessEqual) {
                val = (val <= right) ? 1.0 : 0.0;
            } else if (op == TokenType::Greater) {
                val = (val > right) ? 1.0 : 0.0;
            } else if (op == TokenType::GreaterEqual) {
                val = (val >= right) ? 1.0 : 0.0;
            }
        }
        return val;
    }

    double parseExpression() {
        double val = parseTerm();
        while (!m_hasError && (m_current.type == TokenType::Plus || m_current.type == TokenType::Minus)) {
            TokenType op = m_current.type;
            advance();
            double right = parseTerm();
            if (op == TokenType::Plus) {
                val += right;
            } else {
                val -= right;
            }
        }
        return val;
    }

    double parseTerm() {
        double val = parsePower();
        while (!m_hasError && (m_current.type == TokenType::Star || m_current.type == TokenType::Slash)) {
            TokenType op = m_current.type;
            advance();
            double right = parsePower();
            if (op == TokenType::Star) {
                val *= right;
            } else {
                if (std::abs(right) < 1e-15) {
                    m_hasError = true;
                    m_errorMessage = "#DIV/0!";
                    return 0.0;
                }
                val /= right;
            }
        }
        return val;
    }

    double parsePower() {
        double val = parseUnary();
        if (!m_hasError && m_current.type == TokenType::Caret) {
            advance();
            double right = parsePower(); // right-associative
            val = std::pow(val, right);
        }
        return val;
    }

    double parseUnary() {
        if (m_current.type == TokenType::Plus) {
            advance();
            return parseUnary();
        }
        if (m_current.type == TokenType::Minus) {
            advance();
            return -parseUnary();
        }
        if (m_current.type == TokenType::Exclamation) {
            advance();
            double val = parseUnary();
            return (std::abs(val) < 1e-15) ? 1.0 : 0.0;
        }
        return parsePrimary();
    }

    double parsePrimary() {
        if (m_hasError) return 0.0;

        if (m_current.type == TokenType::Number) {
            double val = m_current.numberValue;
            advance();
            return val;
        }

        if (m_current.type == TokenType::PercentVar) {
            QString name = m_current.text;
            advance();
            return lookupVar(name);
        }

        if (m_current.type == TokenType::LParen) {
            advance();
            double val = parseTernary();
            if (m_current.type == TokenType::RParen) {
                advance();
            } else {
                m_hasError = true;
                m_errorMessage = "Missing closing parenthesis";
            }
            return val;
        }

        if (m_current.type == TokenType::Identifier) {
            QString id = m_current.text;
            advance();

            // Function call
            if (m_current.type == TokenType::LParen) {
                advance();
                QVector<double> args;
                if (m_current.type != TokenType::RParen) {
                    args.append(parseTernary());
                    while (m_current.type == TokenType::Comma) {
                        advance();
                        args.append(parseTernary());
                    }
                }
                if (m_current.type == TokenType::RParen) {
                    advance();
                } else {
                    m_hasError = true;
                    m_errorMessage = "Missing ')' after function arguments";
                    return 0.0;
                }
                return evalFunction(id, args);
            }

            // Bare variable or constant
            QString idLower = id.toLower();
            if (idLower == "pi") return 3.14159265358979323846;
            if (idLower == "e")  return 2.71828182845904523536;
            if (idLower == "true") return 1.0;
            if (idLower == "false") return 0.0;

            return lookupVar(id);
        }

        m_hasError = true;
        m_errorMessage = QString("Syntax error near '%1'").arg(m_current.text);
        return 0.0;
    }

    double lookupVar(const QString& name) {
        // Case-insensitive lookup
        for (auto it = m_vars.begin(); it != m_vars.end(); ++it) {
            if (it.key().compare(name, Qt::CaseInsensitive) == 0) {
                return it.value();
            }
        }
        m_hasError = true;
        m_errorMessage = QString("#UNDEFINED: %1").arg(name);
        return 0.0;
    }

    double evalFunction(const QString& name, const QVector<double>& args) {
        QString fn = name.toLower();

        // 1-argument trig
        if (fn == "sin") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "sin expects 1 argument"; return 0.0; }
            return std::sin(args[0]);
        }
        if (fn == "cos") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "cos expects 1 argument"; return 0.0; }
            return std::cos(args[0]);
        }
        if (fn == "tan") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "tan expects 1 argument"; return 0.0; }
            return std::tan(args[0]);
        }
        if (fn == "asin") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "asin expects 1 argument"; return 0.0; }
            if (args[0] < -1.0 || args[0] > 1.0) { m_hasError = true; m_errorMessage = "#NUM!"; return 0.0; }
            return std::asin(args[0]);
        }
        if (fn == "acos") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "acos expects 1 argument"; return 0.0; }
            if (args[0] < -1.0 || args[0] > 1.0) { m_hasError = true; m_errorMessage = "#NUM!"; return 0.0; }
            return std::acos(args[0]);
        }
        if (fn == "atan") {
            if (args.size() == 1) return std::atan(args[0]);
            if (args.size() == 2) return std::atan2(args[0], args[1]);
            m_hasError = true; m_errorMessage = "atan expects 1 or 2 arguments"; return 0.0;
        }
        if (fn == "atan2") {
            if (args.size() != 2) { m_hasError = true; m_errorMessage = "atan2 expects 2 arguments (y, x)"; return 0.0; }
            return std::atan2(args[0], args[1]);
        }

        // Exp/log
        if (fn == "exp") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "exp expects 1 argument"; return 0.0; }
            return std::exp(args[0]);
        }
        if (fn == "ln" || fn == "log") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "ln/log expects 1 argument"; return 0.0; }
            if (args[0] <= 0.0) { m_hasError = true; m_errorMessage = "#NUM!"; return 0.0; }
            return std::log(args[0]);
        }
        if (fn == "log10") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "log10 expects 1 argument"; return 0.0; }
            if (args[0] <= 0.0) { m_hasError = true; m_errorMessage = "#NUM!"; return 0.0; }
            return std::log10(args[0]);
        }
        if (fn == "log2") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "log2 expects 1 argument"; return 0.0; }
            if (args[0] <= 0.0) { m_hasError = true; m_errorMessage = "#NUM!"; return 0.0; }
            return std::log2(args[0]);
        }
        if (fn == "pow") {
            if (args.size() != 2) { m_hasError = true; m_errorMessage = "pow expects 2 arguments"; return 0.0; }
            return std::pow(args[0], args[1]);
        }

        // Roots
        if (fn == "sqrt") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "sqrt expects 1 argument"; return 0.0; }
            if (args[0] < 0.0) { m_hasError = true; m_errorMessage = "#NUM!"; return 0.0; }
            return std::sqrt(args[0]);
        }
        if (fn == "cbrt") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "cbrt expects 1 argument"; return 0.0; }
            return std::cbrt(args[0]);
        }

        // Round / min / max / abs
        if (fn == "abs") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "abs expects 1 argument"; return 0.0; }
            return std::abs(args[0]);
        }
        if (fn == "floor") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "floor expects 1 argument"; return 0.0; }
            return std::floor(args[0]);
        }
        if (fn == "ceil") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "ceil expects 1 argument"; return 0.0; }
            return std::ceil(args[0]);
        }
        if (fn == "round") {
            if (args.size() != 1) { m_hasError = true; m_errorMessage = "round expects 1 argument"; return 0.0; }
            return std::round(args[0]);
        }
        if (fn == "min") {
            if (args.size() < 2) { m_hasError = true; m_errorMessage = "min expects at least 2 arguments"; return 0.0; }
            double m = args[0];
            for (int i = 1; i < args.size(); ++i) { if (args[i] < m) m = args[i]; }
            return m;
        }
        if (fn == "max") {
            if (args.size() < 2) { m_hasError = true; m_errorMessage = "max expects at least 2 arguments"; return 0.0; }
            double m = args[0];
            for (int i = 1; i < args.size(); ++i) { if (args[i] > m) m = args[i]; }
            return m;
        }
        if (fn == "fmod") {
            if (args.size() != 2) { m_hasError = true; m_errorMessage = "fmod expects 2 arguments"; return 0.0; }
            if (std::abs(args[1]) < 1e-15) { m_hasError = true; m_errorMessage = "#DIV/0!"; return 0.0; }
            return std::fmod(args[0], args[1]);
        }

        m_hasError = true;
        m_errorMessage = QString("Unknown function '%1'").arg(name);
        return 0.0;
    }

    Lexer m_lexer;
    Token m_current;
    const QMap<QString, double>& m_vars;
    bool m_hasError;
    QString m_errorMessage;
};

const QSet<QString>& getKnownFunctions() {
    static const QSet<QString> funcs = {
        "sin", "cos", "tan", "asin", "acos", "atan", "atan2",
        "exp", "ln", "log", "log10", "log2", "pow",
        "sqrt", "cbrt", "abs", "floor", "ceil", "round",
        "min", "max", "fmod", "pi", "e", "true", "false"
    };
    return funcs;
}

} // anonymous namespace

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
