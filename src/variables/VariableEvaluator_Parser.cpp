#include "stdafx.h"
#include "VariableParser.h"
#include <cmath>
#include <QtCore/QRegularExpression>
#include <QtCore/QStack>

namespace LogicElements {
namespace VariableInternal {

Lexer::Lexer(const QString& src)
    : m_src(src)
    , m_pos(0)
{
}

Token Lexer::nextToken()
{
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

void Lexer::skipWhitespace()
{
    while (m_pos < m_src.length() && m_src.at(m_pos).isSpace()) {
        m_pos++;
    }
}

Parser::Parser(const QString& expr, const QMap<QString, double>& vars)
    : m_lexer(expr)
    , m_vars(vars)
    , m_hasError(false)
{
    advance();
}

double Parser::parse(QString& errorMsg)
{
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

void Parser::advance()
{
    m_current = m_lexer.nextToken();
}

double Parser::parseTernary()
{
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

double Parser::parseLogicalOr()
{
    double val = parseLogicalAnd();
    while (!m_hasError && m_current.type == TokenType::PipePipe) {
        advance();
        double right = parseLogicalAnd();
        bool bVal = (std::abs(val) > 1e-15) || (std::abs(right) > 1e-15);
        val = bVal ? 1.0 : 0.0;
    }
    return val;
}

double Parser::parseLogicalAnd()
{
    double val = parseEquality();
    while (!m_hasError && m_current.type == TokenType::AmpAmp) {
        advance();
        double right = parseEquality();
        bool bVal = (std::abs(val) > 1e-15) && (std::abs(right) > 1e-15);
        val = bVal ? 1.0 : 0.0;
    }
    return val;
}

double Parser::parseEquality()
{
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

double Parser::parseRelational()
{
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

double Parser::parseExpression()
{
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

double Parser::parseTerm()
{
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

double Parser::parsePower()
{
    double val = parseUnary();
    if (!m_hasError && m_current.type == TokenType::Caret) {
        advance();
        double right = parsePower(); // right-associative
        val = std::pow(val, right);
    }
    return val;
}

double Parser::parseUnary()
{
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

double Parser::parsePrimary()
{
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

double Parser::lookupVar(const QString& name)
{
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

double Parser::evalFunction(const QString& name, const QVector<double>& args)
{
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

const QSet<QString>& getKnownFunctions()
{
    static const QSet<QString> funcs = {
        "sin", "cos", "tan", "asin", "acos", "atan", "atan2",
        "exp", "ln", "log", "log10", "log2", "pow",
        "sqrt", "cbrt", "abs", "floor", "ceil", "round",
        "min", "max", "fmod", "pi", "e", "true", "false"
    };
    return funcs;
}

} // namespace VariableInternal
} // namespace LogicElements
