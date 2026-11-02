#pragma once

#include <QtCore/QString>
#include <QtCore/QMap>
#include <QtCore/QSet>
#include <QtCore/QVector>

namespace LogicElements {
namespace VariableInternal {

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
    explicit Lexer(const QString& src);
    Token nextToken();

private:
    void skipWhitespace();
    QString m_src;
    int m_pos;
};

class Parser {
public:
    Parser(const QString& expr, const QMap<QString, double>& vars);
    double parse(QString& errorMsg);

private:
    void advance();
    double parseTernary();
    double parseLogicalOr();
    double parseLogicalAnd();
    double parseEquality();
    double parseRelational();
    double parseExpression();
    double parseTerm();
    double parsePower();
    double parseUnary();
    double parsePrimary();
    double lookupVar(const QString& name);
    double evalFunction(const QString& name, const QVector<double>& args);

    Lexer m_lexer;
    Token m_current;
    const QMap<QString, double>& m_vars;
    bool m_hasError;
    QString m_errorMessage;
};

const QSet<QString>& getKnownFunctions();

} // namespace VariableInternal
} // namespace LogicElements
