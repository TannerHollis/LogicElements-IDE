#pragma once

#include <QtCore/QString>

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

/** A new node of an element that has a description */
NodeBase* specNode(const char* type);

} // namespace LogicElements
