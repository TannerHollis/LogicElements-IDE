#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "ui_LogicElementsIDE.h"
#include "src/boards/BoardPanel.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/clipboard/ClipboardManager.h"
#include "src/comms/BoardComms.h"
#include "src/controllers/BoardController.h"
#include "src/controllers/CanvasActionController.h"
#include "src/controllers/CompareController.h"
#include "src/controllers/CompilationController.h"
#include "src/controllers/ExportController.h"
#include "src/controllers/HardwareController.h"
#include "src/controllers/HelpController.h"
#include "src/controllers/ModuleWorkspaceController.h"
#include "src/controllers/OverlayModeController.h"
#include "src/controllers/PlacementController.h"
#include "src/controllers/ProjectManager.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/ToolBarManager.h"
#include "src/dialogs/ApplicationOptionsDialog.h"
#include "src/models/ProjectModel.h"
#include "src/modules/ModuleManager.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/serialization/JsonSerializer.h"
#include "src/settings/AppSettings.h"
#include "src/styles/ThemeManager.h"
#include "src/utils/TestRun.h"
#include "src/variables/VariableManager.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/viewers/SerViewerDialog.h"
#include <QtCore/QFile>
#include <QtCore/QSettings>
#include <QtGui/QCloseEvent>
#include <QtGui/QIcon>
#include <QtGui/QKeyEvent>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

using LogicElements::EventViewerDialog;
using LogicElements::SerViewerDialog;

bool LogicElementsIDE::s_autoLoadLastProject = true;

void LogicElementsIDE::setAutoLoadLastProject(bool enable)
{
    s_autoLoadLastProject = enable;
}

LogicElementsIDE::LogicElementsIDE(QWidget* parent)
    : IdeWindow(parent)
    , m_projectModel(new ProjectModel(this))
    , m_serializer(new JsonSerializer(this))
    , m_comms(std::make_unique<BoardComms>())
{
    Ui::LogicElementsIDEClass().setupUi(this);
    setWindowTitle("LogicElements IDE");
    setWindowIcon(QIcon(":/LogicElementsIDE/resources/icons/app_icon.svg"));
    resize(1400, 900);

    ClipboardManager::instance()->setProjectModel(m_projectModel);
    AppSettings::ensureDirectoriesAndMigrate();
    ModuleManager::instance()->ensureModulesDirectory();
    ModuleManager::instance()->loadAllModules();
    VariableManager::instance()->loadVariables();

    createParts();
    setupCentralWidget();
    connectSheets();
    connectProject();
    connectPalette();
    connectVariables();
    connectActions();
    connectToolBars();
    m_docks->restoreWindowStateAndGeometry();

    if (!openLastProject()) {
        m_startedEmpty = true;
        m_sheets->createSheet();
        m_projectModel->setModified(false);
    }
    m_undo->reset();
    ThemeManager::instance()->applyTheme(AppSettings::currentThemeId(), this);
    m_boards->syncCustomNodes(boardPanel()->currentProfile());
    m_hardware->refreshPorts();
}

void LogicElementsIDE::createParts()
{
    m_menus = std::make_unique<MenuActionManager>(this);
    m_toolBars = std::make_unique<ToolBarManager>(this, actions());
    m_docks = std::make_unique<DockLayoutManager>(this, actions(), m_projectModel);
    QLabel* status = m_toolBars->statusLabel();

    m_sheets = std::make_unique<SheetController>(this, m_projectModel, panels());
    m_canvas = std::make_unique<CanvasActionController>(this, m_sheets.get(), actions());
    m_overlay = std::make_unique<OverlayModeController>(m_sheets.get(), actions(), m_toolBars->layerCombo(), panels().palette, status);
    m_undo = std::make_unique<ProjectUndoController>(m_projectModel, m_serializer, m_sheets.get(), panels().properties);
    m_menus->followUndoStack(m_undo->undoStack());

    m_compilation = std::make_unique<CompilationController>(m_projectModel, m_sheets.get(), m_docks.get(), status);
    m_hardware = std::make_unique<HardwareController>(this, m_comms.get(), m_projectModel, panels(), m_compilation.get(), m_sheets.get(), m_toolBars.get());
    m_boards = std::make_unique<BoardController>(this, m_projectModel, panels(), m_sheets.get(), m_comms.get(), m_compilation.get(), m_hardware.get());

    m_modules = std::make_unique<ModuleWorkspaceController>(this, m_projectModel, m_serializer, m_sheets.get(), panels(), m_undo.get(), m_compilation.get(), status);
    m_placement = std::make_unique<PlacementController>(this, m_projectModel, m_sheets.get(), panels(), m_undo.get(), m_compilation.get(), m_modules.get());

    m_projects = std::make_unique<ProjectManager>(this, m_projectModel, m_serializer, panels(), m_sheets.get(), m_undo.get(), m_boards.get(),
                                                  m_compilation.get(), m_menus->recentProjectsMenu());
    m_exports = std::make_unique<ExportController>(this, m_projectModel, m_serializer, panels(), m_sheets.get(), m_compilation.get(), m_docks->disasmDock(), status);
    m_compare = std::make_unique<CompareController>(this, m_projectModel, boardPanel(), m_undo.get(), m_modules.get());
    m_help = std::make_unique<HelpController>(this);
}

void LogicElementsIDE::setupCentralWidget()
{
    auto* center = new QWidget(this);
    auto* layout = new QVBoxLayout(center);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_canvas->performanceBanner());
    layout->addWidget(tabWidget(), 1);
    setCentralWidget(center);
}

bool LogicElementsIDE::openLastProject()
{
    if (!s_autoLoadLastProject || isTestRun()) return false;
    const QString last = QSettings("LogicElements", "LogicElementsIDE").value("lastProject").toString();
    return !last.isEmpty() && QFile::exists(last) && openProjectFile(last);
}

LogicElementsIDE::~LogicElementsIDE()
{
    // The variables of the project go one by one, and each would build the inspector of the selected element again
    VariableManager::instance()->disconnect(this);
    m_serViewer.reset();
    m_eventViewer.reset();
    m_hardware->shutDown();
    m_undo->reset();
}

void LogicElementsIDE::closeEvent(QCloseEvent* event)
{
    if (!m_projects->maybeSave()) {
        event->ignore();
        return;
    }
    m_docks->saveWindowStateAndGeometry();
    if (m_serViewer && m_serViewer->isVisible()) m_serViewer->close();
    if (m_eventViewer && m_eventViewer->isVisible()) m_eventViewer->close();
    m_hardware->shutDown();
    IdeWindow::closeEvent(event);
}

void LogicElementsIDE::resizeEvent(QResizeEvent* event)
{
    IdeWindow::resizeEvent(event);
    if (m_docks) m_docks->keepInspectorWidth(); // the constructor resizes before it makes the docks
}

void LogicElementsIDE::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_F1) {
        openDocumentation();
        event->accept();
        return;
    }
    IdeWindow::keyPressEvent(event);
}

bool LogicElementsIDE::openProjectFile(const QString& filePath)
{
    return m_projects->openProjectFile(filePath);
}

void LogicElementsIDE::compileCircuit()
{
    m_compilation->compileCircuit();
}

void LogicElementsIDE::onProjectChanged()
{
    setWindowTitle(QString("LogicElements IDE - %1").arg(m_projectModel->projectName()));
    if (m_serViewer) m_serViewer->setProjectModel(m_projectModel);
    if (m_eventViewer) m_eventViewer->setProjectModel(m_projectModel);
}

void LogicElementsIDE::openApplicationOptions(int initialTab)
{
    ApplicationOptionsDialog dlg(this);
    if (initialTab >= 0 && initialTab < dlg.tabWidget()->count()) dlg.tabWidget()->setCurrentIndex(initialTab);
    connect(&dlg, &ApplicationOptionsDialog::optionsApplied, this, [this] {
        applyOptions();
        consolePanel()->logInfo("Application options updated.");
    });
    if (dlg.exec() == QDialog::Accepted) applyOptions();
}

void LogicElementsIDE::applyOptions()
{
    m_projects->applyAutosaveSettings();
    m_canvas->applyHardwareAcceleration();
    m_canvas->applyGridSettings();
    m_undo->applyUndoLimit();
}

void LogicElementsIDE::openDocumentation()
{
    m_help->openContextualDoc(propertiesPanel()->currentNode(), currentScene() ? currentScene()->selectedItems() : QList<QGraphicsItem*>());
}

static void bringToFront(QWidget* viewer)
{
    viewer->show();
    viewer->raise();
    viewer->activateWindow();
}

void LogicElementsIDE::openSerViewer()
{
    if (m_serViewer) {
        m_serViewer->setBoardComms(m_comms.get()); // brings its status up to date
    } else {
        m_serViewer = std::make_unique<SerViewerDialog>(this, m_comms.get(), m_projectModel);
        m_serViewer->setNameSource([this](bool compile) {
            if (compile) compileCircuit();
            return m_compilation->serPrograms();
        });
    }
    bringToFront(m_serViewer.get());
}

void LogicElementsIDE::openEventViewer()
{
    if (m_eventViewer) {
        m_eventViewer->setBoardComms(m_comms.get()); // brings its status up to date
    } else {
        m_eventViewer = std::make_unique<EventViewerDialog>(this, m_comms.get(), m_projectModel);
        m_eventViewer->setNameSource([this](bool compile) {
            if (compile) compileCircuit();
            return m_compilation->recordedLevels();
        });
    }
    bringToFront(m_eventViewer.get());
}
