#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <functional>
#include "HdlLanguage.h"

class CodeBlockTextEdit;
class QFrame;
class QKeyEvent;
class QLabel;
class QListWidget;

/**
 * @class CodeBlockAssist
 * @brief Completion, parameter hints, hover help, and go to definition for an editor of code blocks.
 *
 * The popups are adapted from ScriptAssist in Vail. What they show comes from HdlLanguage, in this process, so it is there as
 * soon as a key is pressed.
 */
class CodeBlockAssist : public QObject
{
    Q_OBJECT

public:
    /// `context` gives the ports and variables that the code can use. It is asked each time.
    CodeBlockAssist(CodeBlockTextEdit* edit, std::function<Hdl::Context()> context);

    /// Show what can be written at the cursor. `forced` is for Ctrl+Space, which also works before anything is typed.
    void complete(bool forced = false);
    /// Write the selected row of the list.
    void accept();
    void hint();
    void hide();
    bool goToDefinition(int position);

    bool listVisible() const;
    QStringList listed() const; // what the list shows now
    QString hintText() const; // empty when hidden
    /// What the mouse shows over a position, or nothing.
    QString helpAt(int position) const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void afterTyping();
    void afterMoving();
    void describe();
    void moveRow(int rows);
    bool handleKey(QKeyEvent* key);
    void fitList();
    void putBeside(QWidget* popup, int position, bool above) const;
    void restyle();

    CodeBlockTextEdit* m_edit;
    std::function<Hdl::Context()> m_context;
    QFrame* m_list;
    QListWidget* m_rows;
    QLabel* m_doc;
    QLabel* m_hint;
    QVector<Hdl::Symbol> m_items;
    int m_start{0}; // where the word that is being completed starts
    bool m_typed{false}; // the text is changing because a key was pressed
    bool m_wantsHint{false}; // a bracket or comma was typed
    bool m_hinting{false}; // a hint is shown, so it follows the cursor
};
