#include "stdafx.h"
#include "HdlLanguage.h"
#include <QtCore/QCoreApplication>
#include <algorithm>

namespace Hdl {

namespace {

constexpr int kIndent = 4;

QString trimmedRight(const QString& text)
{
    qsizetype n = text.size();
    while (n > 0 && text[n - 1].isSpace()) --n;
    return text.left(n);
}

/// The same code apart from its white space?
bool sameTokens(const QVector<Token>& a, const QVector<Token>& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Token& x, const Token& y) {
        return x.kind == y.kind && trimmedRight(x.text) == trimmedRight(y.text);
    });
}

/// What is wrong with the brackets, or nothing.
QString bracketProblem(const QString& code, const QVector<Token>& tokens)
{
    const auto tr = [](const char* text) { return QCoreApplication::translate("Hdl", text); };
    QVector<Token> open;
    for (const Token& t : tokens) {
        const int line = static_cast<int>(code.left(t.from).count('\n')) + 1;
        if (!t.complete) return tr("The comment on line %1 never ends.").arg(line);
        if (t.isComment()) continue;
        if (t.is("(") || t.is("[") || t.is("{")) {
            open.append(t);
        } else if (t.is(")") || t.is("]") || t.is("}")) {
            const char* opener = t.is(")") ? "(" : t.is("]") ? "[" : "{";
            if (open.isEmpty() || !open.last().is(opener)) return tr("The %1 on line %2 closes nothing.").arg(t.text).arg(line);
            open.removeLast();
        }
    }
    if (open.isEmpty()) return {};
    const int line = static_cast<int>(code.left(open.last().from).count('\n')) + 1;
    return tr("The %1 on line %2 is never closed.").arg(open.last().text).arg(line);
}

class Printer
{
public:
    Printer(const QString& code, const QVector<Token>& tokens)
        : m_code(code)
        , m_tokens(tokens)
    {
    }

    QString print()
    {
        for (m_at = 0; m_at < m_tokens.size(); ++m_at) {
            if (m_tokens[m_at].isComment()) comment();
            else token();
        }
        endLine();
        return joined();
    }

private:
    /// What is open around the current token. Only some of it moves the code to the right.
    struct Level
    {
        enum class Of { Block, If, Other } of; // Block is a block; the rest are bodies without brackets
        bool ofIf; // whether an else may follow
        bool indents;
    };
    struct Line
    {
        int indent{0};
        QString code;
        QString comment; // at its end
        bool blankBefore{false};
    };

    const Token& current() const { return m_tokens[m_at]; }

    int linesBefore(int i) const
    {
        const int from = i > 0 ? m_tokens[i - 1].to : 0;
        return static_cast<int>(QStringView(m_code).mid(from, m_tokens[i].from - from).count('\n'));
    }

    int depth() const
    {
        return static_cast<int>(std::count_if(m_levels.begin(), m_levels.end(), [](const Level& l) { return l.indents; }));
    }

    const Token* nextCode() const
    {
        for (int i = m_at + 1; i < m_tokens.size(); ++i) {
            if (!m_tokens[i].isComment()) return &m_tokens[i];
        }
        return nullptr;
    }

    void endLine()
    {
        if (!m_line.code.isEmpty() || !m_line.comment.isEmpty()) m_lines.append(m_line);
        m_line = {};
    }

    void startLine(int indent)
    {
        endLine();
        m_line.indent = indent;
        // One blank line stays, but not right inside a block.
        const bool afterOpen = m_lines.isEmpty() || (m_lines.last().code.endsWith('{') && m_lines.last().comment.isEmpty());
        m_line.blankBefore = linesBefore(m_at) > 1 && !afterOpen && !current().is("}");
    }

    void write(const QString& text, bool space)
    {
        if (space && !m_line.code.isEmpty()) m_line.code += ' ';
        m_line.code += text;
    }

    // --- Comments ---

    void comment()
    {
        const Token& t = current();
        const QString text = trimmedRight(t.text);
        const bool ownLine = linesBefore(m_at) > 0 || m_at == 0;
        if (t.kind == TokenKind::LineComment) {
            if (ownLine || (m_line.code.isEmpty() && m_lines.isEmpty())) {
                startLine(depth() + (m_inStatement ? 1 : 0));
                m_line.code = text;
            } else {
                // It belongs to the line before, even if that has been ended by now.
                Line& line = m_line.code.isEmpty() && !m_lines.isEmpty() ? m_lines.last() : m_line;
                if (!line.comment.isEmpty()) line.comment += ' ';
                line.comment += text;
            }
            endLine();
            m_breakNext = true;
            return;
        }
        if (ownLine || m_line.code.isEmpty()) startLine(depth() + (m_inStatement ? 1 : 0));
        write(text, true);
        m_afterBlockComment = true;
        const bool breaks = m_at + 1 < m_tokens.size() && linesBefore(m_at + 1) > 0;
        if (breaks) {
            endLine();
            m_breakNext = true;
        }
    }

    // --- Code ---

    void token()
    {
        const Token t = current();
        const bool authorBreaks = linesBefore(m_at) > 0;

        if (t.is("}")) {
            while (!m_levels.isEmpty() && m_levels.last().of != Level::Of::Block) m_levels.removeLast();
            const bool ofIf = !m_levels.isEmpty() && m_levels.last().ofIf;
            if (!m_levels.isEmpty()) m_levels.removeLast();
            if (m_last.is("{") && !m_line.code.isEmpty()) write("}", false); // nothing inside
            else {
                startLine(depth());
                write("}", false);
            }
            remember(t);
            finishStatement(ofIf);
            return;
        }

        if (m_body) { // the first token under an if, an else, or a for
            const bool elseIf = m_last.is("else") && t.is("if");
            if (t.is("{")) {
                openBlock(t, m_bodyOfIf);
                return;
            }
            if (!elseIf) {
                const bool newLine = authorBreaks || m_breakNext || m_line.code.isEmpty();
                m_levels.append({m_bodyOfIf ? Level::Of::If : Level::Of::Other, m_bodyOfIf, newLine});
                if (newLine) startLine(depth());
            }
            m_body = false;
            m_breakNext = false;
            put(t, true);
            return;
        }

        if (t.is("{")) {
            openBlock(t, false);
            return;
        }

        if (!m_inStatement) {
            if (t.is(";") && m_last.is("}")) { // as in "};"
                if (m_line.code.isEmpty() && !m_lines.isEmpty() && m_lines.last().comment.isEmpty()) {
                    m_line = m_lines.takeLast();
                }
                write(";", false);
                remember(t);
                return;
            }
            const bool elseAfterBlock = t.is("else") && m_last.is("}") && !m_breakNext && !m_line.code.isEmpty();
            const bool elseOnLine = t.is("else") && !authorBreaks && !m_breakNext && !m_line.code.isEmpty();
            const bool afterInlineComment = m_afterBlockComment && !m_breakNext && !m_line.code.isEmpty();
            if (!elseAfterBlock && !elseOnLine && !afterInlineComment) startLine(depth());
            m_breakNext = false;
            put(t, true);
            return;
        }

        // Inside a statement, the line breaks of the author stay, except before what closes something.
        const bool closes = t.is(";") || t.is(",") || t.is(")") || t.is("]");
        if (m_breakNext || (authorBreaks && !closes)) {
            startLine(depth() + 1);
            m_line.blankBefore = false;
            m_breakNext = false;
        }
        put(t, spaceBefore(t));
    }

    void openBlock(const Token& t, bool ofIf)
    {
        const bool attached = (m_last.is(")") || m_last.is("else")) && !m_breakNext && !m_line.code.isEmpty();
        if (!attached) startLine(depth());
        write("{", true);
        remember(t);
        m_levels.append({Level::Of::Block, ofIf, true});
        m_body = false;
        m_breakNext = false;
        m_inStatement = false;
        m_parens = 0;
    }

    /// Writes a token of a statement, and sees whether the statement ends with it or goes on with a body.
    void put(const Token& t, bool space)
    {
        const bool unary = isUnary(t);
        write(t.text, space);
        m_inStatement = true;
        if (t.is("if") || t.is("for")) {
            m_head = true;
            m_headOfIf = t.is("if");
            m_parens = 0;
        } else if (t.is("else")) {
            m_body = true;
            m_bodyOfIf = false;
            m_inStatement = false;
        } else if (t.is("(") || t.is("[")) {
            ++m_parens;
        } else if (t.is(")") || t.is("]")) {
            --m_parens;
            if (m_parens == 0 && m_head) {
                m_head = false;
                m_body = true;
                m_bodyOfIf = m_headOfIf;
                m_inStatement = false;
            }
        }
        remember(t);
        m_lastUnary = unary;
        if (t.is(";") && m_parens <= 0) finishStatement(false);
    }

    void remember(const Token& t)
    {
        m_last = t;
        m_lastUnary = false;
        m_afterBlockComment = false;
    }

    /// After a statement, the bodies without brackets around it end too, up to an if that goes on with else.
    void finishStatement(bool ofIf)
    {
        m_inStatement = false;
        m_head = false;
        m_parens = 0;
        const Token* next = nextCode();
        const bool elseFollows = next && next->is("else");
        if (ofIf && elseFollows) return;
        while (!m_levels.isEmpty() && m_levels.last().of != Level::Of::Block) {
            const bool waits = m_levels.last().ofIf && elseFollows;
            m_levels.removeLast();
            if (waits) break;
        }
    }

    bool isUnary(const Token& t) const
    {
        if (!t.is("-") && !t.is("+") && !t.is("!") && !t.is("~")) return false;
        if (!m_inStatement) return true;
        if (m_last.is("++") || m_last.is("--")) return false;
        return m_last.kind == TokenKind::Operator || m_last.is("(") || m_last.is("[") || m_last.is(",") || m_last.is(";") || m_last.is("return");
    }

    bool spaceBefore(const Token& t) const
    {
        if (m_afterBlockComment) return true;
        if (t.is(";") || t.is(",") || t.is(")") || t.is("]") || t.is(".") || t.is("[")) return false;
        if (m_last.is("(") || m_last.is("[") || m_last.is(".")) return false;
        if (m_lastUnary) return t.text.startsWith(m_last.text); // "- -x" must not turn into "--x"
        if (t.is("++") || t.is("--")) return m_last.kind == TokenKind::Operator || m_last.is(";") || m_last.is(",");
        if ((m_last.is("++") || m_last.is("--")) && t.kind == TokenKind::Word) return false;
        if (t.is("(")) {
            const bool call = m_last.kind == TokenKind::Word && !m_last.is("if") && !m_last.is("for") && !m_last.is("return");
            return !call && !m_last.is("]") && !m_last.is(")");
        }
        return true;
    }

    // --- The result ---

    QString joined()
    {
        // Comments at the ends of neighboring lines line up.
        for (int i = 0; i < m_lines.size();) {
            int end = i;
            qsizetype widest = 0;
            while (end < m_lines.size() && !m_lines[end].comment.isEmpty() && (end == i || !m_lines[end].blankBefore)) {
                widest = std::max(widest, m_lines[end].indent * kIndent + m_lines[end].code.size());
                ++end;
            }
            for (int k = i; k < end; ++k) {
                Line& line = m_lines[k];
                line.code += QString(widest - line.indent * kIndent - line.code.size() + 1, ' ') + line.comment;
            }
            i = std::max(end, i + 1);
        }
        QString text;
        for (const Line& line : m_lines) {
            if (line.blankBefore) text += '\n';
            text += QString(line.indent * kIndent, ' ') + trimmedRight(line.code) + '\n';
        }
        return text;
    }

    const QString& m_code;
    const QVector<Token>& m_tokens;
    int m_at{0};
    QVector<Line> m_lines;
    Line m_line;
    QVector<Level> m_levels;
    Token m_last; // the last token that isn't a comment
    bool m_lastUnary{false};
    bool m_afterBlockComment{false};
    bool m_inStatement{false};
    bool m_breakNext{false}; // a line comment ended the line
    int m_parens{0};
    bool m_head{false}; // between "if" or "for" and its closing bracket
    bool m_headOfIf{false};
    bool m_body{false}; // the body of an if, an else, or a for comes next
    bool m_bodyOfIf{false};
};

} // namespace

QString format(const QString& code, QString* error)
{
    if (error) error->clear();
    const QString source = QString(code).replace("\r\n", "\n");
    const QVector<Token> tokens = tokenize(source);
    if (tokens.isEmpty()) return code;
    if (const QString problem = bracketProblem(source, tokens); !problem.isEmpty()) {
        if (error) *error = problem;
        return code;
    }
    QString result = Printer(source, tokens).print();
    if (!sameTokens(tokens, tokenize(result))) {
        // The layout must never change what the code does, so nothing happens if it would.
        if (error) *error = QCoreApplication::translate("Hdl", "This code can't be formatted.");
        return code;
    }
    if (!source.endsWith('\n')) result.chop(1);
    return result;
}

} // namespace Hdl
