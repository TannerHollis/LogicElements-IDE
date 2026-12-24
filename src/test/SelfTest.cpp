// Finds and runs the tests, and writes their results. The tests are in the other files of this folder.
#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeFactory.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "SelfTest.h"
#include "TestSupport.h"
#include <algorithm>
#include <iostream>
#include <tuple>
#include <vector>

namespace LogicElements {

namespace {

struct Test
{
    const char* name;
    QString file;
    int line;
    void (*run)();
};

// In a function, because the tests register themselves before main, in any order
std::vector<Test>& allTests()
{
    static std::vector<Test> tests;
    return tests;
}

int s_passed = 0;
int s_failed = 0;
QStringList s_logLines;
// LE_TEST_PART=k/n runs every n-th test from the k-th (1 to n), so n processes share the work.
// Each part writes files of its own: selftest_results_k.txt.
int s_part = 0, s_parts = 1;

/** Removes what the test before left, because that is another one in each part, and after a new test. */
void startAfresh()
{
    VariableManager::instance()->clearVariables();
    VariableManager::instance()->saveVariables(); // a window loads them
    for (const CustomNodeDefinition& node : NodeFactory::instance()->getRegisteredCustomNodes()) NodeFactory::instance()->unregisterCustomNode(node.typeId);
    ThemeManager* themes = ThemeManager::instance();
    if (themes->currentThemeId() != themes->defaultTheme().id) themes->applyTheme(themes->defaultTheme().id);
}

void runTest(const Test& test)
{
    logMessage(QString("\n=== %1: %2 ===").arg(test.file, test.name));
    startAfresh();
    try {
        test.run();
    } catch (const std::exception& ex) {
        logMessage(QString("  [EXCEPTION] %1 threw std::exception: %2").arg(test.name, ex.what()));
        ++s_failed;
    } catch (...) {
        logMessage(QString("  [EXCEPTION] %1 threw unknown exception").arg(test.name));
        ++s_failed;
    }
}

} // namespace

TestRegistration::TestRegistration(const char* name, const char* file, int line, void (*run)())
{
    allTests().push_back({name, QFileInfo(QString::fromUtf8(file)).fileName(), line, run});
}

QString partSuffix() { return s_parts > 1 ? QString("_%1").arg(s_part + 1) : QString(); }

void logMessage(const QString& line)
{
    std::cout << line.toStdString() << std::endl;
    s_logLines.append(line);
}

void checkTest(bool passed, const QString& message, const char* file, int line)
{
    if (passed) {
        ++s_passed;
        logMessage("  [PASS] " + message);
        return;
    }
    ++s_failed;
    const QString failure = QString("  [FAIL] %1:%2: ").arg(QFileInfo(QString::fromUtf8(file)).fileName()).arg(line) + message;
    std::cerr << failure.toStdString() << std::endl;
    s_logLines.append(failure);
}

TestAnswers::TestAnswers(const QStringList& answers) : m_answers(answers)
{
    m_before = Messages::setResponder([this](const Messages::Message& message) {
        m_shown << message;
        if (message.buttons.size() < 2) return message.buttons.value(0);
        const QString answer = m_answers.isEmpty() ? QString() : m_answers.takeFirst();
        if (!message.buttons.contains(answer))
            checkTest(false, QString("'%1' was answered with '%2', and has: %3").arg(message.text, answer, message.buttons.join(", ")), __FILE__, __LINE__);
        return answer;
    });
}

TestAnswers::~TestAnswers() { Messages::setResponder(m_before); }

NodeBase* specNode(const char* type)
{
    return new SpecNode(*ElementSpecs::find(type));
}

int runSelfTests()
{
    QTemporaryDir testUserDataDir;
    if (testUserDataDir.isValid()) {
        qputenv("LOGICELEMENTS_USER_DIR", testUserDataDir.path().toUtf8());
    }
    const QStringList part = qEnvironmentVariable("LE_TEST_PART").split('/');
    if (part.size() == 2 && part[1].toInt() > 1 && part[0].toInt() >= 1 && part[0].toInt() <= part[1].toInt()) {
        s_part = part[0].toInt() - 1;
        s_parts = part[1].toInt();
    }
    const QString resultFile = "selftest_results" + partSuffix() + ".txt";
    QFile::remove(resultFile);
    logMessage("============================================================");
    logMessage(" LogicElementsIDE Self-Test & Automated Verification Suite");
    logMessage("============================================================");

    // A box that no test expects would wait forever
    Messages::setResponder([](const Messages::Message& message) {
        checkTest(false, QString("No answer for the message box '%1': %2").arg(message.title, message.text), __FILE__, __LINE__);
        return QString();
    });

    // The same order on every computer
    std::vector<Test>& tests = allTests();
    std::sort(tests.begin(), tests.end(), [](const Test& a, const Test& b) { return std::tie(a.file, a.line) < std::tie(b.file, b.line); });
    for (size_t i = s_part; i < tests.size(); i += s_parts) runTest(tests[i]);

    logMessage("\n------------------------------------------------------------");
    logMessage(QString(" Test Summary: %1/%2 passed (%3 failed)").arg(s_passed).arg(s_passed + s_failed).arg(s_failed));
    logMessage("============================================================");

    QFile outFile(resultFile);
    if (outFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream stream(&outFile);
        for (const QString& l : s_logLines) {
            stream << l << "\n";
        }
    }
    return s_failed == 0 ? 0 : 1;
}

} // namespace LogicElements
