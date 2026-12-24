#include "stdafx.h"
#include "../controllers/PlacementController.h"
#include "../controllers/ModuleWorkspaceController.h"
#include "src/controllers/HardwareController.h"
#include "GuideScreenshots.h"
#include "SimulatedBoard.h"
#include "../dialogs/BoardWindow.h"
#include "../../LogicElementsIDE.h"
#include "../boards/CustomNodeEditorDialog.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../canvas/ConnectionManager.h"
#include "../controllers/CompilationController.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../dialogs/CodeBlockAssist.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../dialogs/NewProjectWizard.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleDefinitionDialog.h"
#include "../modules/ModuleNode.h"
#include "../modules/SubcircuitExtractor.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/DspFilterDesignerDialog.h"
#include "../panels/ElementDocDialog.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../viewers/EventTabWidget.h"
#include "../viewers/EventViewerDialog.h"
#include "../viewers/SerViewerDialog.h"
#include "../viewers/WaveformPlotWidget.h"
#include "../widgets/TitleBar.h"
#include "../settings/AppSettings.h"
#include "../canvas/OverlayMode.h"
#include "../models/RecordingConfig.h"
#include "../controllers/CompareController.h"
#include "../dialogs/CompareWindow.h"
#include "../controllers/DockLayoutManager.h"
#include "../controllers/BoardController.h"
#include "../controllers/OverlayModeController.h"
#include "../comms/BoardComms.h"
#include "../boards/BoardPanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/ConsolePanel.h"
#include "../panels/HistoryPanel.h"
#include "../panels/VariablePanel.h"
#include "../models/ProjectModel.h"
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QWidget>
#include <QtCore/QTimer>
#include <cmath>
#include <iostream>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSettings>
#include <QtCore/QTemporaryDir>
#include <QtCore/QFile>
#include <QtWidgets/QTreeWidget>

namespace LogicElements {

namespace {

const char* const kPickupCode =
    "// Trip when the current stays above pickup for five scans.\n"
    "reg int over;\n"
    "\n"
    "over = abs(current) > pickup ? min(over + 1, 5) : 0;\n"
    "trip = over >= 5;\n";

void settle(int ms = 250)
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
}

void showHidden(QWidget& window)
{
    window.ensurePolished();
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    settle();
}

QVariantMap port(const char* name, const char* type) { return {{"name", name}, {"type", type}}; }

class Camera
{
public:
    explicit Camera(const QString& folder) : m_folder(folder) {}

    void shoot(QWidget* widget, const char* name, QRect part = {})
    {
        if (!widget) { fail(name); return; }
        settle(120);
        QPixmap picture = part.isNull() ? widget->grab() : widget->grab(part);
        QPainter p(&picture);
        const QPoint origin = widget->mapToGlobal(QPoint(0, 0));
        for (QWidget* popup : widget->findChildren<QWidget*>()) {
            if (popup->isWindow() && popup->isVisible() && popup->windowType() == Qt::ToolTip) {
                p.drawPixmap(popup->mapToGlobal(QPoint(0, 0)) - origin, popup->grab());
            }
        }
        p.end();
        // The colors of the interface fit in a palette, and that makes the file a third of the size.
        const QString path = QDir(m_folder).filePath(QString(name) + ".png");
        if (!picture.toImage().convertToFormat(QImage::Format_RGB888).save(path)) fail(name);
        else std::cout << "saved " << name << std::endl;
    }

    void fail(const char* name)
    {
        std::cout << "FAILED " << name << std::endl;
        m_ok = false;
    }

    bool ok() const { return m_ok; }

private:
    QString m_folder;
    bool m_ok = true;
};

/// A sheet of the window, drawn by code.
class Sheet
{
public:
    explicit Sheet(LogicElementsIDE& window) : m_window(window), m_scene(window.currentScene()) {}

    NodeBase* add(const char* type, QPointF at, const QVariantMap& values = {})
    {
        NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(type, m_window.boardPanel()->currentProfile(), m_window.projectModel());
        if (!node) {
            std::cout << "FAILED to create " << type << std::endl;
            return nullptr;
        }
        node->setPos(at);
        m_scene->addNode(node);
        m_window.projectModel()->currentGraph()->addNode(node);
        for (auto it = values.begin(); it != values.end(); ++it) node->setProperty(it.key(), it.value());
        if (auto* in = qobject_cast<DigitalInputNode*>(node)) { in->setAddress(values["address"].toString()); in->setAlias(values["alias"].toString()); }
        if (auto* out = qobject_cast<DigitalOutputNode*>(node)) { out->setAddress(values["address"].toString()); out->setAlias(values["alias"].toString()); }
        if (auto* tag = qobject_cast<TagNode*>(node)) { tag->setDirection(values["direction"].toString()); tag->setTagName(values["tagName"].toString()); }
        node->syncConfiguration();
        return node;
    }

    void wire(NodeBase* from, int out, NodeBase* to, int in)
    {
        if (!from || !to || out >= from->outputPins().size() || in >= to->inputPins().size()
            || !from->outputPins()[out]->canConnectTo(to->inputPins()[in])) {
            std::cout << "FAILED to connect " << (from ? from->nodeType().toStdString() : "?") << " to "
                      << (to ? to->nodeType().toStdString() : "?") << std::endl;
            return;
        }
        m_scene->connectionManager()->addConnection(new NodeConnection(from->outputPins()[out], to->inputPins()[in]));
    }

    /// Shows this part of the sheet at a fixed zoom and takes a picture of exactly that part.
    void shoot(Camera& camera, const char* name, double margin = 30, double zoom = 1.0)
    {
        settle(150);
        QRectF area;
        for (NodeBase* n : m_scene->selectedNodes()) n->setSelected(false);
        area = m_scene->itemsBoundingRect().adjusted(-margin, -margin, margin, margin);
        shootArea(camera, name, area, zoom);
    }

    void shootArea(Camera& camera, const char* name, QRectF area, double zoom = 1.0)
    {
        auto* view = m_scene->views().value(0);
        if (!view) { camera.fail(name); return; }
        const QSize size = (area.size() * zoom).toSize();
        QImage picture(size * 2, QImage::Format_RGB888);
        picture.setDevicePixelRatio(2);
        picture.fill(ThemeManager::instance()->currentTheme().canvasBg);
        QPainter p(&picture);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        m_scene->render(&p, QRectF(QPointF(0, 0), QSizeF(size)), area);
        p.end();
        m_scene->update();
        save(camera, name, picture);
    }

    void save(Camera& camera, const char* name, const QImage& picture);

    NodeGraphicsScene* scene() const { return m_scene; }

private:
    LogicElementsIDE& m_window;
    NodeGraphicsScene* m_scene;
};

QString g_folder;

void Sheet::save(Camera& camera, const char* name, const QImage& picture)
{
    if (!picture.save(QDir(g_folder).filePath(QString(name) + ".png"))) camera.fail(name);
    else std::cout << "saved " << name << std::endl;
}

void freshSheet(LogicElementsIDE& window, const char* name)
{
    window.sheetController()->createSheet();
    window.tabWidget()->setTabText(window.tabWidget()->currentIndex(), name);
    if (auto* graph = window.projectModel()->currentGraph()) graph->setName(name);
    settle(80);
}

struct StartStop {
    NodeBase *start, *stop, *latch, *delay, *motor, *horn;
};

/// The first circuit of the guide: a button starts a conveyor, and another one stops it.
StartStop drawStartStop(Sheet& sheet)
{
    StartStop s{};
    s.start = sheet.add("DigitalInput", {0, 0}, {{"address", "%DIN4"}, {"alias", "START"}});
    s.stop = sheet.add("DigitalInput", {0, 120}, {{"address", "%DIN5"}, {"alias", "STOP"}});
    s.latch = sheet.add("Latch", {240, 40});
    s.delay = sheet.add("TON", {460, 40}, {{"preset_ms", 2000}});
    s.motor = sheet.add("DigitalOutput", {700, 40}, {{"address", "%DOUT4"}, {"alias", "CONVEYOR"}});
    sheet.wire(s.start, 0, s.latch, 0);
    sheet.wire(s.stop, 0, s.latch, 1);
    sheet.wire(s.latch, 0, s.delay, 0);
    sheet.wire(s.delay, 0, s.motor, 0);
    return s;
}

void writeElementList(const QString& folder)
{
    QJsonArray all;
    for (const QString& type : NodeFactory::instance()->getAvailableNodeTypes()) {
        const auto info = NodeFactory::instance()->getNodeInfo(type);
        all.append(QJsonObject{{"type", type}, {"name", info.name}, {"category", info.category}, {"what", info.description}});
    }
    QFile file(QDir(folder).filePath("elements.json"));
    if (file.open(QIODevice::WriteOnly)) file.write(QJsonDocument(all).toJson());
}

/// Two weeks with a relay, by two people, one of whom went back a step
ProjectHistory exampleHistory()
{
    const QString office = "R. Diaz", site = "K. Moor";
    ProjectHistory history(QJsonObject{{"state", 0}});
    int states = 0;
    const auto at = [](int day, int hour, int minute) { return QDateTime(QDate(2026, 3, day), QTime(hour, minute)); };
    const auto step = [&](const QString& action, const QDateTime& time, const QString& author) {
        history.addStep({0, action, time, author, "Feeder"}, QJsonObject{{"state", ++states}}, 100);
    };
    step("Add TOC", at(2, 9, 12), office);
    step("Create Connection", at(2, 9, 13), office);
    step("Change Settings", at(2, 9, 20), office);
    history.addMark(at(2, 9, 31), office);
    history.setNote(0, "For review");
    step("Add TON", at(4, 14, 5), office);
    step("Change Settings", at(4, 14, 8), office);
    history.addMark(at(4, 14, 10), office);
    step("Change Settings", at(16, 10, 42), site);
    history.addMark(at(16, 10, 44), site);
    history.setNote(2, "As commissioned");
    step("Move Item", at(16, 11, 2), site);
    step("Delete", at(16, 11, 3), site);
    history.goTo(states - 1);
    return history;
}

/// The project of a second feeder: the example with other settings, one register less, and one wire moved.
bool writeSecondFeeder(const QString& example, const QString& path)
{
    QFile in(example);
    if (!in.open(QIODevice::ReadOnly)) return false;
    QJsonObject root = QJsonDocument::fromJson(in.readAll()).object();

    QJsonObject project = root["project"].toObject();
    project["name"] = "Feeder 2";
    root["project"] = project;
    root["pin_debounces"] = QJsonObject{{"%DIN0", 5}};

    int changed = 0;
    QJsonArray variables = root["variables"].toArray();
    for (qsizetype i = 0; i < variables.size(); ++i) {
        QJsonObject variable = variables[i].toObject();
        const QString name = variable["name"].toString();
        if (name == "_51P1P") variable["defaultValue"] = 6.2;
        else if (name == "_51P1C") variable["defaultValue"] = 3;
        else continue;
        variables[i] = variable;
        ++changed;
    }
    root["variables"] = variables;

    QJsonArray graphs = root["graphs"].toArray();
    bool isGone = false;
    for (qsizetype g = 0; g < graphs.size(); ++g) {
        QJsonObject graph = graphs[g].toObject();
        QJsonArray nodes = graph["nodes"].toArray(), wires = graph["connections"].toArray();
        QString trip, failure; // the output that trips the breaker, and the one that trips those behind it
        for (qsizetype i = nodes.size() - 1; i >= 0; --i) {
            QJsonObject node = nodes[i].toObject(), settings = node["properties"].toObject();
            const QString id = node["id"].toString();
            if (settings.value("address") == "%DOUT0") trip = id;
            if (settings.value("address") == "%DOUT2") failure = id;
            if (node["type"] == "RECLOSE_79") {
                settings["permit_timeout"] = 5;
                node["properties"] = settings;
                nodes[i] = node;
                ++changed;
            } else if (node["type"] == "BoolRegister" && !isGone) {
                for (qsizetype w = wires.size() - 1; w >= 0; --w) {
                    if (wires.at(w)["toNodeId"] == id || wires.at(w)["fromNodeId"] == id) wires.removeAt(w);
                }
                nodes.removeAt(i);
                isGone = true;
                ++changed;
            }
        }
        QJsonObject source;
        for (const QJsonValue& wire : wires) {
            if (!trip.isEmpty() && wire["toNodeId"] == trip) source = wire.toObject();
        }
        for (qsizetype w = 0; w < wires.size(); ++w) {
            QJsonObject wire = wires[w].toObject();
            if (source.isEmpty() || wire["toNodeId"] != failure) continue;
            wire["fromNodeId"] = source["fromNodeId"];
            wire["fromPinName"] = source["fromPinName"];
            wires[w] = wire;
            ++changed;
        }
        graph["nodes"] = nodes;
        graph["connections"] = wires;
        graphs[g] = graph;
    }
    root["graphs"] = graphs;
    QFile out(path);
    return changed == 5 && out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(root).toJson()) > 0;
}

} // namespace

int captureGuideFigures(const QString& folder, const QString& theme)
{
    if (!QDir().mkpath(folder)) return 1;
    g_folder = folder;
    Camera camera(folder);
    AppSettings::setHardwareAccelerationEnabled(false);
    LogicElementsIDE::setAutoLoadLastProject(false);
    TitleBar::installForDialogs();
    ThemeManager::instance()->applyTheme(theme);
    if (theme == "studio_light") writeElementList(folder);

    { // The example project
        LogicElementsIDE window;
        window.resize(1360, 800);
        showHidden(window);
        if (!window.openProjectFile(QFileInfo("examples/Line_Terminal_Protection.lep").absoluteFilePath())) camera.fail("example");
        window.setMaximized(false);
        window.resize(1360, 800);
        settle();
        auto* scene = window.currentScene();
        auto fit = [&] {
            scene->clearSelection();
            scene->views().first()->fitInView(scene->itemsBoundingRect().adjusted(-40, -40, 40, 40), Qt::KeepAspectRatio);
        };
        fit();
        NodeBase* relay = nullptr;
        for (NodeBase* node : window.projectModel()->graphs().value(0)->nodes()) {
            if (!relay && node->nodeType() == "DIST_21") relay = node;
        }
        if (relay) relay->setSelected(true);
        window.consolePanel()->clear(); // it names a folder of this computer
        window.consolePanel()->logInfo("Project opened: Line_Terminal_Protection.lep");
        window.dockLayoutManager()->consoleDock()->setMinimumHeight(150);
        window.resizeDocks({window.dockLayoutManager()->consoleDock()}, {150}, Qt::Vertical);
        settle(400);
        fit();
        if (relay) relay->setSelected(true);
        settle(200);
        camera.shoot(&window, "window");
        window.dockLayoutManager()->consoleDock()->hide();
        window.dockLayoutManager()->disasmDock()->hide();
        window.dockLayoutManager()->terminalDock()->hide();

        window.dockLayoutManager()->propertiesDock()->setMinimumWidth(430);
        settle(300);
        camera.shoot(window.dockLayoutManager()->rightTabWidget(), "inspector");
        window.consolePanel()->clear();
        window.compileCircuit();
        settle(300);
        window.dockLayoutManager()->consoleDock()->show();
        window.dockLayoutManager()->consoleDock()->raise();
        window.dockLayoutManager()->consoleDock()->setMinimumHeight(190);
        settle(300);
        camera.shoot(window.consolePanel(), "compile-log");
        window.dockLayoutManager()->disasmDock()->show();
        window.dockLayoutManager()->disasmDock()->raise();
        window.dockLayoutManager()->disasmDock()->setMinimumHeight(440);
        settle(300);
        camera.shoot(window.dockLayoutManager()->disasmDock()->widget(), "disassembly");
        window.dockLayoutManager()->consoleDock()->hide();
        window.dockLayoutManager()->disasmDock()->hide();
        window.dockLayoutManager()->terminalDock()->hide();
        window.dockLayoutManager()->showBoardPanel();
        window.resize(1360, 860); // the whole panel, down to Read Live Timing
        settle(400);
        camera.shoot(window.dockLayoutManager()->rightTabWidget(), "target-board");
        window.resize(1360, 800);
        {
            // Connect & Upload, with a board on the cable that isn't the project's
            SimulatedBoard board(*window.comms());
            QCoreApplication::processEvents();
            board.exchange();
            BoardWindow* boardWindow = window.hardwareController()->boardWindow();
            boardWindow->resize(560, 600);
            window.hardwareController()->updateBoardWindow();
            showHidden(*boardWindow);
            settle(300);
            camera.shoot(boardWindow, "connect-upload");
            boardWindow->hide();
            window.comms()->disconnectFromPort();
        }
        window.hardwareController()->updateBoardWindow();
        {
            ProjectSettingsDialog settings(window.projectModel(), window.projectModel()->boardProfile(), &window);
            settings.resize(980, 640);
            showHidden(settings);
            QTreeWidgetItemIterator it(settings.categoryTree());
            for (; *it; ++it) {
                const QString name = (*it)->text(0);
                const char* file = name == "Project Metadata"       ? "settings-metadata"
                                   : name == "Target Hardware"      ? "settings-target"
                                                                    : nullptr;
                if (!file) continue;
                settings.categoryTree()->setCurrentItem(*it);
                settle(200);
                camera.shoot(&settings, file);
            }
        }
        {
            // Changing the board of the example: what doesn't fit, and the question before it changes
            ProjectSettingsDialog settings(window.projectModel(), window.boardPanel()->currentProfile(), &window);
            settings.setReviewer([&window](const BoardProfile& to) { return window.boardController()->reviewBoardChange(to); });
            BoardProfile nucleo = BoardProfile::builtinProfiles().value("STM32F401RE-Nucleo");
            settings.proposeBoard(nucleo, "file");
            settings.resize(980, 760);
            showHidden(settings);
            settle(200);
            camera.shoot(&settings, "change-board");
            bool framed = false;
            QTimer::singleShot(300, [&] {
                for (QWidget* top : QApplication::topLevelWidgets()) {
                    auto* box = qobject_cast<QMessageBox*>(top);
                    if (!box || box->objectName() != "changeBoardDialog") continue;
                    framed = box->layout() && qobject_cast<TitleBar*>(box->layout()->menuBar());
                    camera.shoot(box, "change-board-confirm");
                    box->reject();
                }
            });
            settings.accept();
            std::cout << (framed ? "change-board-confirm has the title bar" : "FAILED change-board-confirm has no title bar") << std::endl;
            if (!framed) camera.fail("change-board-confirm");
        }
        {
            // A board with names, two of which the project changes
            ProjectModel project;
            project.setPinAliases({{"%DIN1", "START_PB"}, {"%DIN2", "STOP_PB"}});
            ProjectSettingsDialog settings(&project, BoardProfile::builtinProfiles().value("STM32F401RE-Nucleo"), &window);
            settings.resize(980, 640);
            showHidden(settings);
            for (QTreeWidgetItemIterator it(settings.categoryTree()); *it; ++it) {
                if ((*it)->text(0) == "Digital Inputs") settings.categoryTree()->setCurrentItem(*it);
            }
            settle(200);
            camera.shoot(&settings, "settings-inputs");
        }
        {
            NewProjectWizard wizard(QDir::toNativeSeparators(QDir::homePath() + "/Projects"), &window);
            wizard.selectBoard("STM32F401RE-Nucleo");
            showHidden(wizard);
            camera.shoot(&wizard, "new-project-board");
            wizard.next();
            wizard.nameEdit()->setText("Pump Station 3");
            wizard.descriptionEdit()->setPlainText("Runs the two pumps of the west basin, and trips them on low level.");
            wizard.authorEdit()->setText("A. Engineer");
            wizard.siteEdit()->setText("West Basin");
            wizard.next();
            wizard.mainsRateButton()->setChecked(true);
            camera.shoot(&wizard, "new-project-timing");
        }
        {
            ElementDocDialog docs(&window);
            docs.showElement("TON");
            showHidden(docs);
            camera.shoot(&docs, "element-reference");
        }
        {
            ApplicationOptionsDialog options(&window);
            showHidden(options);
            options.tabWidget()->setCurrentIndex(3);
            camera.shoot(&options, "options-theme");
        }
        window.projectModel()->setModified(false);
        window.hide();
    }

    { // Sheets drawn here
        LogicElementsIDE window;
        window.resize(1360, 800);
        showHidden(window);
        window.setMaximized(false);
        window.resize(1360, 800);
        window.dockLayoutManager()->consoleDock()->hide();
        window.dockLayoutManager()->disasmDock()->hide();
        window.dockLayoutManager()->terminalDock()->hide();
        settle();

        if (auto* search = window.dockLayoutManager()->nodePaletteDock()->findChild<QLineEdit*>()) {
            window.dockLayoutManager()->nodePaletteDock()->setMinimumWidth(300);
            search->setText("timer");
            settle(200);
            camera.shoot(window.dockLayoutManager()->nodePaletteDock()->widget(), "catalog");
            search->clear();
        } else camera.fail("catalog");

        {
            freshSheet(window, "Conveyor");
            Sheet sheet(window);
            const StartStop s = drawStartStop(sheet);
            sheet.shoot(camera, "first-circuit");
            for (NodeBase* n : {s.start, s.latch}) for (NodePin* pin : n->outputPins()) pin->setSignalActive(true);
            sheet.shoot(camera, "telemetry");
            for (NodeBase* n : {s.start, s.latch}) for (NodePin* pin : n->outputPins()) pin->setSignalActive(false);
            window.consolePanel()->clear();
            window.compileCircuit();
            settle();
            window.dockLayoutManager()->consoleDock()->show();
            window.dockLayoutManager()->consoleDock()->setMinimumHeight(190);
            window.dockLayoutManager()->consoleDock()->raise();
            settle(300);
            camera.shoot(window.consolePanel(), "first-log");
            window.dockLayoutManager()->consoleDock()->hide();
            window.dockLayoutManager()->disasmDock()->hide();
            window.dockLayoutManager()->terminalDock()->hide();

            s.start->setSerEnabled(true);
            s.start->setSerTrigger("rising");
            s.motor->setSerEnabled(true);
            s.motor->setSerTrigger("both");
            window.overlayModeController()->setOverlayMode(OverlayMode::SER);
            sheet.shoot(camera, "overlay-ser");
            window.overlayModeController()->setOverlayMode(OverlayMode::Normal);
        }
        {
            freshSheet(window, "Types");
            Sheet sheet(window);
            auto* b = sheet.add("BoolRegister", {0, 0});
            auto* bn = sheet.add("NOT", {220, 0});
            sheet.wire(b, 0, bn, 0);
            auto* i = sheet.add("IntRegister", {0, 110});
            auto* i2 = sheet.add("IntRegister", {220, 110});
            sheet.wire(i, 0, i2, 0);
            auto* f = sheet.add("FloatRegister", {0, 220});
            auto* fa = sheet.add("ABS", {220, 220});
            sheet.wire(f, 0, fa, 0);
            auto* c = sheet.add("ComplexRegister", {0, 330});
            auto* c2 = sheet.add("ComplexRegister", {220, 330});
            sheet.wire(c, 0, c2, 0);
            sheet.shoot(camera, "wire-types");
        }
        {
            freshSheet(window, "Align");
            Sheet sheet(window);
            QList<NodeBase*> gates = {sheet.add("AND", {0, 0}), sheet.add("OR", {35, 95}), sheet.add("XOR", {-20, 230})};
            const QRectF area(-60, -30, 250, 400);
            sheet.shootArea(camera, "align-before", area);
            for (NodeBase* n : gates) n->setSelected(true);
            sheet.scene()->alignSelectedNodes(NodeGraphicsScene::AlignType::Left);
            sheet.scene()->distributeSelectedNodes(NodeGraphicsScene::DistributeType::Vertical);
            sheet.scene()->clearSelection();
            sheet.shootArea(camera, "align-after", area);
        }
        {
            freshSheet(window, "Region");
            Sheet sheet(window);
            auto* a = sheet.add("DigitalInput", {0, 0}, {{"address", "%DIN6"}, {"alias", "GUARD_OK"}});
            auto* b = sheet.add("DigitalInput", {0, 110}, {{"address", "%DIN7"}, {"alias", "ESTOP_OK"}});
            auto* g = sheet.add("AND", {240, 40});
            sheet.wire(a, 0, g, 0);
            sheet.wire(b, 0, g, 1);
            for (NodeBase* n : {a, b, g}) n->setSelected(true);
            window.placementController()->createRegionFromSelection({}, "Safety chain");
            sheet.shoot(camera, "region");
        }
        {
            freshSheet(window, "Interlocks");
            Sheet sheet(window);
            auto* in = sheet.add("DigitalInput", {0, 0}, {{"address", "%DIN8"}, {"alias", "LEVEL_HIGH"}});
            auto* t = sheet.add("BoolTag", {240, 0}, {{"direction", "send"}, {"tagName", "TANK_FULL"}});
            sheet.wire(in, 0, t, 0);
            sheet.shoot(camera, "tag-send");
        }
        {
            freshSheet(window, "Pump");
            Sheet sheet(window);
            auto* t = sheet.add("BoolTag", {0, 0}, {{"direction", "receive"}, {"tagName", "TANK_FULL"}});
            auto* n = sheet.add("NOT", {240, 0});
            auto* q = sheet.add("DigitalOutput", {440, 0}, {{"address", "%DOUT5"}, {"alias", "PUMP"}});
            sheet.wire(t, 0, n, 0);
            sheet.wire(n, 0, q, 0);
            sheet.shoot(camera, "tag-receive");
        }
        {
            auto* vm = window.projectModel()->variables();
            vm->clearVariables();
            struct { const char *id, *name, *value, *note; DataType type; } rows[] = {
                {"v1", "LINE_HZ", "60", "Line frequency", DataType::Float},
                {"v2", "SAMPLES", "16", "Samples per cycle", DataType::Integer},
                {"v3", "SCAN_HZ", "LINE_HZ * SAMPLES", "Scan rate that fits both", DataType::Float},
                {"v4", "CT_RATIO", "600 / 5", "Current transformer", DataType::Float},
                {"v5", "PICKUP_A", "480 / CT_RATIO", "Relay pickup, secondary amps", DataType::Float},
                {"v6", "RESTART_MS", "SCAN_HZ > 500 ? 2000 : 4000", "Delay before a restart", DataType::Integer},
            };
            for (const auto& r : rows) {
                auto* v = new VariableDefinition(r.id, r.name);
                v->setDataType(r.type);
                v->setDefaultValue(QString(r.value));
                v->setDescription(r.note);
                vm->registerVariable(v);
            }
            window.dockLayoutManager()->propertiesDock()->setMinimumWidth(620);
            window.dockLayoutManager()->showVariablePanel();
            window.variablePanel()->refreshVariables();
            if (auto* table = window.variablePanel()->findChild<QTableWidget*>()) {
                const int widths[] = {105, 82, 220, 60};
                for (int i = 0; i < 4; ++i) table->setColumnWidth(i, widths[i]);
            }
            settle(400);
            camera.shoot(window.variablePanel(), "variables");
            window.dockLayoutManager()->propertiesDock()->setMinimumWidth(420);
            window.resizeDocks({window.dockLayoutManager()->propertiesDock()}, {420}, Qt::Horizontal);

            freshSheet(window, "Relay");
            Sheet sheet(window);
            auto* relay = sheet.add("OVERCURRENT_51", {0, 0}, {{"pickup", "@PICKUP_A"}});
            if (relay) relay->setSelected(true);
            window.dockLayoutManager()->showPropertiesPanel();
            window.propertiesPanel()->setNode(relay);
            settle(400);
            camera.shoot(window.dockLayoutManager()->rightTabWidget(), "bound-property");
        }
        {
            freshSheet(window, "Line 1");
            Sheet sheet(window);
            const StartStop s = drawStartStop(sheet);
            sheet.shoot(camera, "module-before");
            s.latch->setSelected(true);
            s.delay->setSelected(true);
            const auto made = SubcircuitExtractor::extract({s.latch, s.delay}, "DelayedStart", sheet.scene(), window.projectModel(),
                                                           [](ModuleNode*) {});
            if (!made.success || !made.moduleNode) {
                std::cout << made.errorMessage.toStdString() << std::endl;
                camera.fail("module");
            } else {
                sheet.shoot(camera, "module-after");
                if (auto* delay = s.delay) delay->setPropertyVariable("preset_ms", "DELAY_MS");
                made.moduleDefinition->addParameter("DELAY_MS", DataType::Integer, 2000, "Time from start to output");
                {
                    ModuleDefinitionDialog dialog(made.moduleDefinition, &window);
                    dialog.resize(760, 460);
                    showHidden(dialog);
                    dialog.setCurrentTab(1);
                    camera.shoot(&dialog, "module-parameters");
                }
                made.moduleNode->setSelected(true);
                window.propertiesPanel()->setNode(made.moduleNode);
                settle(300);
                camera.shoot(window.dockLayoutManager()->rightTabWidget(), "module-instance");
                window.moduleWorkspaceController()->openModuleEditor(made.moduleDefinition);
                settle(400);
                camera.shoot(&window, "module-editor");
                window.tabWidget()->setCurrentIndex(0);
            }
        }
        {
            CodeBlockEditorDialog editor(kPickupCode, {port("current", "float"), port("pickup", "float")}, {port("trip", "bool")},
                                         &window, "", "", "Held overcurrent");
            editor.resize(1000, 600);
            showHidden(editor);
            editor.onValidateCode();
            camera.shoot(&editor, "hdl-editor");
            auto* edit = editor.editor();
            QTextCursor c = edit->textCursor();
            c.setPosition(static_cast<int>(edit->toPlainText().indexOf("min(over")) + 1);
            c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            edit->setTextCursor(c);
            settle(50);
            editor.assist()->complete(true);
            settle();
            camera.shoot(&editor, "hdl-completion");
            editor.assist()->hide();
            edit->setPlainText(QString(kPickupCode).replace("trip = over >= 5;", "trip = over >= 5 && !blocked;"));
            editor.onValidateCode();
            settle();
            camera.shoot(&editor, "hdl-problems");
        }
        if (NodeBase* filter = NodeFactory::instance()->createNode("BIQUAD")) {
            DspFilterDesignerDialog designer(filter, 1000.0, &window);
            showHidden(designer);
            settle(400);
            camera.shoot(&designer, "filter-designer");
            delete filter;
        }
        {
            CustomNodeDefinition node;
            node.typeId = "StepperDriver";
            node.displayName = "Stepper driver";
            node.category = "Motion";
            node.description = "Moves a stepper motor to a position.";
            node.functionId = 12;
            node.cFunction = "bsp_stepper_step";
            node.cHeader = "<bsp_stepper.h>";
            node.addInput("Enable", DataType::Boolean);
            node.addInput("Target", DataType::Integer);
            CustomNodeEditorDialog dialog(node, &window);
            showHidden(dialog);
            camera.shoot(&dialog, "custom-node");
        }
        window.projectModel()->setModified(false);
        window.hide();
    }
    { // A motor that draws too much current, recorded by a simulated board
        LogicElementsIDE window;
        window.resize(1360, 800);
        showHidden(window);
        freshSheet(window, "Motor");
        Sheet sheet(window);
        auto* input = sheet.add("AnalogInput", {0, 0}, {{"channel", 0}, {"mode", "float"}, {"raw_max", 4000.0}, {"scale_max", 20.0}});
        auto* amps = sheet.add("FloatRegister", {220, 0}, {{"address", "%F0"}});
        auto* limit = sheet.add("Constant", {220, 120}, {{"dataType", "Float"}, {"value", 12.0}});
        auto* over = sheet.add("CMP_GT", {440, 40});
        auto* trip = sheet.add("BoolRegister", {640, 40}, {{"address", "%B0"}});
        auto* trigger = sheet.add("EVENT_REC_TRIG", {860, 0});
        auto* invert = sheet.add("NOT", {860, 120});
        auto* run = sheet.add("BoolRegister", {1040, 120}, {{"address", "%B1"}});
        auto* motor = sheet.add("DigitalOutput", {1260, 120}, {{"address", "%DOUT4"}, {"alias", "MOTOR"}});
        struct { NodeBase* node; const char* alias; } registers[] = {{amps, "AMPS"}, {trip, "TRIP"}, {run, "RUN"}};
        for (const auto& r : registers) {
            if (!r.node) continue;
            r.node->setProperty("alias", r.alias);
            r.node->syncConfiguration();
            r.node->setEventRecLevelEnabled(1, true);
        }
        if (auto* constant = qobject_cast<ConstantNode*>(limit)) constant->syncConfiguration();
        sheet.wire(input, 0, amps, 0);
        sheet.wire(amps, 0, over, 0);
        sheet.wire(limit, 0, over, 1);
        sheet.wire(over, 0, trip, 0);
        sheet.wire(trip, 0, trigger, 0);
        sheet.wire(trip, 0, invert, 0);
        sheet.wire(invert, 0, run, 0);
        sheet.wire(run, 0, motor, 0);
        EventRecorderConfig config;
        config.levels[0].length = 96;
        config.levels[0].preTrigger = 32;
        window.projectModel()->setEventRecorderConfig(config);

        ProjectSettingsDialog settings(window.projectModel(), window.projectModel()->boardProfile(), &window);
        settings.resize(980, 640);
        showHidden(settings);
        for (QTreeWidgetItemIterator it(settings.categoryTree()); *it; ++it) {
            if ((*it)->text(0) == "Event Recorder & SER") settings.categoryTree()->setCurrentItem(*it);
        }
        camera.shoot(&settings, "settings-recorder");
        settings.hide();

        window.compileCircuit();
        BoardComms comms;
        SimulatedBoard board(comms);
        EventViewerDialog viewer(&window, &comms, window.projectModel());
        viewer.setNameSource([&](bool) { return window.compilationController()->recordedLevels(); });
        viewer.resize(1100, 620);
        showHidden(viewer);
        if (!board.load(window.compilationController()->latestBinary())) camera.fail("event-viewer program");
        auto overload = [&](double ripple) {
            for (int i = 0; i < 200; ++i) {
                const double t = i / 1000.0;
                const double load = 8.0 + (i > 60 ? 6.0 * (1.0 - std::exp(-(i - 60) / 25.0)) : 0.0);
                board.setAnalog(0, static_cast<float>(200.0 * (load + ripple * std::sin(2 * 3.14159265 * 60 * t))));
                board.scan();
            }
        };
        overload(0.4);
        viewer.pollDevice();
        board.exchange();
        settle(300);
        auto* tab = qobject_cast<EventTabWidget*>(viewer.eventTabWidget()->currentWidget());
        if (tab && viewer.eventCount() == 1 && !viewer.events().first().unnamed) {
            auto* digital = tab->activePlot();
            auto* analog = tab->addGraphPlot();
            for (const auto& signal : tab->eventData().signalList) (signal.isDigital ? digital : analog)->addSignal(signal.address);
        } else {
            camera.fail("event-viewer record");
        }
        settle(300);
        camera.shoot(&viewer, "event-viewer");
        viewer.hide();

        // The same again with a sequence of events. The simulated board has no room for both.
        for (NodeBase* node : {trip, run, motor}) {
            if (!node) continue;
            node->setSerEnabled(true);
            node->setSerTrigger("both");
        }
        config.off = true;
        window.projectModel()->setEventRecorderConfig(config);
        window.compileCircuit();
        if (!board.load(window.compilationController()->latestBinary())) camera.fail("ser-viewer program");
        overload(0.8); // TRIP switches a few times
        SerViewerDialog list(&window, &comms, window.projectModel());
        list.setNameSource([&](bool) { return window.compilationController()->serPrograms(); });
        list.resize(980, 460);
        showHidden(list);
        list.pollDevice();
        board.exchange();
        settle(100);
        if (list.eventCount() < 3 || list.events().last().alias.startsWith('%')) camera.fail("ser-viewer changes");
        camera.shoot(&list, "ser-viewer");
        list.hide();
        window.projectModel()->setModified(false);
        window.hide();
    }

    { // The feeder relay
        LogicElementsIDE window;
        showHidden(window);
        if (!window.openProjectFile(QFileInfo("examples/Feeder_Relay.lep").absoluteFilePath())) camera.fail("feeder");
        settle();
        for (int tab = 0; tab < window.tabWidget()->count(); ++tab) {
            if (window.tabWidget()->tabText(tab) == "Reclosing") window.tabWidget()->setCurrentIndex(tab);
        }
        window.setMaximized(false);
        window.resize(1360, 800);
        window.dockLayoutManager()->propertiesDock()->setMinimumWidth(760);
        window.dockLayoutManager()->showVariablePanel();
        window.variablePanel()->scopeCombo()->setCurrentIndex(2); // only this sheet
        if (auto* table = window.variablePanel()->findChild<QTableWidget*>()) {
            const int widths[] = {105, 82, 130, 70};
            for (int i = 0; i < 4; ++i) table->setColumnWidth(i, widths[i]);
            if (table->rowCount() != 9) camera.fail("feeder-variables rows");
        }
        settle(400);
        camera.shoot(window.variablePanel(), "feeder-variables");

        ModuleDefinition* phasors = nullptr;
        for (ModuleDefinition* module : window.projectModel()->modules()) if (module->moduleName() == "ThreePhase") phasors = module;
        if (phasors) {
            window.moduleWorkspaceController()->openModuleEditor(phasors);
            settle(400);
            Sheet(window).shoot(camera, "feeder-phasors");
        } else camera.fail("feeder-phasors");
        window.projectModel()->setModified(false);
        window.hide();
    }

    { // The feeder relay beside the one of another feeder
        LogicElementsIDE window;
        showHidden(window);
        const QString example = QFileInfo("examples/Feeder_Relay.lep").absoluteFilePath();
        QTemporaryDir folder;
        const QString other = folder.filePath("Feeder_2.lep");
        if (!window.openProjectFile(example) || !writeSecondFeeder(example, other) || !window.compareController()->compareWithFile(other, false)) {
            camera.fail("compare");
        } else {
            CompareWindow* compare = window.compareController()->window();
            compare->resize(980, 560);
            showHidden(*compare);
            QTreeWidget* tree = compare->tree();
            for (QTreeWidgetItemIterator it(tree); *it; ++it) {
                if ((*it)->childCount() > 0 && (*it)->text(0) == "_51P1P") (*it)->setExpanded(true);
            }
            settle(300);
            camera.shoot(compare, "compare");
            HistoryPanel* history = window.panels().history;
            window.dockLayoutManager()->propertiesDock()->setMinimumWidth(430);
            QSettings(AppSettings::settingsFilePath(), QSettings::IniFormat).setValue("user/name", "K. Moor"); // of these pictures only
            for (QDockWidget* dock : {window.dockLayoutManager()->consoleDock(), window.dockLayoutManager()->disasmDock(), window.dockLayoutManager()->terminalDock()}) dock->hide();
            window.dockLayoutManager()->showHistoryPanel();
            history->showHistory(exampleHistory());
            history->select({{HistoryPlace::Kind::Mark, 0}, {HistoryPlace::Kind::Mark, 2}});
            window.resize(1360, 680);
            settle(300);
            camera.shoot(window.dockLayoutManager()->rightTabWidget(), "history");
            const QString report = QDir(folder.path()).filePath("report.pdf");
            if (!compare->saveReport(report)) camera.fail("compare report");
            else if (qEnvironmentVariableIsSet("LE_KEEP_REPORT")) QFile::copy(report, QDir(g_folder).filePath("compare-report.pdf"));
            compare->hide();
        }
        window.projectModel()->setModified(false);
        window.hide();
    }

    { // The transformer relay
        LogicElementsIDE window;
        showHidden(window);
        if (!window.openProjectFile(QFileInfo("examples/Transformer_Relay.lep").absoluteFilePath())) camera.fail("transformer");
        settle();
        window.setMaximized(false);
        window.resize(1360, 800);
        ModuleDefinition* differential = nullptr;
        for (ModuleDefinition* module : window.projectModel()->modules()) if (module->moduleName() == "Differential") differential = module;
        if (differential) {
            window.moduleWorkspaceController()->openModuleEditor(differential);
            settle(400);
            Sheet(window).shoot(camera, "transformer-differential");
        } else camera.fail("transformer-differential");
        window.projectModel()->setModified(false);
        window.hide();
    }
    return camera.ok() ? 0 : 1;
}

} // namespace LogicElements
