#include "stdafx.h"
#include "BoardController.h"
#include "CompilationController.h"
#include "HardwareController.h"
#include "SheetController.h"
#include "../boards/BoardPanel.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../canvas/NodeGraphicsView.h"
#include "../comms/BoardComms.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectInfo.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../nodes/CustomNodeDefinition.h"
#include "../nodes/NodeDefaultConfigurator.h"
#include "../nodes/NodeFactory.h"
#include "../panels/ConsolePanel.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../settings/AppSettings.h"
#include "../widgets/Messages.h"
#include <QtCore/QDir>
#include <QtCore/QMap>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGraphicsScene>

BoardController::BoardController(QWidget* window, ProjectModel* project, const IdePanels& panels, SheetController* sheets, BoardComms* comms,
                                 CompilationController* compilation, HardwareController* hardware, QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_projectModel(project)
    , m_panels(panels)
    , m_sheets(sheets)
    , m_comms(comms)
    , m_compilation(compilation)
    , m_hardware(hardware)
{
    connect(m_panels.board, &BoardPanel::openProjectSettingsRequested, this, [this] { changeBoard(); });
    connect(m_panels.board, &BoardPanel::changeBoardRequested, this, [this](const BoardProfile& board) { changeBoard(&board, "live"); });
    connect(m_panels.board, &BoardPanel::userConfigSaved, this, [this](const QString& name, const QString& path) {
        m_panels.console->logInfo(QString("Saved board profile '%1' to configs library: %2").arg(name, path));
    });
    connect(m_comms, &BoardComms::customNodesReceived, this, &BoardController::onCustomNodesReceived);
}

/** Of the sheets and the modules that are open or were */
static QList<NodeGraph*> graphsOf(const ProjectModel* project)
{
    QList<NodeGraph*> graphs = project->graphs();
    for (const ModuleDefinition* module : project->modules()) graphs.append(module ? module->graph() : nullptr);
    graphs.removeAll(nullptr);
    return graphs;
}

/** Calls the action with the element if it is a pin of the board */
template <typename Action>
static void withPin(NodeBase* node, Action action)
{
    if (auto* in = qobject_cast<DigitalInputNode*>(node)) action(in);
    else if (auto* out = qobject_cast<DigitalOutputNode*>(node)) action(out);
    else if (auto* analogIn = qobject_cast<AnalogInputNode*>(node)) action(analogIn);
    else if (auto* analogOut = qobject_cast<AnalogOutputNode*>(node)) action(analogOut);
}

void BoardController::useBoard(BoardProfile board)
{
    board.applyOverrides(m_projectModel->pinAliases(), m_projectModel->pinDebounceOverrides());
    m_projectModel->setBoardProfile(board);
    m_projectModel->setTargetDevice(board.name());
    m_panels.board->setProfile(board);
    m_hardware->updateBoardStatus();
    m_panels.properties->setBoardProfile(board);
    m_panels.palette->setBoardProfile(board);
    syncCustomNodes(board);
    synchronizeAllNodeAliases(board);
    m_compilation->syncCircuitUsage();
}

void BoardController::useBoardOfProject()
{
    const BoardProfile board = m_projectModel->boardProfile();
    if (board.toJson() != m_panels.board->currentProfile().toJson()) useBoard(board);
}

void BoardController::synchronizeAllNodeAliases(const BoardProfile& board)
{
    for (const NodeGraph* graph : graphsOf(m_projectModel)) {
        for (NodeBase* node : graph->nodes()) {
            withPin(node, [&](auto* pin) {
                pin->setAlias(NodeDefaultConfigurator::getEffectiveAlias(pin->address(), board, m_projectModel));
                pin->update();
            });
        }
    }
    repaintSheets();
}

void BoardController::repaintSheets()
{
    for (NodeGraphicsView* view : m_sheets->views()) {
        if (view->scene()) view->scene()->update();
        view->viewport()->update();
    }
}

BoardChange BoardController::reviewBoardChange(const BoardProfile& to)
{
    m_sheets->syncProjectModel();
    const BoardProfile from = m_panels.board->currentProfile();
    BoardChange change = BoardChange::compare(from, to);

    QMap<QString, int> missingPins;
    QMap<QString, int> missingElements;
    for (const NodeGraph* graph : graphsOf(m_projectModel)) {
        for (NodeBase* node : graph->nodes()) {
            withPin(node, [&](const auto* pin) {
                if (!pin->address().isEmpty() && !to.hasPin(pin->address())) missingPins[pin->address()]++;
            });
            const QString type = node->nodeType();
            const CustomNodeDefinition* had = from.findCustomNode(type);
            if (!had) continue;
            const CustomNodeDefinition* has = to.findCustomNode(type);
            if (!has) {
                missingElements[type]++;
            } else if (has->functionId != had->functionId) {
                change.problems << tr("The custom element %1 is function %2 here, but function %3 on %4.")
                                       .arg(type).arg(had->functionId).arg(has->functionId).arg(to.name());
            }
        }
    }
    for (auto it = missingPins.cbegin(); it != missingPins.cend(); ++it) {
        const QString name = from.getPinAlias(it.key());
        change.problems << tr("%1 has no pin %2%3, which %4 element%5 use%6.")
                               .arg(to.name(), it.key(), name.isEmpty() ? QString() : QString(" (%1)").arg(name))
                               .arg(it.value()).arg(it.value() == 1 ? "" : "s").arg(it.value() == 1 ? "s" : "");
    }
    for (auto it = missingElements.cbegin(); it != missingElements.cend(); ++it) {
        change.problems << tr("%1 doesn't have the custom element %2, which is used %3 time%4.")
                               .arg(to.name(), it.key()).arg(it.value()).arg(it.value() == 1 ? "" : "s");
    }
    for (const QString& problem : newCompileProblems(from, to)) {
        if (!change.problems.contains(problem)) change.problems << problem;
    }
    if (from.customNodes().size() && !to.customNodes().size()) {
        change.resets << tr("The custom elements of %1 leave the catalog.").arg(from.name());
    }
    return change;
}

/** What only the new board objects to: the circuit may not compile on the old one either */
QStringList BoardController::newCompileProblems(const BoardProfile& from, const BoardProfile& to)
{
    const QStringList before = m_compilation->checkBoard(from);
    QStringList found;
    for (const QString& problem : m_compilation->checkBoard(to)) {
        if (!before.contains(problem)) found << problem;
    }
    return found;
}

void BoardController::changeBoard(const BoardProfile* proposed, const QString& kind)
{
    m_sheets->syncProjectModel();
    const BoardProfile before = m_panels.board->currentProfile();
    ProjectSettingsDialog dlg(m_projectModel, before, m_window);
    dlg.setReviewer([this](const BoardProfile& to) { return reviewBoardChange(to); });
    dlg.setBoardConnected(m_comms->isConnected());
    if (m_comms->isConnected()) dlg.setLiveBoard(m_comms->lastProfile());
    if (proposed) dlg.proposeBoard(*proposed, kind);
    else if (!kind.isEmpty()) dlg.showTargetHardware();
    if (!runDialog(dlg)) return;

    const BoardProfile chosen = dlg.selectedProfile();
    const bool changed = dlg.boardChanged();
    const BoardChange change = dlg.boardChange();
    takeSettings(dlg);
    useBoard(chosen);
    if (changed) announceChange(before, chosen, change);
    m_panels.properties->setScanRateHz(m_projectModel->scanRateHz());
    repaintSheets();
    m_panels.properties->updateProperties();
    m_panels.variables->refreshVariables();
}

bool BoardController::runDialog(ProjectSettingsDialog& dlg)
{
    // Read from Board: the answer comes later
    bool asked = false;
    connect(&dlg, &ProjectSettingsDialog::queryLiveBoardRequested, this, [this, &asked] {
        asked = true;
        m_hardware->queryBoard();
    });
    const auto caps = connect(m_comms, &BoardComms::capsReceived, &dlg, [&dlg, &asked](const BoardProfile& board) {
        if (asked) dlg.proposeBoard(board, "live");
        else dlg.setLiveBoard(board);
        asked = false;
    });
    m_changeBoardDialog = &dlg;
    const bool accepted = dlg.exec() == QDialog::Accepted;
    m_changeBoardDialog = nullptr;
    disconnect(caps);
    return accepted;
}

void BoardController::takeSettings(const ProjectSettingsDialog& dlg)
{
    if (!dlg.projectName().isEmpty()) {
        m_projectModel->setProjectName(dlg.projectName());
        emit projectRenamed();
    }
    if (!dlg.projectVersion().isEmpty()) m_projectModel->setProjectVersion(dlg.projectVersion());
    ProjectInfo info = m_projectModel->projectInfo();
    info.description = dlg.projectDescription();
    m_projectModel->setProjectInfo(info);
    m_projectModel->setPinAliases(dlg.nameOverrides());
    m_projectModel->setPinDebounceOverrides(dlg.debounceOverrides());
    m_projectModel->setModified(true);
}

void BoardController::announceChange(const BoardProfile& from, const BoardProfile& to, const BoardChange& change)
{
    m_compilation->clearResults();
    m_panels.board->hideDiscoveredBanner();
    m_panels.console->logInfo(QString("The board of this project is now %1 (was %2).").arg(to.name(), from.name()));
    for (const QString& problem : change.problems) m_panels.console->logWarning("  " + problem);
    if (!change.problems.isEmpty()) m_panels.console->logWarning(QString("  Change the circuit for %1 before you compile.").arg(to.name()));
}

void BoardController::syncCustomNodes(const BoardProfile& board)
{
    NodeFactory* factory = NodeFactory::instance();
    for (const auto& old : factory->getRegisteredCustomNodes()) factory->unregisterCustomNode(old.typeId);
    for (const auto& definition : board.customNodes()) factory->registerCustomNode(definition);
    m_panels.palette->populateNodeTree();
}

void BoardController::importCustomNodes()
{
    const QString fileName = QFileDialog::getOpenFileName(m_window, "Import Custom Node(s)", AppSettings::lastOpenLocation(), "JSON Files (*.json)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastOpenLocation(fileName);

    QString error;
    QList<CustomNodeDefinition> imported = CustomNodeDefinition::loadPackageFromFile(fileName, &error);
    if (imported.isEmpty()) {
        const CustomNodeDefinition single = CustomNodeDefinition::loadFromFile(fileName, &error);
        if (!single.typeId.isEmpty()) imported.append(single);
    }
    if (imported.isEmpty()) {
        Messages::error(m_window, "Import Error", QString("Failed to load custom node(s):\n%1").arg(error.isEmpty() ? "No valid definitions found." : error));
        return;
    }

    BoardProfile board = m_panels.board->currentProfile();
    for (const auto& definition : imported) board.addCustomNode(definition);
    m_panels.board->setProfile(board);
    syncCustomNodes(board);
    m_panels.console->logInfo(QString("Imported %1 custom node(s) into current board profile '%2'.").arg(imported.size()).arg(board.name()));
    Messages::inform(m_window, "Import Successful", QString("Successfully imported %1 custom node(s).").arg(imported.size()));
}

void BoardController::exportCustomNodes()
{
    const BoardProfile board = m_panels.board->currentProfile();
    const QList<CustomNodeDefinition> nodes = board.customNodes();
    if (nodes.isEmpty()) {
        Messages::inform(m_window, "Export Custom Nodes", "The current board profile has no custom nodes to export.");
        return;
    }
    const QString proposed = QDir(AppSettings::lastSaveLocation()).filePath(QString("%1_custom_nodes.json").arg(board.targetArch().toLower()));
    const QString fileName = QFileDialog::getSaveFileName(m_window, "Export Custom Nodes Package", proposed, "JSON Files (*.json)");
    if (fileName.isEmpty()) return;
    AppSettings::setLastSaveLocation(fileName);

    QString error;
    if (!CustomNodeDefinition::savePackageToFile(fileName, nodes, &error)) {
        Messages::error(m_window, "Export Error", QString("Failed to export custom nodes:\n%1").arg(error));
        return;
    }
    m_panels.console->logInfo(QString("Exported %1 custom node(s) to %2").arg(nodes.size()).arg(fileName));
    Messages::inform(m_window, "Export Successful", QString("Successfully exported %1 custom node(s) to:\n%2").arg(nodes.size()).arg(fileName));
}

void BoardController::onCustomNodesReceived(const QList<CustomNodeDefinition>& nodes)
{
    if (nodes.isEmpty()) return;
    // They belong to the board on the cable. The project keeps its own until the user takes over the board.
    m_panels.board->updateLiveBoard(m_comms->lastProfile());
    QStringList names;
    for (const auto& definition : nodes) names << definition.displayName;
    m_panels.console->logInfo(QString("Custom elements on the connected board: %1").arg(names.join(", ")));
}
