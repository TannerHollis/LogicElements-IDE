#include "stdafx.h"
#include "HdlLanguage.h"
#include <QtCore/QHash>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <algorithm>

// Note: Hdl::format() is implemented in HdlLanguage_Format.cpp.

namespace Hdl {

namespace {

bool startsWord(QChar c) { return (c.unicode() < 128 && c.isLetter()) || c == '_'; }
bool isDigit(QChar c) { return c >= '0' && c <= '9'; }
bool inWord(QChar c) { return startsWord(c) || isDigit(c); }

QVector<Token> withoutComments(const QVector<Token>& all)
{
    QVector<Token> code;
    for (const Token& t : all) {
        if (!t.isComment()) code.append(t);
    }
    return code;
}

bool isType(const Token& t) { return t.kind == TokenKind::Word && typeNames().contains(t.text); }

bool isName(const Token& t)
{
    return t.kind == TokenKind::Word && !keywords().contains(t.text) && !typeNames().contains(t.text);
}

/// The index of the bracket that closes the one at `i`, or the end.
int closing(const QVector<Token>& t, int i)
{
    int depth = 0;
    for (; i < t.size(); ++i) {
        if (t[i].is("(") || t[i].is("{") || t[i].is("[")) ++depth;
        else if ((t[i].is(")") || t[i].is("}") || t[i].is("]")) && --depth <= 0) return i;
    }
    return i;
}

/// Where the statement or block that starts at `i` ends: past its last token.
int afterStatement(const QVector<Token>& t, int i)
{
    for (; i < t.size(); ++i) {
        if (t[i].is(";")) return i + 1;
        if (t[i].is("}")) return i;
        if (t[i].is("{")) return std::min(closing(t, i) + 1, static_cast<int>(t.size()));
        if (t[i].is("(") || t[i].is("[")) i = closing(t, i);
    }
    return static_cast<int>(t.size());
}

/// Where token `i` ends in the text, or the end of the text.
int endOf(const QVector<Token>& t, int i, int end) { return i >= 0 && i < t.size() ? t[i].to : end; }

Symbol plain(SymbolKind kind, const QString& name, const QString& doc, const QString& type = QString())
{
    Symbol s;
    s.kind = kind;
    s.name = name;
    s.type = type;
    s.doc = doc;
    return s;
}

Symbol fromBuiltin(const Function& f)
{
    Symbol s = plain(SymbolKind::Builtin, f.name, f.doc, f.result);
    s.parameters = f.parameters;
    return s;
}

QVector<Symbol> members()
{
    return {plain(SymbolKind::Member, "real", "Real part.", "float"),
            plain(SymbolKind::Member, "imag", "Imaginary part.", "float"),
            plain(SymbolKind::Member, "mag", "Magnitude.", "float"),
            plain(SymbolKind::Member, "angle", "Angle, in radians.", "float")};
}

QString keywordDoc(const QString& word)
{
    static const QHash<QString, QString> docs = {
        {"reg", "A register: it keeps its value between scans. Reading it gives the value from the start of the scan."},
        {"retain", "Goes before reg: the board keeps the register through a power cycle, as a register with Retentive ticked. Write retain reg bool held = false;."},
        {"wire", "A value that is worked out again in every scan. This is what a variable is without a keyword."},
        {"if", "Chooses between values. Both branches are evaluated, and the condition selects the result."},
        {"else", "What applies when the condition of the if is false."},
        {"for", "Repeats a statement. The bounds have to be constants, because the compiler unrolls the loop."},
        {"return", "Gives back the result of a function."},
        {"true", "The bool value 1."},
        {"false", "The bool value 0."},
        {"bool", "True or false."},
        {"int", "A whole number of 32 bits, with a sign."},
        {"float", "A single-precision number of 32 bits."},
        {"complex", "Two floats, for a phasor. Write complex(real, imag) to make one."},
        {"void", "The type of a function without a result."}};
    return docs.value(word);
}

bool visibleAt(const Symbol& s, int position)
{
    return s.visibleFrom <= position && (s.visibleTo < 0 || position <= s.visibleTo);
}

} // namespace

// --- Words ------------------------------------------------------------------

const QStringList& keywords()
{
    static const QStringList words = {"retain", "reg", "wire", "if", "else", "for", "return", "true", "false"};
    return words;
}

const QStringList& typeNames()
{
    static const QStringList words = {"bool", "int", "float", "complex", "void"};
    return words;
}

const QVector<Function>& builtins()
{
    static const QVector<Function> all = {
        {"abs", "float", {"value"}, "Absolute value. Of a complex number, its magnitude."},
        {"min", "float", {"a", "b"}, "The smaller of two values."},
        {"max", "float", {"a", "b"}, "The larger of two values."},
        {"clamp", "float", {"value", "low", "high"}, "The value, kept between two limits."},
        {"sqrt", "float", {"value"}, "Square root."},
        {"pow", "float", {"base", "exponent"}, "The base raised to a power."},
        {"exp", "float", {"value"}, "e raised to a power."},
        {"log", "float", {"value"}, "Natural logarithm. ln is the same."},
        {"ln", "float", {"value"}, "Natural logarithm."},
        {"log10", "float", {"value"}, "Logarithm to base 10."},
        {"sin", "float", {"angle"}, "Sine of an angle in radians."},
        {"cos", "float", {"angle"}, "Cosine of an angle in radians."},
        {"tan", "float", {"angle"}, "Tangent of an angle in radians."},
        {"asin", "float", {"value"}, "Arcsine, in radians."},
        {"acos", "float", {"value"}, "Arccosine, in radians."},
        {"atan", "float", {"value"}, "Arctangent, in radians."},
        {"atan2", "float", {"y", "x"}, "Angle of the point (x, y), in radians, in all four quadrants."},
        {"rect2complex", "complex", {"real", "imag"}, "A complex number from its real and imaginary parts."},
        {"polar2complex", "complex", {"magnitude", "angle"}, "A complex number from its magnitude and its angle in radians."},
        {"complex", "complex", {"real", "imag"}, "A complex number from its real and imaginary parts."}};
    return all;
}

QString Symbol::detail() const
{
    const QString sized = arraySize > 0 ? QStringLiteral("%1[%2]").arg(type).arg(arraySize) : type;
    switch (kind) {
    case SymbolKind::Input: return sized + " input";
    case SymbolKind::Output: return sized + " output";
    case SymbolKind::Variable: return sized + " variable";
    case SymbolKind::Register: return "reg " + sized;
    case SymbolKind::Function:
    case SymbolKind::Builtin: return QStringLiteral("(%1) %2").arg(parameters.join(", "), type);
    case SymbolKind::Keyword: return QStringLiteral("keyword");
    case SymbolKind::Type: return QStringLiteral("type");
    default: return sized;
    }
}

QVector<Token> tokenize(const QString& code)
{
    static const QStringList longOnes = {"<<=", ">>=", "++", "--", "+=", "-=", "*=", "/=", "&=", "|=", "^=",
                                         "==", "!=", "<=", ">=", "&&", "||", "<<", ">>"};
    QVector<Token> tokens;
    const int size = static_cast<int>(code.size());
    const auto at = [&](int i) { return i < size ? code[i] : QChar(' '); };
    int i = 0;
    while (i < size) {
        const QChar c = code[i];
        if (c.isSpace()) {
            ++i;
            continue;
        }
        Token t;
        t.from = i;
        if (c == '/' && at(i + 1) == '/') {
            t.kind = TokenKind::LineComment;
            while (i < size && code[i] != '\n') ++i;
        } else if (c == '/' && at(i + 1) == '*') {
            t.kind = TokenKind::BlockComment;
            const qsizetype end = code.indexOf("*/", i + 2);
            t.complete = end >= 0;
            i = t.complete ? static_cast<int>(end) + 2 : size;
        } else if (startsWord(c)) {
            t.kind = TokenKind::Word;
            while (i < size && inWord(code[i])) ++i;
        } else if (isDigit(c) || (c == '.' && isDigit(at(i + 1)))) {
            t.kind = TokenKind::Number;
            const bool prefixed = c == '0' && QStringLiteral("xXbB").contains(at(i + 1));
            ++i;
            while (i < size
                   && (inWord(code[i])
                       || (!prefixed
                           && (code[i] == '.' || ((code[i] == '+' || code[i] == '-') && code[i - 1].toLower() == 'e'))))) {
                ++i;
            }
        } else if (QStringLiteral("(){}[];,.").contains(c)) {
            t.kind = TokenKind::Punctuation;
            ++i;
        } else if (QStringLiteral("+-*/%&|^~!<>=?:").contains(c)) {
            t.kind = TokenKind::Operator;
            int length = 1;
            for (const QString& op : longOnes) {
                if (QStringView(code).sliced(i).startsWith(op)) {
                    length = static_cast<int>(op.size());
                    break;
                }
            }
            i += length;
        } else {
            ++i;
        }
        t.to = i;
        t.text = code.mid(t.from, t.to - t.from);
        tokens.append(t);
    }
    return tokens;
}

Token wordAt(const QString& code, int position)
{
    for (const Token& t : tokenize(code)) {
        if (t.from > position) break;
        if (t.kind == TokenKind::Word && position <= t.to) return t;
    }
    return {};
}

// --- Symbols ----------------------------------------------------------------

Symbol external(SymbolKind kind, const QString& name, const QString& type, const QString& doc)
{
    Symbol s = plain(kind, name.trimmed(), doc, type.section('[', 0, 0).trimmed().toLower());
    if (type.contains('[')) s.arraySize = type.section('[', 1).section(']', 0, 0).trimmed().toInt();
    return s;
}

QVector<Symbol> declared(const QString& code)
{
    const QVector<Token> t = withoutComments(tokenize(code));
    const int end = static_cast<int>(code.size()) + 1;
    QVector<Symbol> symbols;
    QVector<int> scopes{end}; // where each open block ends
    int loopHead = -1; // the head of a loop ends at this token,
    int loopUntil = -1; // and what it declares lives until this position
    for (int i = 0; i < t.size(); ++i) {
        if (t[i].is("{")) {
            scopes.append(endOf(t, closing(t, i), end) - 1);
        } else if (t[i].is("}") && scopes.size() > 1) {
            scopes.removeLast();
        } else if (t[i].is("for") && i + 1 < t.size() && t[i + 1].is("(")) {
            loopHead = closing(t, i + 1);
            loopUntil = endOf(t, afterStatement(t, loopHead + 1) - 1, end);
        }

        const bool storage = t[i].is("reg") || t[i].is("wire");
        if (!storage && !isType(t[i])) continue;
        int j = storage ? i + 1 : i;
        Symbol s;
        s.kind = t[i].is("reg") ? SymbolKind::Register : SymbolKind::Wire;
        s.type = QStringLiteral("bool"); // as the compiler does for "reg x"
        if (j < t.size() && isType(t[j])) s.type = t[j++].text;
        const auto takeSize = [&] {
            if (j + 2 < t.size() && t[j].is("[") && t[j + 2].is("]")) {
                s.arraySize = t[j + 1].text.toInt();
                j += 3;
            }
        };
        takeSize();
        if (j >= t.size() || !isName(t[j])) continue;
        s.name = t[j].text;
        s.declaredAt = t[j].from;
        ++j;
        if (!storage && j < t.size() && t[j].is("(")) {
            s.kind = SymbolKind::Function;
            const int close = closing(t, j);
            const int bodyEnd = endOf(t, afterStatement(t, close + 1) - 1, end);
            for (int p = j + 1; p < close; ++p) {
                if (!isType(t[p])) continue;
                Symbol parameter;
                parameter.kind = SymbolKind::Parameter;
                parameter.type = t[p].text;
                if (p + 3 < close && t[p + 1].is("[")) {
                    parameter.arraySize = t[p + 2].text.toInt();
                    p += 3;
                }
                if (p + 1 >= close || !isName(t[p + 1])) continue;
                ++p;
                parameter.name = t[p].text;
                parameter.declaredAt = t[p].from;
                parameter.visibleFrom = t[p].to;
                parameter.visibleTo = bodyEnd;
                s.parameters << parameter.type + " " + parameter.name;
                symbols.append(parameter);
            }
            symbols.append(s); // a function can be used before it is defined
            i = close;
            continue;
        }
        takeSize();
        // It can be used after its own declaration, so "float a = " does not offer a.
        int stop = j;
        while (stop < t.size() && !t[stop].is(";") && !t[stop].is(")") && !t[stop].is("{") && !t[stop].is("}")) {
            stop = t[stop].is("(") ? closing(t, stop) + 1 : stop + 1;
        }
        s.visibleFrom = endOf(t, stop, end);
        s.visibleTo = i < loopHead ? loopUntil : scopes.last();
        symbols.append(s);
        i = j - 1;
    }
    return symbols;
}

bool lookUp(const QString& code, int position, const QString& name, const Context& context, Symbol* found)
{
    const QVector<Symbol> own = declared(code);
    const Symbol* best = nullptr;
    for (const Symbol& s : own) {
        if (s.name != name) continue;
        if (s.declaredAt <= position && position <= s.declaredAt + s.name.size()) { // on the declaration itself
            best = &s;
            break;
        }
        if (visibleAt(s, position) && (!best || s.declaredAt > best->declaredAt)) best = &s;
    }
    if (best) {
        *found = *best;
        return true;
    }
    for (const Symbol& s : context.symbols) {
        if (s.name == name) {
            *found = s;
            return true;
        }
    }
    for (const Function& f : builtins()) {
        if (f.name == name && !typeNames().contains(name)) {
            *found = fromBuiltin(f);
            return true;
        }
    }
    if (keywords().contains(name) || typeNames().contains(name)) {
        *found = plain(keywords().contains(name) ? SymbolKind::Keyword : SymbolKind::Type, name, keywordDoc(name));
        return true;
    }
    return false;
}

// --- Completion -------------------------------------------------------------

Completions complete(const QString& code, int position, const Context& context, bool forced)
{
    Completions result;
    position = std::clamp(position, 0, static_cast<int>(code.size()));
    result.start = position;
    while (result.start > 0 && inWord(code[result.start - 1])) --result.start;
    const QString typed = code.mid(result.start, position - result.start);
    if (!typed.isEmpty() && isDigit(typed[0])) return result; // a number

    QVector<Token> before;
    for (const Token& t : tokenize(code)) {
        if (t.from >= result.start) break;
        if (t.isComment()) {
            // At the end of a line comment, more text would still belong to it.
            if (t.kind == TokenKind::LineComment ? position <= t.to : position < t.to || !t.complete) return result;
            continue;
        }
        before.append(t);
    }
    const Token last = before.isEmpty() ? Token{} : before.last();
    if (last.kind == TokenKind::Number && last.to >= result.start) return result; // "1." is not a member

    if (last.is(".")) {
        // Only a variable has members: a complex one, or an element of an array of them.
        int i = static_cast<int>(before.size()) - 2;
        bool indexed = false;
        if (i >= 0 && before[i].is("]")) {
            int depth = 0;
            for (; i >= 0; --i) {
                if (before[i].is("]")) ++depth;
                else if (before[i].is("[") && --depth == 0) break;
            }
            --i;
            indexed = true;
        }
        Symbol s;
        if (i >= 0 && isName(before[i]) && lookUp(code, before[i].to, before[i].text, context, &s)
            && s.type == QLatin1String("complex") && !s.isFunction() && (s.arraySize > 0) == indexed) {
            result.items = members();
        }
    } else if (!typed.isEmpty() || forced) {
        // After a type comes a new name, which nobody can guess.
        int i = static_cast<int>(before.size()) - 1;
        if (i >= 3 && before[i].is("]") && isType(before[i - 3])) i -= 3;
        if (i >= 0 && isType(before[i])) return result;
        const bool afterStorage = last.is("reg") || last.is("wire");
        const bool startsStatement = before.isEmpty() || last.is(";") || last.is("{") || last.is("}") || last.is(")") || last.is("else");
        const bool mayDeclare = startsStatement || last.is("(") || last.is(","); // also a parameter, or the counter of a loop

        if (!afterStorage) {
            QSet<QString> seen;
            const auto add = [&](const Symbol& s) {
                if (s.name.isEmpty() || seen.contains(s.name)) return;
                seen.insert(s.name);
                result.items.append(s);
            };
            QVector<Symbol> own = declared(code);
            std::reverse(own.begin(), own.end()); // the nearest first
            for (const Symbol& s : own) {
                if (visibleAt(s, result.start) && s.declaredAt != result.start) add(s);
            }
            for (const Symbol& s : context.symbols) add(s);
            for (const Function& f : builtins()) {
                if (f.name != QLatin1String("complex") || !mayDeclare) add(fromBuiltin(f));
            }
            for (const QString& word : keywords()) {
                const bool value = word == QLatin1String("true") || word == QLatin1String("false");
                if (value != startsStatement) add(plain(SymbolKind::Keyword, word, keywordDoc(word)));
            }
        }
        if (afterStorage || mayDeclare) {
            for (const QString& word : typeNames()) {
                if (word != QLatin1String("void") || (startsStatement && !afterStorage)) {
                    result.items.append(plain(SymbolKind::Type, word, keywordDoc(word)));
                }
            }
        }
    }

    result.items.erase(std::remove_if(result.items.begin(), result.items.end(),
                                      [&](const Symbol& s) { return !s.name.startsWith(typed, Qt::CaseInsensitive); }),
                       result.items.end());
    // What is written in the same case comes first. Otherwise, what is nearer does.
    std::stable_partition(result.items.begin(), result.items.end(), [&](const Symbol& s) { return s.name.startsWith(typed); });
    return result;
}

CallHint callAt(const QString& code, int position, const Context& context)
{
    CallHint hint;
    QVector<Token> before;
    for (const Token& t : tokenize(code)) {
        if (t.from >= position) break;
        if (t.isComment()) {
            if (t.kind == TokenKind::LineComment ? position <= t.to : position < t.to) return hint;
            continue;
        }
        before.append(t);
    }
    int depth = 0;
    for (int i = static_cast<int>(before.size()) - 1; i >= 0; --i) {
        const Token& t = before[i];
        if (t.is(";") || t.is("{") || t.is("}")) return hint;
        if (t.is(")") || t.is("]")) {
            ++depth;
        } else if (t.is("(") || t.is("[")) {
            if (depth > 0) {
                --depth;
                continue;
            }
            if (t.is("(") && i > 0 && before[i - 1].kind == TokenKind::Word) {
                const Token& name = before[i - 1];
                const bool definition = i > 1 && isType(before[i - 2]);
                Symbol s;
                if (name.is("complex")) s = fromBuiltin(builtins().last());
                else if (!isName(name) || definition || !lookUp(code, name.to, name.text, context, &s)) s = {};
                if (s.isFunction()) {
                    hint.valid = true;
                    hint.function = s;
                    return hint;
                }
            }
            hint.argument = 0; // brackets that only group, so look further out
        } else if (t.is(",") && depth == 0) {
            ++hint.argument;
        }
    }
    return hint;
}

// --- Messages of the compiler -----------------------------------------------

Problem locate(const QString& code, const QString& message, bool isError)
{
    Problem p;
    p.text = message.trimmed();
    p.isError = isError;
    const QVector<Token> tokens = withoutComments(tokenize(code));
    if (tokens.isEmpty()) return p;

    static const QRegularExpression place(QStringLiteral("at line (\\d+)(?::(\\d+))?"));
    if (const auto m = place.match(message); m.hasMatch()) {
        int from = 0;
        while (from < code.size() && code[from].isSpace()) ++from;
        for (int line = m.captured(1).toInt(); line > 1; --line) {
            const qsizetype next = code.indexOf('\n', from);
            if (next < 0) break;
            from = static_cast<int>(next) + 1;
        }
        const bool knowsColumn = !m.captured(2).isEmpty();
        from = std::min(from + (knowsColumn ? m.captured(2).toInt() - 1 : 0), static_cast<int>(code.size()));
        int i = 0;
        while (i < tokens.size() && tokens[i].to <= from) ++i;
        // What is missing belongs where the last thing ended, which is often on an earlier line.
        static const QRegularExpression missing(QStringLiteral("expected '[;)\\]}]'"));
        if (i > 0 && (i == tokens.size() || message.contains(missing))) --i;
        p.from = tokens[i].from;
        p.to = tokens[i].to;
        if (!knowsColumn) { // then the whole line
            const qsizetype lineEnd = code.indexOf('\n', p.from);
            for (const Token& t : tokens) {
                if (t.from >= p.from && (lineEnd < 0 || t.from < lineEnd)) p.to = t.to;
            }
        }
        return p;
    }

    static const QRegularExpression quoted(QStringLiteral("'\\.?([A-Za-z_][\\w.]*)'|\\b(\\w+)\\(\\)"));
    static const QRegularExpression element(QStringLiteral("_\\d+$")); // the compiler calls hist[2] hist_2
    for (auto it = quoted.globalMatch(message); it.hasNext();) {
        const auto m = it.next();
        const QString name = (m.captured(1).isEmpty() ? m.captured(2) : m.captured(1)).section('.', -1);
        for (const QString& wanted : {name, QString(name).remove(element)}) {
            for (const Token& t : tokens) {
                if (isName(t) && t.text == wanted) {
                    p.from = t.from;
                    p.to = t.to;
                    return p;
                }
            }
        }
    }
    return p;
}

// --- Loops ------------------------------------------------------------------

namespace {

constexpr double kMostRounds = 1024; // the compiler stops there

/// How often the loop with this head runs, at most.
double roundsOf(const QVector<Token>& t, int open, int close)
{
    double largest = 0;
    int part = 0;
    for (int k = open + 1; k < close; ++k) {
        if (t[k].is(";")) ++part;
        if (t[k].kind == TokenKind::Number) largest = std::max(largest, t[k].text.toDouble());
        const bool compared = t[k + 1].is("<") || t[k + 1].is("<=") || t[k + 1].is(">") || t[k + 1].is(">=") || t[k + 1].is("!=");
        if (part == 1 && isName(t[k]) && !compared) return kMostRounds; // up to the value of a variable
    }
    return std::clamp(largest + 1, 1.0, kMostRounds);
}

/// Adds up the statements from token `i`, and moves `i` past them.
double costOfStatement(const QVector<Token>& t, int& i, const QHash<QString, double>& functions, int depth)
{
    if (i >= t.size() || depth > 200) {
        i = static_cast<int>(t.size());
        return 0;
    }
    if (t[i].is("{")) {
        double sum = 1;
        ++i;
        while (i < t.size() && !t[i].is("}")) sum += costOfStatement(t, i, functions, depth + 1);
        ++i;
        return sum;
    }
    if (t[i].is("for") || t[i].is("if")) {
        const bool loop = t[i].is("for");
        const int close = closing(t, i + 1);
        if (close >= t.size()) {
            i = static_cast<int>(t.size());
            return 1;
        }
        const double rounds = loop ? roundsOf(t, i + 1, close) : 1;
        i = close + 1;
        double body = costOfStatement(t, i, functions, depth + 1);
        if (!loop && i < t.size() && t[i].is("else")) {
            ++i;
            body += costOfStatement(t, i, functions, depth + 1);
        }
        return 1 + rounds * body;
    }
    double sum = 1;
    for (; i < t.size() && !t[i].is(";") && !t[i].is("}") && !t[i].is("{"); ++i) sum += functions.value(t[i].text, 0);
    if (i < t.size() && t[i].is(";")) ++i;
    return sum;
}

} // namespace

double expandedStatements(const QString& code)
{
    const QVector<Token> t = withoutComments(tokenize(code));
    QHash<QString, double> functions;
    double sum = 0;
    for (int i = 0; i < t.size();) {
        const int start = i;
        if (i + 2 < t.size() && isType(t[i]) && isName(t[i + 1]) && t[i + 2].is("(")) {
            const QString name = t[i + 1].text;
            i = closing(t, i + 2) + 1;
            functions.insert(name, costOfStatement(t, i, functions, 0));
        } else {
            sum += costOfStatement(t, i, functions, 0);
        }
        if (i == start) ++i; // a stray bracket
    }
    return sum;
}

} // namespace Hdl
