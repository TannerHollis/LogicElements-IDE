#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVector>

/**
 * @namespace Hdl
 * @brief What the editor knows about the HDL of code blocks: its words, its symbols, and its layout.
 *
 * Everything here works on text alone, without widgets, and follows the lexer and parser of the compiler (le_cb_lexer.h and
 * le_cb_parser.h in LogicElements). When the language gains a word or a function there, add it to HdlLanguage.cpp.
 */
namespace Hdl {

enum class TokenKind { Word, Number, Operator, Punctuation, LineComment, BlockComment, Other };

struct Token
{
    TokenKind kind{TokenKind::Other};
    int from{0};
    int to{0}; // past the last character
    QString text;
    bool complete{true}; // false for a block comment that never ends

    bool is(const char* what) const { return text == QLatin1String(what); }
    bool isComment() const { return kind == TokenKind::LineComment || kind == TokenKind::BlockComment; }
};

QVector<Token> tokenize(const QString& code);

/// Keywords, such as "reg" and "for".
const QStringList& keywords();
/// "bool", "int", "float", "complex", and "void".
const QStringList& typeNames();

/// A function that the compiler provides.
struct Function
{
    QString name;
    QString result;
    QStringList parameters;
    QString doc;
};
const QVector<Function>& builtins();

enum class SymbolKind { Input, Output, Variable, Register, Wire, Parameter, Function, Builtin, Keyword, Type, Member };

struct Symbol
{
    SymbolKind kind{SymbolKind::Wire};
    QString name;
    QString type; // of a function, its result
    int arraySize{0}; // 0 if it is not an array
    QStringList parameters;
    QString doc;
    int declaredAt{-1}; // where its name is declared in the code, or -1
    int visibleFrom{0}; // the part of the code that can use it
    int visibleTo{-1}; // -1 is the end

    bool isFunction() const { return kind == SymbolKind::Function || kind == SymbolKind::Builtin; }
    QString detail() const;
};

/// What a block can use besides what its own code declares.
struct Context
{
    QVector<Symbol> symbols; // ports and scoped variables
};

/// A port or variable whose type may carry an array size, such as "float[4]".
Symbol external(SymbolKind kind, const QString& name, const QString& type, const QString& doc = QString());

/// Every symbol that `code` declares.
QVector<Symbol> declared(const QString& code);
/// What `name` means at a position. The innermost declaration wins. False if it means nothing.
bool lookUp(const QString& code, int position, const QString& name, const Context& context, Symbol* found);

struct Completions
{
    int start{0}; // where the word that is being typed starts
    QVector<Symbol> items;
};

/// What can be written at a position. With `forced`, also where nothing has been typed yet.
Completions complete(const QString& code, int position, const Context& context, bool forced = false);

/// The call around a position, if it is inside the brackets of one.
struct CallHint
{
    bool valid{false};
    Symbol function;
    int argument{0}; // counting from 0
};
CallHint callAt(const QString& code, int position, const Context& context);

/// The word at a position, or an empty token.
Token wordAt(const QString& code, int position);

/// The code in its standard layout: four spaces for each level, one statement on a line, and spaces around operators. Comments,
/// single blank lines, and the line breaks inside long statements stay. Only white space ever changes: if the result would not
/// have the same tokens, or the code can't be read, `code` comes back as it was and `error` says why.
QString format(const QString& code, QString* error = nullptr);

/// Where something is wrong.
struct Problem
{
    int from{0};
    int to{0};
    QString text;
    bool isError{true};
};

/// Find the place that a message of the compiler is about: a line and column in it, or else a name in quotes. `code` is the
/// whole text of the editor. The compiler gets it without the white space around it. Without a place, from and to are 0.
Problem locate(const QString& code, const QString& message, bool isError);

/// About how many statements the compiler has to expand. Loops are unrolled, so a few words can ask for millions.
double expandedStatements(const QString& code);

} // namespace Hdl
