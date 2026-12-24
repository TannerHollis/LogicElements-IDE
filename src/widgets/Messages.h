#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <functional>

class QWidget;

/**
 * The message boxes of the program: what it tells the user, and what it asks.
 *
 *   Messages::warn(this, "Import Module", "Failed to import module.");
 *   if (!Messages::askYesNo(this, "Delete Variable", "Delete variable 'x'?")) return;
 *
 * A test answers them with TestAnswers (test/TestSupport.h).
 */
namespace Messages {

enum class Icon { Information, Question, Warning, Error, Program };

/** A message box. The functions below make the usual ones. */
struct Message
{
    Icon icon = Icon::Information;
    QString title;
    QString text;
    /// "OK", "Yes", "No", "Save", "Discard" and "Cancel" are those of the system, any other text is a button of its own.
    /// The last one is also what Escape and closing the box mean.
    QStringList buttons{"OK"};
    QString defaultButton; ///< Empty for the first one
    QString details;       ///< Smaller, under the text
    QString name;          ///< The object name, for a box that something has to find
};

void inform(QWidget* parent, const QString& title, const QString& text);
void warn(QWidget* parent, const QString& title, const QString& text);
void error(QWidget* parent, const QString& title, const QString& text);
/** With the program's icon */
void about(QWidget* parent, const QString& title, const QString& text);

/** Yes or No. Escape is No. */
bool askYesNo(QWidget* parent, const QString& title, const QString& text, const QString& defaultButton = "No");
/** Yes or Cancel, for what can't be undone. Cancel is the default. */
bool askYesCancel(QWidget* parent, const QString& title, const QString& text, Icon icon = Icon::Warning);

enum class SaveChoice { Save, Discard, Cancel };
/** What to do with unsaved changes. Save is the default. */
SaveChoice askToSave(QWidget* parent, const QString& title, const QString& text, Icon icon = Icon::Warning);

/** Shows any message, and returns the text of the button that was chosen. */
QString ask(QWidget* parent, const Message& message);

/** Answers with the text of a button in place of the user, without a box. Any other text closes it. */
using Responder = std::function<QString(const Message& message)>;
/** Sets who answers, and returns who did before. Without one, the boxes show. */
Responder setResponder(Responder responder);

} // namespace Messages
