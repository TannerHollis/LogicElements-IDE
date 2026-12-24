#include "stdafx.h"
#include "TestSupport.h"
#include "../../LogicElementsIDE.h"
#include "../compare/ComparisonReport.h"
#include "../controllers/CompareController.h"
#include "../dialogs/CompareWindow.h"
#include "../elements/ElementSpec.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include <QtGui/QAction>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtCore/QJsonArray>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QRegularExpression>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTreeWidget>

namespace LogicElements {

namespace {

/** A project as it is saved, put together element by element */
class SavedProject
{
public:
    explicit SavedProject(const QString& name) { m_root["project"] = QJsonObject{{"name", name}, {"scan_rate_hz", 960}}; }

    SavedProject& element(const QString& id, const QString& type, const QJsonObject& settings = {}, const QStringList& inputs = {}, const QString& sheet = "Main")
    {
        if (settings["address"].toString().startsWith("%D")) m_pinNames[settings["address"].toString()] = settings["alias"];
        QJsonArray pins;
        for (const QString& input : inputs) pins.append(QJsonObject{{"name", input}, {"type", "input"}});
        pins.append(QJsonObject{{"name", "Out"}, {"type", "output"}});
        QJsonObject node{{"id", id}, {"type", type}, {"title", type}, {"properties", settings}, {"pins", pins}};
        if (settings.contains("module_id")) node["module_id"] = settings["module_id"];
        append(sheet, "nodes", node);
        return *this;
    }
    SavedProject& wire(const QString& from, const QString& to, const QString& input, const QString& sheet = "Main")
    {
        append(sheet, "connections", QJsonObject{{"fromNodeId", from}, {"fromPinName", "Out"}, {"toNodeId", to}, {"toPinName", input}});
        return *this;
    }
    SavedProject& variable(const QString& name, const QString& expression, const QString& sheet = {})
    {
        QJsonArray list = m_root["variables"].toArray();
        list.append(QJsonObject{{"variableId", name + "-id"}, {"name", name}, {"scope", sheet.isEmpty() ? "Project" : "Circuit"}, {"scopeTarget", sheet}, {"defaultValue", expression}});
        m_root["variables"] = list;
        return *this;
    }
    /** What was added so far on the sheet becomes the circuit of a module */
    SavedProject& module(const QString& id, const QString& name, const QString& sheet, const QJsonObject& parameters = {})
    {
        QJsonArray list = m_root["modules"].toArray(), given;
        for (auto it = parameters.begin(); it != parameters.end(); ++it) given.append(QJsonObject{{"name", it.key()}, {"defaultValue", it.value()}});
        list.append(QJsonObject{{"moduleId", id}, {"moduleName", name}, {"internalGraph", m_sheets.take(sheet)}, {"parameters", given}});
        m_root["modules"] = list;
        return *this;
    }
    SavedProject& set(const QString& key, const QJsonValue& value)
    {
        m_root[key] = value;
        return *this;
    }
    QJsonObject json() const
    {
        QJsonObject root = m_root;
        if (!root.contains("pin_aliases")) root["pin_aliases"] = m_pinNames;
        QJsonArray graphs;
        for (auto it = m_sheets.begin(); it != m_sheets.end(); ++it) {
            QJsonObject graph = it.value();
            graph["name"] = it.key();
            graphs.append(graph);
        }
        root["graphs"] = graphs;
        return root;
    }
    ProjectSnapshot read() const { return ProjectSnapshot::fromJson(json()); }

private:
    void append(const QString& sheet, const QString& list, const QJsonObject& item)
    {
        QJsonArray items = m_sheets[sheet][list].toArray();
        items.append(item);
        m_sheets[sheet][list] = items;
    }

    QJsonObject m_root, m_pinNames;
    QMap<QString, QJsonObject> m_sheets;
};

/** The lines as text, such as "Settings: OC Pickup 5 | 6" */
QStringList linesOf(const ProjectComparison& comparison, bool all = false)
{
    QStringList lines;
    for (const DifferenceGroup& group : comparison.groups(all)) {
        for (const Difference& d : group.items) lines << QString("%1: %2 %3 [%4 | %5]").arg(group.title, d.what, d.setting, d.left, d.right).simplified();
    }
    return lines;
}

QStringList compared(const SavedProject& left, const SavedProject& right, bool all = false)
{
    const ProjectSnapshot a = left.read(), b = right.read();
    return linesOf(ProjectComparison(a, b), all);
}

void expectLines(const QStringList& lines, const QStringList& expected, const QString& what)
{
    TEST_ASSERT(lines == expected, QString("%1. Got: %2").arg(what, lines.join(" // ")));
}

QJsonObject named(const QString& alias, QJsonObject settings = {})
{
    settings["alias"] = alias;
    return settings;
}

} // namespace

TEST(CompareFindsSettings)
{
    SavedProject left("Feeder 1"), right("Feeder 2");
    left.element("a", "OVERCURRENT_51", named("OC_51_A", {{"pickup", 5}, {"time_dial", 1}}));
    right.element("a", "OVERCURRENT_51", named("OC_51_A", {{"pickup", 6.2}, {"time_dial", "1.0"}}));
    const QStringList lines = compared(left, right);
    TEST_ASSERT(lines.size() == 1 && lines.first() == "Settings: OC_51_A Pickup Current [5 A | 6.2 A]",
                "A changed pickup is the one line, and 1 is the same time dial as \"1.0\": " + lines.join(" // "));
    TEST_ASSERT(compared(left, left).isEmpty() && compared(left, left, true).isEmpty(), "A project doesn't differ from itself");

    // A setting that the file leaves out has its default
    SavedProject usual("Feeder 1"), without("Feeder 1");
    const QVariant standard = ElementSpecs::find("OVERCURRENT_51")->setting("time_dial")->value;
    usual.element("a", "OVERCURRENT_51", named("OC", {{"time_dial", QJsonValue::fromVariant(standard)}}));
    without.element("a", "OVERCURRENT_51", named("OC"));
    expectLines(compared(usual, without), {}, "A setting that is left out counts as its default");
    SavedProject empty("Feeder 1");
    empty.element("a", "OVERCURRENT_51", named("OC", {{"something", QJsonValue::Null}}));
    expectLines(compared(without, empty), {}, "An empty value is the same as none");
}

TEST(CompareKeepsNamesApart)
{
    SavedProject left("P"), right("P");
    left.element("a", "TON", named("Start", {{"preset_ms", 100}}), {"In"}).element("r", "REGION", {{"subtitle", "Trip"}, {"note", "Old"}});
    right.element("a", "TON", named("Begin", {{"preset_ms", 100}}), {"In"}).element("r", "REGION", {{"subtitle", "Trip"}, {"note", "New"}});
    expectLines(compared(left, right), {}, "Names and notes don't change the relay");
    const QStringList all = compared(left, right, true);
    TEST_ASSERT(all.size() == 2 && all.contains("Settings: Start Name [Start | Begin]") && all.contains("Settings: Trip Note [Old | New]"),
                "They are there when asked for: " + all.join(" // "));
}

TEST(CompareFindsWires)
{
    const auto base = [](const QString& name) {
        SavedProject p(name);
        p.element("x", "DigitalInput", named("BKR_A", {{"address", "%DIN0"}})).element("y", "DigitalInput", named("BKR_B", {{"address", "%DIN1"}}));
        p.element("t", "TON", named("T1"), {"In"}).element("g", "AND", named("G1"), {"A", "B"});
        return p;
    };
    SavedProject left = base("One"), right = base("Two");
    left.wire("x", "t", "In").wire("x", "g", "A").wire("y", "g", "B");
    right.wire("y", "t", "In").wire("x", "g", "B").wire("y", "g", "A");
    expectLines(compared(left, right), {"Wires: T1.In [from BKR_A | from BKR_B]"}, "Another source is a line, and swapped inputs of a gate aren't");

    SavedProject open = base("Two");
    open.wire("x", "g", "A").wire("y", "g", "B");
    expectLines(compared(left, open), {"Wires: T1.In [from BKR_A | no wire]"}, "A missing wire is a line");

    // Through a tag, whatever its name
    SavedProject tagged = base("Two");
    tagged.element("s", "BoolTag", {{"tag_name", "BRK"}, {"direction", "send"}}, {"In"}).element("q", "BoolTag", {{"tag_name", "BRK"}, {"direction", "receive"}});
    tagged.wire("x", "s", "In").wire("q", "t", "In").wire("x", "g", "A").wire("y", "g", "B");
    expectLines(compared(left, tagged), {}, "A tag is only a name for a wire");
}

TEST(CompareFindsElements)
{
    SavedProject left("Feeder 1"), right("Feeder 2");
    left.element("a", "TON", named("T1"), {"In"});
    right.element("a", "TON", named("T1"), {"In"}).element("b", "TOF", named("T2"), {"In"});
    const QStringList lines = compared(left, right);
    TEST_ASSERT(lines.size() == 1 && lines.first().startsWith("Elements: T2 only in Feeder 2"), "An element that only one has: " + lines.join(" // "));
}

TEST(CompareMatchesByNameAddressAndWires)
{
    // Drawn apart, so no id is the same
    SavedProject left("One"), right("Two");
    left.element("1", "DigitalInput", named("BKR", {{"address", "%DIN0"}})).element("2", "TON", {{"preset_ms", 100}}, {"In"}).element("3", "TON", {{"preset_ms", 200}}, {"In"})
        .element("4", "DigitalOutput", named("TRIP", {{"address", "%DOUT0"}}), {"In"}).element("5", "DigitalOutput", named("ALARM", {{"address", "%DOUT1"}}), {"In"});
    left.wire("1", "2", "In").wire("1", "3", "In").wire("2", "4", "In").wire("3", "5", "In");
    right.element("9", "TON", {{"preset_ms", 250}}, {"In"}).element("8", "TON", {{"preset_ms", 100}}, {"In"}).element("7", "DigitalInput", named("BREAKER", {{"address", "%DIN0"}}))
        .element("6", "DigitalOutput", named("TRIP", {{"address", "%DOUT0"}}), {"In"}).element("10", "DigitalOutput", named("ALARM", {{"address", "%DOUT1"}}), {"In"});
    right.wire("7", "9", "In").wire("7", "8", "In").wire("8", "6", "In").wire("9", "10", "In");
    const QStringList lines = compared(left, right);
    TEST_ASSERT(lines.size() == 1 && lines.first().contains("200") && lines.first().contains("250"),
                "The timers are found by what they drive, and the input by its address: " + lines.join(" // "));
}

TEST(CompareTakesCorrections)
{
    SavedProject left("One"), right("Two");
    left.element("a", "TON", named("T1", {{"preset_ms", 100}}), {"In"}).element("b", "TON", named("T2", {{"preset_ms", 200}}), {"In"});
    right.element("a", "TON", named("T1", {{"preset_ms", 100}}), {"In"}).element("c", "TON", named("T9", {{"preset_ms", 300}}), {"In"});
    const ProjectSnapshot a = left.read(), b = right.read();
    MatchCorrections corrections;
    corrections.separate({}, "b", "c");
    TEST_ASSERT(ProjectComparison(a, b, corrections).count(false) == 2, "Separated, each is an element that only one project has: " + linesOf(ProjectComparison(a, b, corrections)).join(" // "));
    corrections.pair({}, "b", "a");
    const QStringList paired = linesOf(ProjectComparison(a, b, corrections));
    TEST_ASSERT(paired.size() == 3 || paired.size() == 2, "A pair by hand wins over the same id: " + paired.join(" // "));
    TEST_ASSERT(paired.first().startsWith("Settings: T2") && paired.first().contains("200") && paired.first().contains("100"), "And its settings are compared: " + paired.join(" // "));
    corrections.pair({}, "a", "a");
    TEST_ASSERT(corrections.partnerOf({}, "b").isEmpty(), "An element has one partner");
}

TEST(CompareShowsVariablesOnce)
{
    const auto project = [](const QString& name, const QString& ct) {
        SavedProject p(name);
        p.variable("CT", ct).variable("RATIO", "CT / 5").variable("SPARE", "1");
        p.element("a", "TON", named("T1", {{"preset_ms", "@CT"}}), {"In"}).element("b", "TON", named("T2", {{"preset_ms", "@RATIO"}}), {"In"});
        return p;
    };
    const ProjectSnapshot a = project("One", "600").read(), b = project("Two", "1200").read();
    const ProjectComparison comparison(a, b);
    expectLines(linesOf(comparison), {"Variables: CT Value [600 | 1200]"}, "One line for the variable, none for its settings, nor for what is worked out from it");
    const QList<Difference> uses = comparison.groups(false).first().items.first().details;
    TEST_ASSERT(uses.size() == 2 && uses[0].what == "T1" && uses[1].what == "T2" && uses[1].setting.contains("RATIO"), "It lists both settings, one through RATIO");
    TEST_ASSERT(uses[0].leftId == "a", "Which lead to their elements");

    // A number in place of the variable
    SavedProject fixed("Two");
    fixed.variable("CT", "600").variable("RATIO", "CT / 5").variable("SPARE", "1");
    fixed.element("a", "TON", named("T1", {{"preset_ms", 600}}), {"In"}).element("b", "TON", named("T2", {{"preset_ms", 99}}), {"In"});
    const QStringList lines = compared(project("One", "600"), fixed);
    TEST_ASSERT(lines.size() == 1 && lines.first().contains("120") && lines.first().contains("(RATIO)") && lines.first().contains("99"),
                "Another value counts, and the same value without the variable doesn't: " + lines.join(" // "));
}

TEST(CompareShowsModulesOnce)
{
    const auto project = [](const QString& name, int delay, int second) {
        SavedProject p(name);
        p.element("i", "TON", named("DELAY", {{"preset_ms", delay}}), {"In"}, "inside").module("m", "Timer", "inside", {{"PICKUP", 5}});
        p.element("a", "Module", named("U1", {{"module_id", "m"}})).element("b", "Module", named("U2", {{"module_id", "m"}, {"PICKUP", second}}));
        return p;
    };
    const QStringList lines = compared(project("One", 100, 5), project("Two", 150, 7));
    TEST_ASSERT(lines.size() == 2, "One line inside the module and one for the use: " + lines.join(" // "));
    TEST_ASSERT(lines.value(0) == "Settings: U2 PICKUP [5 | 7]", "The setting of one use: " + lines.value(0));
    TEST_ASSERT(lines.value(1).startsWith("Module Timer: DELAY"), "The module once, though two elements use it: " + lines.value(1));
}

TEST(CompareReadsCode)
{
    const auto project = [](const QString& code) {
        SavedProject p("P");
        p.element("h", "HDL_BLOCK", named("LOGIC", {{"code", code}}));
        return p;
    };
    const QString code = "// Trips\nout = a & b;\nx = 1;\n";
    expectLines(compared(project(code), project("// Trips at once\nout = a  & b;\nx = 1;\n")), {}, "Comments and spaces don't change the relay");
    const ProjectSnapshot a = project(code).read(), b = project("// Trips\nout = a | b;\nx = 1;\n").read();
    const ProjectComparison comparison(a, b);
    TEST_ASSERT(comparison.count(false) == 1, "Another operator does");
    const QList<Difference> changed = comparison.groups(false).value(0).items.value(0).details;
    TEST_ASSERT(changed.size() == 1 && changed.first().what == "Line 2" && changed.first().left == "out = a & b;" && changed.first().right == "out = a | b;", "It shows the line of both");
}

TEST(CompareReadsProjectPinsAndRecorders)
{
    SavedProject left("One"), right("Two");
    left.element("a", "TON", {}, {"In"}).set("pin_debounces", QJsonObject{{"%DIN0", 20}}).set("pin_aliases", QJsonObject{{"%DIN0", "BKR"}});
    right.element("a", "TON", {}, {"In"}).set("pin_debounces", QJsonObject{{"%I0", 5}}).set("pin_aliases", QJsonObject{{"%DIN0", "52A"}});
    right.set("project", QJsonObject{{"name", "Two"}, {"scan_rate_hz", 1200}}).set("ser", QJsonObject{{"capacity", 256}});
    const QStringList lines = compared(left, right);
    TEST_ASSERT(lines == QStringList({"Project: Project Scan rate [960 Hz | 1200 Hz]", "Pins: %DIN0 Debounce [20 ms | 5 ms]", "Recorders: List of events Room for [64 changes | 256 changes]"}),
                "Scan rate, debounce, and the list of events: " + lines.join(" // "));
    TEST_ASSERT(compared(left, right, true).contains("Pins: %DIN0 Name [BKR | 52A]"), "The name of a pin is only a name");
}

TEST(CompareLeavesTheOpenProjectAlone)
{
    auto* open = new VariableDefinition("open-id", "CT");
    open->setDefaultValue(600);
    ProjectModel project;
    project.variables()->registerVariable(open);
    SavedProject other("Two");
    other.variable("CT", "1200").element("a", "TON", named("T1", {{"preset_ms", "@CT"}}), {"In"});
    const ProjectSnapshot read = other.read();
    TEST_ASSERT(read.circuit.elements.first().getProperty("preset_ms").toInt() == 1200, "An element takes the value from its own project");
    TEST_ASSERT(project.variables()->getAllVariables().size() == 1 && open->defaultValue().toInt() == 600, "The variables of the open project stay");
}

TEST(CompareReadsTheExamples)
{
    QString error;
    const ProjectSnapshot feeder = ProjectSnapshot::fromFile("examples/Feeder_Relay.lep", &error);
    const ProjectSnapshot transformer = ProjectSnapshot::fromFile("examples/Transformer_Relay.lep", &error);
    TEST_ASSERT(feeder.isValid() && transformer.isValid(), "Both can be read: " + error);
    TEST_ASSERT(ProjectComparison(feeder, feeder).count(true) == 0, "The feeder relay doesn't differ from itself");
    TEST_ASSERT(ProjectComparison(transformer, transformer).count(true) == 0, "Nor does the transformer relay");
    TEST_ASSERT(ProjectComparison(feeder, transformer).count(false) > 100, "They differ from each other a lot");

    TEST_ASSERT(!ProjectSnapshot::fromFile("examples/none.lep", &error).isValid() && !error.isEmpty(), "A missing file says so: " + error);
    TEST_ASSERT(!ProjectSnapshot::fromFile("README.md", &error).isValid() && error.contains("isn't a project"), "And so does another kind of file: " + error);
}

/** The same project with other ids everywhere, as if somebody had drawn it again */
static ProjectSnapshot drawnAgain(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QString text = QString::fromUtf8(file.readAll());
    static const QRegularExpression id("\\{([0-9a-f]{8})(-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\\})");
    QString other;
    qsizetype done = 0;
    for (auto it = id.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        other += text.mid(done, match.capturedStart() - done) + QString("{%1").arg(~match.captured(1).toUInt(nullptr, 16), 8, 16, QChar('0')) + match.captured(2);
        done = match.capturedEnd();
    }
    return ProjectSnapshot::fromJson(QJsonDocument::fromJson((other + text.mid(done)).toUtf8()).object());
}

TEST(CompareMatchesAProjectWithoutItsIds)
{
    for (const char* path : {"examples/Feeder_Relay.lep", "examples/Transformer_Relay.lep"}) {
        const ProjectSnapshot project = ProjectSnapshot::fromFile(path), again = drawnAgain(path);
        TEST_ASSERT(project.circuit.elements.first().nodeId() != again.circuit.elements.first().nodeId(), "The ids are others");
        QElapsedTimer time;
        time.start();
        const QStringList lines = linesOf(ProjectComparison(project, again));
        TEST_ASSERT(lines.isEmpty(), QString("%1 is found again by names, addresses, and wires. %2 lines: %3").arg(path).arg(lines.size()).arg(lines.mid(0, 12).join(" // ")));
        TEST_ASSERT(time.elapsed() < 5000, QString("It takes %1 ms").arg(time.elapsed()));
    }
}

TEST(CompareWritesReports)
{
    SavedProject left("Feeder 1"), right("Feeder 2");
    left.element("a", "HDL_BLOCK", named("A, \"B\"", {{"code", "x = 1;"}})).element("b", "TON", named("T1", {{"preset_ms", -5}}), {"In"});
    right.element("a", "HDL_BLOCK", named("A, \"B\"", {{"code", "=2;"}})).element("b", "TON", named("T1", {{"preset_ms", 7}}), {"In"});
    const ProjectSnapshot a = left.read(), b = right.read();
    const ProjectComparison comparison(a, b);
    const ComparisonReport report(comparison, {"Feeder 1", "one.lep", QDateTime::currentDateTime()}, {"Feeder 2", "", {}}, false);
    const QStringList rows = report.toCsv().split("\r\n", Qt::SkipEmptyParts);
    TEST_ASSERT(rows.value(0) == "Group,Element,Setting,Feeder 1,Feeder 2,Sheet,Detail", "The first row names the columns: " + rows.value(0));
    TEST_ASSERT(rows.size() == 4 && rows.value(1).contains("\"A, \"\"B\"\"\""), "Commas and quotes stay in their cell: " + rows.value(1));
    TEST_ASSERT(rows.value(2).contains("x = 1;,'=2;"), "A text isn't taken for a formula: " + rows.value(2));
    TEST_ASSERT(report.toHtml().contains("one.lep") && report.toHtml().contains("not saved yet"), "The report names both files");

    const QString pdf = QDir::temp().filePath("le_compare" + partSuffix() + ".pdf"), csv = QDir::temp().filePath("le_compare" + partSuffix() + ".csv");
    QString error;
    TEST_ASSERT(report.savePdf(pdf, &error) && report.saveCsv(csv, &error), "Both are written: " + error);
    QFile written(pdf);
    TEST_ASSERT(written.open(QIODevice::ReadOnly) && written.read(5) == "%PDF-" && written.size() > 1000, "One is a PDF");
    written.close();
    TEST_ASSERT(!report.savePdf(QDir::temp().filePath("no such folder/x.pdf"), &error) && !error.isEmpty(), "A folder that isn't there is an error: " + error);
    QFile::remove(pdf);
    QFile::remove(csv);
}

TEST(CompareWindowJumpsAndCorrects)
{
    LogicElementsIDE ide;
    TEST_ASSERT(ide.findChild<QAction*>("compareAction") != nullptr, "File has Compare With");
    ide.openProjectFile("examples/Feeder_Relay.lep");
    TEST_ASSERT(ide.compareController()->compareWithFile("examples/Feeder_Relay.lep", false), "The project opens and its own file can be compared");
    CompareWindow* window = ide.compareController()->window();
    TEST_ASSERT(window->comparison().count(true) == 0, QString("An open project is as its file: %1").arg(linesOf(window->comparison(), true).mid(0, 8).join(" // ")));
    TEST_ASSERT(!ide.projectModel()->isModified(), "Comparing changes nothing");

    // Change a setting on a sheet, and one inside a module
    NodeBase* recloser = nullptr;
    for (NodeGraph* graph : ide.projectModel()->graphs()) {
        for (NodeBase* node : graph->nodes()) {
            if (!recloser && node->nodeType() == "RECLOSE_79") recloser = node;
        }
    }
    TEST_ASSERT(recloser != nullptr, "The feeder relay has an element to change");
    if (!recloser) return;
    recloser->setProperty("permit_timeout", 1234);
    window->compareAgainButton()->click();
    TEST_ASSERT(window->comparison().count(false) == 1, "Compare Again finds the change that isn't saved: " + linesOf(window->comparison()).join(" // "));
    QTreeWidget* tree = window->tree();
    QTreeWidgetItem* line = tree->topLevelItem(0) ? tree->topLevelItem(0)->child(0) : nullptr;
    TEST_ASSERT(line && line->text(2).contains("1234"), "The list shows it");
    if (!line) return;
    ide.tabWidget()->setCurrentIndex(0);
    recloser->setSelected(false);
    emit tree->itemClicked(line, 0);
    TEST_ASSERT(recloser->isSelected() && ide.tabWidget()->tabText(ide.tabWidget()->currentIndex()) == recloser->graph()->name(), "A click jumps to the element on its sheet");

    line->setSelected(true);
    TEST_ASSERT(window->separateButton()->isEnabled() && !window->pairButton()->isEnabled(), "A line with both elements can be separated");
    window->separateButton()->click();
    QList<QTreeWidgetItem*> alone;
    for (int g = 0; g < tree->topLevelItemCount(); ++g) {
        for (int i = 0; i < tree->topLevelItem(g)->childCount(); ++i) {
            if (tree->topLevelItem(g)->child(i)->text(1).startsWith("only in")) alone << tree->topLevelItem(g)->child(i);
        }
    }
    TEST_ASSERT(alone.size() == 2, QString("Then each project has one alone: %1").arg(alone.size()));
    tree->clearSelection();
    for (QTreeWidgetItem* item : alone) item->setSelected(true);
    TEST_ASSERT(window->pairButton()->isEnabled(), "These two can be paired");
    window->pairButton()->click();
    TEST_ASSERT(window->comparison().count(false) == 1 && window->forgetButton()->isEnabled(), "Which brings back the one line");
    window->forgetButton()->click();
    TEST_ASSERT(!window->forgetButton()->isEnabled(), "Corrections can be forgotten");

    window->filterEdit()->setText("nothing is called this");
    TEST_ASSERT(tree->topLevelItem(0)->isHidden(), "The search field hides the other lines");
    ide.projectModel()->setModified(false);
}

} // namespace LogicElements
