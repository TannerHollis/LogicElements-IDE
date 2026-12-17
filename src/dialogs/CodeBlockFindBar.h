#pragma once

#include <QtGui/QTextDocument>
#include <QtWidgets/QFrame>

class CodeBlockTextEdit;
class QLabel;
class QLineEdit;
class QToolButton;

/**
 * @class CodeBlockFindBar
 * @brief Find, replace, and go to line, above an editor. Ctrl+F, Ctrl+H, Ctrl+G, and F3 in the editor use it. From Vail.
 */
class CodeBlockFindBar : public QFrame
{
    Q_OBJECT

public:
    enum class Mode { Find, Replace, Line };

    explicit CodeBlockFindBar(CodeBlockTextEdit* editor, QWidget* parent = nullptr);
    void open(Mode mode);
    void findNext(bool backward = false);
    bool replaceOne();
    int replaceAll(); // one undo step; returns how many

    QLineEdit* findEdit() const { return m_find; }
    QLineEdit* replaceEdit() const { return m_replace; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QTextDocument::FindFlags flags(bool backward = false) const;
    void updateCount();
    void leave();

    CodeBlockTextEdit* m_editor;
    QLineEdit* m_find;
    QLineEdit* m_replace;
    QLineEdit* m_line;
    QToolButton* m_matchCase;
    QToolButton* m_wholeWord;
    QLabel* m_count;
    QWidget* m_findRow;
    QWidget* m_replaceRow;
    QWidget* m_lineRow;
};
