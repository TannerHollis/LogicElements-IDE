#include "stdafx.h"
#include "Messages.h"
#include <QtCore/QHash>
#include <QtGui/QIcon>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <utility>

namespace Messages {

namespace {

Responder& currentResponder()
{
    static Responder responder;
    return responder;
}

QPushButton* addButton(QMessageBox& box, const QString& text)
{
    static const QHash<QString, QMessageBox::StandardButton> standard{
        {"OK", QMessageBox::Ok},     {"Yes", QMessageBox::Yes},         {"No", QMessageBox::No},
        {"Save", QMessageBox::Save}, {"Discard", QMessageBox::Discard}, {"Cancel", QMessageBox::Cancel},
    };
    const auto it = standard.constFind(text);
    return it != standard.constEnd() ? box.addButton(it.value()) : box.addButton(text, QMessageBox::AcceptRole);
}

void setIcon(QMessageBox& box, Icon icon)
{
    switch (icon) {
    case Icon::Information: box.setIcon(QMessageBox::Information); break;
    case Icon::Question:    box.setIcon(QMessageBox::Question); break;
    case Icon::Warning:     box.setIcon(QMessageBox::Warning); break;
    case Icon::Error:       box.setIcon(QMessageBox::Critical); break;
    case Icon::Program:     box.setIconPixmap(box.windowIcon().pixmap(QSize(64, 64), box.devicePixelRatio())); break;
    }
}

} // namespace

QString ask(QWidget* parent, const Message& message)
{
    const QStringList buttons = message.buttons.isEmpty() ? QStringList{"OK"} : message.buttons;
    if (currentResponder()) {
        const QString answer = currentResponder()(message);
        return buttons.contains(answer) ? answer : buttons.last();
    }

    // Title and text after the parent: a title in the constructor comes before the frame is replaced
    QMessageBox box(parent);
    box.setObjectName(message.name);
    setIcon(box, message.icon);
    box.setWindowTitle(message.title);
    box.setText(message.text);
    box.setInformativeText(message.details);
    QHash<QAbstractButton*, QString> texts;
    QPushButton* last = nullptr;
    for (const QString& text : buttons) {
        last = addButton(box, text);
        texts.insert(last, text);
        if (text == (message.defaultButton.isEmpty() ? buttons.first() : message.defaultButton)) box.setDefaultButton(last);
    }
    box.setEscapeButton(last);
    box.exec();
    return texts.value(box.clickedButton(), buttons.last());
}

void inform(QWidget* parent, const QString& title, const QString& text) { ask(parent, {Icon::Information, title, text}); }
void warn(QWidget* parent, const QString& title, const QString& text) { ask(parent, {Icon::Warning, title, text}); }
void error(QWidget* parent, const QString& title, const QString& text) { ask(parent, {Icon::Error, title, text}); }
void about(QWidget* parent, const QString& title, const QString& text) { ask(parent, {Icon::Program, title, text}); }

bool askYesNo(QWidget* parent, const QString& title, const QString& text, const QString& defaultButton)
{
    return ask(parent, {Icon::Question, title, text, {"Yes", "No"}, defaultButton}) == "Yes";
}

bool askYesCancel(QWidget* parent, const QString& title, const QString& text, Icon icon)
{
    return ask(parent, {icon, title, text, {"Yes", "Cancel"}, "Cancel"}) == "Yes";
}

SaveChoice askToSave(QWidget* parent, const QString& title, const QString& text, Icon icon)
{
    const QString answer = ask(parent, {icon, title, text, {"Save", "Discard", "Cancel"}, "Save"});
    return answer == "Save" ? SaveChoice::Save : answer == "Discard" ? SaveChoice::Discard : SaveChoice::Cancel;
}

Responder setResponder(Responder responder)
{
    return std::exchange(currentResponder(), std::move(responder));
}

} // namespace Messages
