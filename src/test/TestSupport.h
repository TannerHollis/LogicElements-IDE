#pragma once

#include "../widgets/Messages.h"
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>

class NodeBase;

namespace LogicElements {

/**
 * A test. It's enough to write one: the program finds it, in any .cpp file of this folder.
 *
 *   TEST(WiresSnapToPins)
 *   {
 *       TEST_ASSERT(wire.end() == pin.pos(), "The wire ends at the pin");
 *   }
 *
 * Each starts without variables and custom elements, and with the default theme. The other settings stay as the test
 * before left them, and which one that is can change, so set what yours needs.
 */
#define TEST(name) \
    static void test##name(); \
    static const TestRegistration registration##name(#name, __FILE__, __LINE__, test##name); \
    static void test##name()

/** Counts and logs a check, and goes on if it fails. The message is worked out after the condition. */
#define TEST_ASSERT(condition, message) \
    do { \
        const bool testPassed_ = static_cast<bool>(condition); \
        checkTest(testPassed_, message, __FILE__, __LINE__); \
    } while (0)

struct TestRegistration
{
    TestRegistration(const char* name, const char* file, int line, void (*run)());
};

void checkTest(bool passed, const QString& message, const char* file, int line);
void logMessage(const QString& line);

/** Ends the names of files that a test writes, because several parts can run at once: "_2" in the second one */
QString partSuffix();

/**
 * Answers the message boxes while it lives, and keeps what they said:
 *
 *   TestAnswers user({"Cancel"});
 *   window.close();
 *   TEST_ASSERT(user.asked().contains("unsaved"), "It asks first");
 *
 * The answers are texts of buttons, in the order of the questions. A box with only OK needs none. A question without an
 * answer, or without that button, fails the test and is closed. So does any box while no TestAnswers lives.
 */
class TestAnswers
{
public:
    explicit TestAnswers(const QStringList& answers = {});
    ~TestAnswers();
    TestAnswers(const TestAnswers&) = delete;
    TestAnswers& operator=(const TestAnswers&) = delete;

    const QList<Messages::Message>& shown() const { return m_shown; }
    /** The text and details of the last box, or empty if there was none */
    QString asked() const { return m_shown.isEmpty() ? QString() : m_shown.last().text + "\n" + m_shown.last().details; }

private:
    QStringList m_answers;
    QList<Messages::Message> m_shown;
    Messages::Responder m_before;
};

/** A new node of an element that has a description */
NodeBase* specNode(const char* type);

} // namespace LogicElements
