#include "stdafx.h"
#include "TestSupport.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardPanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../controllers/BoardController.h"
#include "../controllers/CompareController.h"
#include "../controllers/ProjectManager.h"
#include "../controllers/ProjectUndoController.h"
#include "../dialogs/CompareWindow.h"
#include "../history/JsonDifference.h"
#include "../history/ProjectHistory.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../panels/ConsolePanel.h"
#include "../panels/HistoryPanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QScopeGuard>
#include <QtCore/QSettings>
#include <QtCore/QTemporaryDir>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTreeWidget>

namespace LogicElements {

namespace {

QJsonValue json(const char* text) { return QJsonDocument::fromJson(QByteArray("[") + text + "]")[0]; }
QByteArray compact(const QJsonValue& value) { return QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact); }

/** A state with one number in it */
QJsonObject state(int number) { return {{"value", number}, {"same", "text"}}; }
QDateTime minute(int number) { return QDateTime(QDate(2026, 1, 1), QTime(8, 0)).addSecs(60 * number); }
HistoryStep step(const QString& action, int atMinute) { return {0, action, minute(atMinute), "Ann", "Main"}; }
HistoryPlace stepPlace(int index) { return {HistoryPlace::Kind::Step, index}; }
HistoryPlace markPlace(int index) { return {HistoryPlace::Kind::Mark, index}; }

QStringList titles(const ProjectHistory& history)
{
    QStringList lines;
    for (const HistoryPlace& place : history.timeline()) lines << history.titleOf(place);
    return lines;
}

/** Steps with the numbers 1 to 4, saved at 2 and at 4 */
ProjectHistory fourSteps()
{
    ProjectHistory history(state(0));
    for (int i = 1; i <= 4; ++i) {
        history.addStep(step(QString("Step %1").arg(i), 2 * i), state(i), 100);
        if (i % 2 == 0) history.addMark(minute(2 * i + 1), "Ben");
    }
    return history;
}

QJsonObject readProject(const QString& path) { return JsonSerializer::readFile(path).object(); }

/** The feeder relay, to change it */
QString copyOfFeeder(const QTemporaryDir& folder)
{
    const QString path = folder.filePath("Relay.lep");
    QFile::copy("examples/Feeder_Relay.lep", path);
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    return path;
}

NodeBase* firstNode(LogicElementsIDE& window) { return window.projectModel()->graphs().first()->nodes().first(); }

void moveFirstNode(LogicElementsIDE& window, qreal distance)
{
    window.projectUndoController()->recordUndoPreState();
    firstNode(window)->moveBy(distance, 0);
    window.projectUndoController()->commitUndoPostState("Move Item");
}

VariableDefinition* pickup(LogicElementsIDE& window)
{
    for (VariableDefinition* variable : window.projectModel()->variables()->getAllVariables()) if (variable->name() == "_51P1P") return variable;
    return nullptr;
}

} // namespace

TEST(HistoryDifferencesGoBothWays)
{
    const struct { const char* what; const char* before; const char* after; const char* change; } cases[] = {
        {"nothing", R"({"a":[1,{"b":2}]})", R"({"a":[1,{"b":2}]})", "null"},
        {"another value", R"({"a":1,"b":2})", R"({"a":1,"b":3})", R"(["{",{"b":["=",2,3]}])"},
        {"a new key", R"({"a":1})", R"({"a":1,"b":null})", R"(["{",{"b":["+",null]}])"},
        {"a key less", R"({"a":1,"b":2})", R"({"a":1})", R"(["{",{"b":["-",2]}])"},
        {"another kind", R"({"a":[1]})", R"({"a":{"b":1}})", R"(["{",{"a":["=",[1],{"b":1}]}])"},
        {"an item at the end", "[1,2]", "[1,2,3]", R"(["[",2,["+",3]])"},
        {"an item in the middle", "[1,2,3]", "[1,3]", R"(["[",1,["-",2],1])"},
        {"an element that moved", R"([{"id":"a","x":1},{"id":"b","x":1}])", R"([{"id":"a","x":1},{"id":"b","x":2}])", R"(["[",1,["{",{"x":["=",1,2]}]])"},
        {"one element less and one changed", R"([{"id":"a"},{"id":"b"},{"id":"c","x":1}])", R"([{"id":"b"},{"id":"c","x":2}])", R"(["[",["-",{"id":"a"}],1,["{",{"x":["=",1,2]}]])"},
        {"another order", R"([{"id":"a"},{"id":"b"},{"id":"c"}])", R"([{"id":"c"},{"id":"a"},{"id":"b"}])", nullptr},
        {"no items any more", "[1,2]", "[]", R"(["[",["-",1],["-",2]])"},
    };
    for (const auto& c : cases) {
        const QJsonValue before = json(c.before), after = json(c.after);
        // As a file brings it back
        const QJsonValue change = QJsonDocument::fromJson(compact(JsonDifference::between(before, after)))[0];
        if (c.change) TEST_ASSERT(change == json(c.change), QString("The change for %1 is %2").arg(c.what, QString(compact(change))));
        QJsonValue value = before;
        TEST_ASSERT(JsonDifference::apply(value, change, JsonDifference::Direction::Forward) && value == after, QString("Forward: %1").arg(c.what));
        TEST_ASSERT(JsonDifference::apply(value, change, JsonDifference::Direction::Back) && value == before, QString("Back: %1").arg(c.what));
    }
    QJsonValue other = json(R"({"a":1,"b":9})");
    const QJsonValue unchanged = other;
    const QJsonValue change = JsonDifference::between(json(R"({"a":1,"b":2})"), json(R"({"a":2,"b":3})"));
    TEST_ASSERT(!JsonDifference::apply(other, change, JsonDifference::Direction::Forward) && other == unchanged, "A change isn't made to another value");
    TEST_ASSERT(!JsonDifference::apply(other, json("[\"?\"]"), JsonDifference::Direction::Forward), "Nor one that nobody knows");
}

TEST(HistoryKeepsSavesWhenStepsGo)
{
    ProjectHistory history = fourSteps();
    TEST_ASSERT(titles(history) == QStringList({"Start", "Step 1", "Step 2", "Saved", "Step 3", "Step 4", "Saved"}), "Steps and saves in their order: " + titles(history).join(", "));
    TEST_ASSERT(!history.addMark(minute(20), "Ben") && history.marks().size() == 2, "Saving again without a change adds no mark");
    TEST_ASSERT(history.indexOf(markPlace(0)) == 2 && history.stateAt(markPlace(0)) == state(2), "A mark is a state of the steps");

    TEST_ASSERT(history.goTo(1) && history.state() == state(1) && history.steps().size() == 4, "Going back keeps what was undone");
    TEST_ASSERT(history.goTo(3) && history.state() == state(3) && !history.goTo(5) && history.index() == 3, "It leads forward again, but not further than there are steps");
    history.goTo(1);
    history.addStep(step("Another", 30), state(50), 100);
    TEST_ASSERT(history.steps().size() == 2 && history.index() == 2, "A change drops the undone steps");
    TEST_ASSERT(history.marks().size() == 2 && history.stateAt(markPlace(0)) == state(2) && history.stateAt(markPlace(1)) == state(4), "Their saves stay, with what they saved");
    TEST_ASSERT(history.indexOf(markPlace(0)) == -1 && history.indexOf(markPlace(1)) == -1, "But no steps lead to them any more");

    for (int i = 0; i < 20; ++i) history.addStep(step(QString("More %1").arg(i), 40 + i), state(100 + i), 10);
    TEST_ASSERT(history.steps().size() == 10 && history.steps().first().action == "More 10" && history.index() == 10, "The oldest steps go beyond the limit");
    TEST_ASSERT(history.goTo(0) && history.state() == state(109), "The rest leads back to where it starts");
    TEST_ASSERT(history.stateAt(markPlace(0)) == state(2) && history.stateAt(markPlace(1)) == state(4), "And the saves are still there");
    TEST_ASSERT(titles(history).mid(0, 4) == QStringList({"Saved", "Saved", "Start", "More 10"}), "Before the steps: " + titles(history).join(", "));
}

TEST(HistoryIsReadBack)
{
    ProjectHistory history = fourSteps();
    history.setNote(0, "As commissioned");
    history.goTo(3); // with one undone, and after the last save
    const QJsonObject saved = QJsonDocument::fromJson(QJsonDocument(history.toJson()).toJson()).object();
    QString error;
    ProjectHistory read = ProjectHistory::fromJson(saved, state(3), &error);
    TEST_ASSERT(error.isEmpty(), "A history can be read: " + error);
    TEST_ASSERT(titles(read) == titles(history) && read.index() == 3, "With its lines: " + titles(read).join(", "));
    TEST_ASSERT(read.titleOf(markPlace(0)) == "Saved: As commissioned" && read.authorOf(markPlace(0)) == "Ben" && read.authorOf(stepPlace(1)) == "Ann"
                && read.timeOf(stepPlace(1)) == minute(2) && read.steps().first().sheet == "Main", "Notes, authors, times, and sheets");
    TEST_ASSERT(read.toJson() == saved, "Writing it again changes nothing");
    TEST_ASSERT(read.stateAt(markPlace(1)) == state(4) && read.stateAt(stepPlace(0)) == state(0), "And with its states");
    TEST_ASSERT(read.toJson() == saved, "Also after reading them");
    TEST_ASSERT(read.goTo(4) && read.state() == state(4) && read.goTo(0) && read.state() == state(0), "Undo and redo go on");

    // The present state can read differently with another version of the program
    ProjectHistory settled = ProjectHistory::fromJson(saved, state(3));
    QJsonObject newer = state(3);
    newer["new"] = true;
    settled.settle(newer);
    TEST_ASSERT(settled.steps().size() == 4 && settled.state() == newer, "That is no step");
    TEST_ASSERT(settled.goTo(2) && settled.state() == state(2) && settled.goTo(4) && settled.state() == state(4), "And the steps around it still fit");

    const auto expectLost = [&](const QString& key, const QJsonValue& value, const QJsonObject& project, const QString& what) {
        QJsonObject changed = saved;
        changed[key] = value;
        QString why;
        const ProjectHistory lost = ProjectHistory::fromJson(changed, project, &why);
        TEST_ASSERT(!why.isEmpty() && lost.steps().isEmpty() && lost.marks().isEmpty() && lost.index() == 0 && lost.state() == project, what + ": " + why);
    };
    QString changes = saved["changes"].toString();
    changes[changes.size() / 2] = changes[changes.size() / 2] == 'A' ? 'B' : 'A';
    expectLost("changes", changes, state(3), "A damaged history starts again");
    expectLost("changes", QJsonValue(), state(3), "One without its changes too");
    expectLost("done", 9, state(3), "One that says it is after its end");
    expectLost("format", 99, state(3), "One of a newer program");
    expectLost("format", 1, state(7), "One of a project that something else has changed");
}

TEST(HistoryComesBackWithTheProject)
{
    // Only in the settings file of the tests, not in those of the user
    QSettings settings(AppSettings::settingsFilePath(), QSettings::IniFormat);
    const auto nameGone = qScopeGuard([&settings] { settings.remove("user/name"); });
    settings.setValue("user/name", "Ann Author");
    settings.sync();
    QTemporaryDir folder;
    const QString path = copyOfFeeder(folder);
    qreal start = 0;
    {
        LogicElementsIDE window;
        TEST_ASSERT(window.openProjectFile(path), "An old project without a history opens");
        const ProjectHistory& history = window.projectUndoController()->history();
        TEST_ASSERT(history.steps().isEmpty() && history.marks().size() == 1 && !window.projectModel()->isModified(), "It has one save, and nothing to undo");
        TEST_ASSERT(window.projectManager()->saveProject() && history.marks().size() == 1, "Saving it without a change adds none");

        start = firstNode(window)->x();
        moveFirstNode(window, 40);
        pickup(window)->setDefaultValue("7.5");
        window.projectUndoController()->recordOtherChanges(); // which a pause does
        TEST_ASSERT(history.steps().size() == 2 && history.steps().last().action == "Change Settings", "A variable is a step too");
        TEST_ASSERT(history.steps().first().author == "Ann Author" && history.steps().first().time.secsTo(QDateTime::currentDateTime()) < 60, "With who and when");
        window.projectModel()->setEd25519SecretKeyHex("c0ffee5ec2e7");
        TEST_ASSERT(window.projectManager()->saveProject() && history.marks().size() == 2, "This save is a mark");
        window.projectUndoController()->undo();
        TEST_ASSERT(window.projectModel()->ed25519SecretKeyHex() == "c0ffee5ec2e7", "Undo keeps the signing key, which no file has");
        window.projectUndoController()->redo();
        TEST_ASSERT(window.projectManager()->saveProject() && history.marks().size() == 2, "Undo and redo are no change to save");

        TEST_ASSERT(window.projectManager()->saveCopyWithoutHistory(folder.filePath("Clean.lep")), "A copy without history is saved");
        TEST_ASSERT(window.projectModel()->projectFilePath() == path && history.steps().size() == 2, "The project itself stays as it is");
    }
    const QJsonObject file = readProject(path), clean = readProject(folder.filePath("Clean.lep"));
    TEST_ASSERT(file["history"].isObject() && !clean.contains("history"), "Only the project has it");
    TEST_ASSERT(ProjectHistory::stateOf(file) == ProjectHistory::stateOf(clean), "Everything else is the same");
    TEST_ASSERT(!QJsonDocument(file).toJson().contains("c0ffee5ec2e7"), "The key isn't in the file");

    LogicElementsIDE window;
    TEST_ASSERT(window.openProjectFile(path), "The project opens again");
    ProjectUndoController* undo = window.projectUndoController();
    TEST_ASSERT(undo->history().steps().size() == 2 && undo->history().marks().size() == 2 && window.actions().undo->isEnabled(), "With its history");
    TEST_ASSERT(window.actions().undo->text() == "&Undo Change Settings" && !window.projectModel()->isModified(), "Which the menu shows: " + window.actions().undo->text());
    undo->undo();
    TEST_ASSERT(pickup(window) && pickup(window)->defaultValue().toString() != "7.5" && firstNode(window)->x() == start + 40, "Undo works across a restart");
    undo->undo();
    TEST_ASSERT(firstNode(window)->x() == start && !undo->canUndo(), "Back to where it began");
    undo->redo();
    undo->redo();
    TEST_ASSERT(firstNode(window)->x() == start + 40 && pickup(window)->defaultValue().toString() == "7.5" && !undo->canRedo(), "And redo too");

    // Autosave keeps the history, and adds no mark
    moveFirstNode(window, 40);
    window.projectModel()->setProjectName("AutosavedHistory" + partSuffix());
    TEST_ASSERT(window.projectManager()->performAutosave(), "The project is autosaved");
    const QStringList autosaves = QDir(AppSettings::autosavesDirectory()).entryList({"AutosavedHistory" + partSuffix() + "_autosave_*"}, QDir::Files, QDir::Time);
    const QString autosave = QDir(AppSettings::autosavesDirectory()).filePath(autosaves.value(0));
    const auto autosaveGone = qScopeGuard([autosave] { QFile::remove(autosave); });
    TEST_ASSERT(undo->history().marks().size() == 2 && undo->history().steps().size() == 3, "Which leaves the open history alone");
    TEST_ASSERT(window.openProjectFile(autosave) && undo->history().steps().size() == 4 && undo->history().marks().size() == 2, "An autosave has the steps and the saves");
    const QJsonObject lastSave = undo->history().stateAt(markPlace(1));
    TEST_ASSERT(lastSave == ProjectHistory::stateOf(file), "The last save is still what was saved");
    window.projectModel()->setModified(false);
}

TEST(HistoryThatIsDamagedIsLeftOut)
{
    QTemporaryDir folder;
    const QString path = copyOfFeeder(folder);
    LogicElementsIDE window;
    window.openProjectFile(path);
    moveFirstNode(window, 40);
    TEST_ASSERT(window.projectManager()->saveProject(), "A project with a history is saved");

    QJsonObject file = readProject(path), history = file["history"].toObject();
    history["changes"] = "AAAA";
    file["history"] = history;
    TEST_ASSERT(JsonSerializer::writeFile(path, QJsonDocument(file)), "Its history is damaged");
    window.consolePanel()->clear();
    TEST_ASSERT(window.openProjectFile(path) && firstNode(window), "The project opens all the same");
    TEST_ASSERT(window.projectUndoController()->history().steps().isEmpty() && !window.actions().undo->isEnabled(), "Without its steps");
    TEST_ASSERT(window.consolePanel()->toPlainText().contains("history of the project can't be used"), "The log says so");
    TEST_ASSERT(window.projectManager()->saveProject() && window.openProjectFile(path), "It can be saved and opened");
}

TEST(HistoryOfALargeProjectStaysSmall)
{
    for (const char* example : {"examples/Feeder_Relay.lep", "examples/Transformer_Relay.lep"}) {
        LogicElementsIDE window;
        window.openProjectFile(example);
        const qsizetype plain = QJsonDocument(JsonSerializer().serializeProject(window.projectModel())).toJson().size();
        ProjectUndoController* undo = window.projectUndoController();
        const QList<NodeBase*> nodes = window.projectModel()->graphs().first()->nodes();
        const QJsonObject start = undo->history().state();
        QElapsedTimer timer;
        timer.start();
        for (int i = 0; i < 100; ++i) {
            undo->recordUndoPreState();
            if (i % 10 == 9) emit window.currentScene()->nodeRequested("AND", QPointF(20 * i, 4000));
            else if (i % 10 == 4) nodes[i % nodes.size()]->setTitle(QString("Element %1").arg(i * 7919));
            else nodes[i * 7 % nodes.size()]->moveBy(20 * (i * 31 % 23), 20 * (i * 17 % 19));
            undo->commitUndoPostState("Move Item");
        }
        const qint64 steps = timer.restart();
        const QJsonObject saved = undo->history().toJson();
        const qint64 writing = timer.restart();
        const qsizetype size = QJsonDocument(saved).toJson().size();
        timer.restart();
        const ProjectHistory read = ProjectHistory::fromJson(saved, undo->history().state());
        const qint64 reading = timer.restart();
        ProjectHistory moving = read;
        TEST_ASSERT(moving.goTo(0) && moving.state() == start, "They lead back to the start");
        const qint64 going = timer.elapsed();
        logMessage(QString("%1: %2 bytes, %3 more with 100 steps (%4 of them changes). Steps %5 ms, writing %6 ms, reading %7 ms, back to the start %8 ms")
                       .arg(example).arg(plain).arg(size).arg(saved["changes"].toString().size()).arg(steps).arg(writing).arg(reading).arg(going));
        TEST_ASSERT(size * 10 < plain, QString("%1: 100 steps take %2 of %3 bytes").arg(example).arg(size).arg(plain));
        window.projectModel()->setModified(false);
    }
}

TEST(HistoryPanelGoesAndCompares)
{
    QTemporaryDir folder;
    const QString path = copyOfFeeder(folder);
    LogicElementsIDE window;
    window.openProjectFile(path);
    ProjectUndoController* undo = window.projectUndoController();
    const qreal start = firstNode(window)->x();
    moveFirstNode(window, 40);
    pickup(window)->setDefaultValue("7.5");
    window.projectManager()->saveProject();
    moveFirstNode(window, 40);

    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    window.actions().historyPanel->trigger();
    HistoryPanel* panel = window.panels().history;
    const auto lines = [panel] {
        QStringList found;
        for (int i = 0; i < panel->tree()->topLevelItemCount(); ++i) {
            const QTreeWidgetItem* line = panel->tree()->topLevelItem(i);
            found << line->text(0) + (line->font(0).bold() ? "*" : line->font(0).italic() ? "~" : "");
        }
        return found.join(", ");
    };
    const auto click = [panel](int line) {
        panel->tree()->clearSelection();
        panel->tree()->topLevelItem(line)->setSelected(true);
        emit panel->tree()->itemClicked(panel->tree()->topLevelItem(line), 0);
        QCoreApplication::processEvents();
    };
    TEST_ASSERT(lines() == "Move Item*, Saved, Change Settings, Move Item, Saved", "The panel lists steps and saves, newest first: " + lines());
    click(3);
    TEST_ASSERT(firstNode(window)->x() == start + 40 && undo->history().index() == 1, "A click on a step goes there");
    TEST_ASSERT(lines() == "Move Item~, Saved, Change Settings~, Move Item*, Saved", "What is after it is undone: " + lines());
    click(4);
    TEST_ASSERT(undo->history().index() == 1 && panel->goButton()->isEnabled() && panel->noteEdit()->isEnabled(), "A click on a save only selects it");
    panel->goButton()->click();
    QCoreApplication::processEvents();
    TEST_ASSERT(firstNode(window)->x() == start && undo->history().index() == 0 && lines().endsWith("Saved*"), "The button goes there: " + lines());

    // An edit drops the undone steps, but not the save among them
    moveFirstNode(window, -20);
    TEST_ASSERT(lines() == "Move Item*, Saved, Saved", "The save stays: " + lines());
    panel->select({markPlace(1)});
    panel->noteEdit()->setText("As commissioned");
    emit panel->noteEdit()->editingFinished();
    TEST_ASSERT(undo->history().marks().at(1).note == "As commissioned" && lines().contains("Saved: As commissioned"), "A save can get a note: " + lines());
    panel->goButton()->click();
    QCoreApplication::processEvents();
    TEST_ASSERT(firstNode(window)->x() == start + 40 && undo->history().steps().size() == 2 && undo->canUndo(), "Going to it is a step of its own");
    undo->undo();
    TEST_ASSERT(firstNode(window)->x() == start - 20, "So undo leads back");

    // What changed between two saves
    TEST_ASSERT(window.compareController()->compareHistory({markPlace(0), markPlace(1)}, false), "Two saves can be compared");
    CompareWindow* compare = window.compareController()->window();
    TEST_ASSERT(compare->comparison().count(false) == 1 && compare->comparison().groups(false).first().items.first().what == "_51P1P", "The list has the pickup");
    TEST_ASSERT(compare->comparison().rightName().startsWith("Saved: As commissioned, "), "The newer one is on the right: " + compare->comparison().rightName());
    TEST_ASSERT(compare->saveReport(folder.filePath("report.csv")) && compare->saveReport(folder.filePath("report.pdf")), "The list can be exported");
    TEST_ASSERT(!compare->compareAgainButton()->isVisibleTo(compare), "Two saves stay what they are");
    TEST_ASSERT(window.compareController()->compareHistory({markPlace(1)}, false) && compare->comparison().rightName() == "Now" && compare->comparison().count(false) == 1,
                "One is compared with the project as it is now");
    window.projectModel()->setModified(false);
    window.hide();
}

TEST(HistoryBringsBackTheBoard)
{
    LogicElementsIDE window;
    const QString before = window.boardPanel()->currentProfile().name();
    BoardProfile other;
    for (const BoardProfile& board : BoardProfile::builtinProfiles()) if (board.name() != before) other = board;
    window.boardController()->useBoard(other);
    window.projectUndoController()->recordOtherChanges();
    TEST_ASSERT(window.projectModel()->boardProfile().name() == other.name() && window.projectUndoController()->canUndo(), "Another board is a step");
    window.projectUndoController()->undo();
    TEST_ASSERT(window.projectModel()->boardProfile().name() == before && window.boardPanel()->currentProfile().name() == before,
                "Undo brings the first one back, also in its panel: " + window.boardPanel()->currentProfile().name());
    window.projectModel()->setModified(false);
}

TEST(SaveThatFailsTellsTheUser)
{
    QTemporaryDir folder;
    LogicElementsIDE window;
    window.openProjectFile(copyOfFeeder(folder));
    moveFirstNode(window, 40);
    window.projectModel()->setProjectFilePath(folder.filePath("missing/Relay.lep"));
    TestAnswers user;
    TEST_ASSERT(!window.projectManager()->saveProject(), "A project can't be saved into a folder that isn't there");
    TEST_ASSERT(user.shown().size() == 1 && user.asked().contains("couldn't be saved") && user.asked().contains("Relay.lep"), "The user is told: " + user.asked());
    TEST_ASSERT(window.projectModel()->isModified() && window.projectUndoController()->history().marks().size() == 1, "It is still not saved, and has no mark for it");
    window.projectModel()->setModified(false);
}

} // namespace LogicElements
