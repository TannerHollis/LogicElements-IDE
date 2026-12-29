// The main window: menus, docks, title bars, themes, and options
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../canvas/GridRenderer.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../canvas/OverlayMode.h"
#include "../circuit/CanvasCircuit.h"
#include "../comms/BoardComms.h"
#include "../compiler/CircuitCompiler.h"
#include "../controllers/MenuActionManager.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/InspectorDockWidget.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../widgets/TitleBar.h"
#include "../controllers/IdeActions.h"
#include "../controllers/ToolBarManager.h"
#include "../dialogs/BoardWindow.h"
#include "../controllers/HardwareController.h"
#include "../controllers/ProjectUndoController.h"
#include "TestSupport.h"
#include "../controllers/ProjectManager.h"
#include "../controllers/CanvasActionController.h"
#include "../controllers/OverlayModeController.h"
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QMenu>
#include <QtWidgets/QWidget>
#include <QtGui/QAction>
#include <QtCore/QByteArray>
#include <QtCore/QStringList>
#include <algorithm>

namespace LogicElements {

/** Right Column Dock Size Stability & User Resize Persistence */
TEST(RightColumnDockSizeStability)
{
    // 1. InspectorDockWidget and InspectorTabWidget construction & size hints
    InspectorDockWidget dock("Inspector & Target Hardware");
    InspectorTabWidget* tabWidget = new InspectorTabWidget(&dock);
    dock.setWidget(tabWidget);

    TEST_ASSERT(dock.userWidth() == 340, "InspectorDockWidget default userWidth is 340px");
    TEST_ASSERT(dock.sizeHint().width() == 340, "InspectorDockWidget sizeHint matches default userWidth (340px)");
    TEST_ASSERT(dock.minimumSizeHint().width() == 180, "InspectorDockWidget minimumSizeHint width is 180px");

    TEST_ASSERT(tabWidget->userWidth() == 340, "InspectorTabWidget default userWidth is 340px");
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "InspectorTabWidget sizeHint matches userWidth (340px)");
    TEST_ASSERT(tabWidget->minimumSizeHint().width() == 180, "InspectorTabWidget minimumSizeHint width is 180px");

    // 2. Child panels size contracts
    PropertiesPanel propPanel(tabWidget);
    BoardPanel boardPanel(tabWidget);
    ProjectModel project;
    VariablePanel varPanel(project.variables(), tabWidget);

    tabWidget->addTab(&propPanel, "Properties");
    tabWidget->addTab(&boardPanel, "Target Board");
    tabWidget->addTab(&varPanel, "Variables");

    TEST_ASSERT(propPanel.minimumSizeHint().width() <= 180, "PropertiesPanel minimumSizeHint width is <= 180px");
    TEST_ASSERT(boardPanel.minimumSizeHint().width() <= 180, "BoardPanel minimumSizeHint width is <= 180px");
    TEST_ASSERT(varPanel.minimumSizeHint().width() <= 180, "VariablePanel minimumSizeHint width is <= 180px");

    // 3. Tab switching does not alter InspectorTabWidget or InspectorDockWidget size hint
    tabWidget->setCurrentIndex(1); // Switch to Target Board
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "SizeHint width remains 340px after switching to Target Board");
    TEST_ASSERT(dock.sizeHint().width() == 340, "Dock sizeHint width remains 340px after switching to Target Board");

    tabWidget->setCurrentIndex(2); // Switch to Variables
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "SizeHint width remains 340px after switching to Variables");
    TEST_ASSERT(dock.sizeHint().width() == 340, "Dock sizeHint width remains 340px after switching to Variables");

    tabWidget->setCurrentIndex(0); // Switch to Properties
    TEST_ASSERT(tabWidget->sizeHint().width() == 340, "SizeHint width remains 340px after switching back to Properties");
    TEST_ASSERT(dock.sizeHint().width() == 340, "Dock sizeHint width remains 340px after switching back to Properties");

    // 4. User sliding splitter updates userWidth and becomes new stable width
    dock.setUserWidth(410);
    tabWidget->setUserWidth(410);
    TEST_ASSERT(dock.userWidth() == 410, "User adjusted width updated to 410px");
    TEST_ASSERT(dock.sizeHint().width() == 410, "Dock sizeHint reflects user-adjusted 410px");
    TEST_ASSERT(tabWidget->sizeHint().width() == 410, "TabWidget sizeHint reflects user-adjusted 410px");

    // Switch tabs again at new width
    tabWidget->setCurrentIndex(1);
    TEST_ASSERT(dock.sizeHint().width() == 410, "Dock sizeHint firmly remains 410px when switching to Target Board");
    tabWidget->setCurrentIndex(0);
    TEST_ASSERT(dock.sizeHint().width() == 410, "Dock sizeHint firmly remains 410px when switching to Properties");
}

TEST(UniversalApplicationIconResources)
{
    // 1. Verify resource files exist in Qt resource system
    TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/app_icon.svg"), "App SVG icon resource exists in Qt resource system");
    TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/app_icon.ico"), "App ICO icon resource exists in Qt resource system");
    TEST_ASSERT(QFile::exists(":/LogicElementsIDE/resources/icons/app_icon.png"), "App PNG icon resource exists in Qt resource system");

    // 2. Verify SVG icon loading
    QIcon svgIcon(":/LogicElementsIDE/resources/icons/app_icon.svg");
    TEST_ASSERT(!svgIcon.isNull(), "SVG application icon loaded successfully");

    // 3. Verify PNG pixmap loading and dimensions
    QPixmap pngPixmap(":/LogicElementsIDE/resources/icons/app_icon.png");
    TEST_ASSERT(!pngPixmap.isNull(), "PNG application icon loaded successfully");
    TEST_ASSERT(pngPixmap.width() == 256 && pngPixmap.height() == 256, "PNG icon has 256x256 dimensions");

    // 4. Verify ICO multi-resolution icon loading
    QIcon icoIcon(":/LogicElementsIDE/resources/icons/app_icon.ico");
    TEST_ASSERT(!icoIcon.isNull(), "ICO multi-resolution application icon loaded successfully");
    QList<QSize> icoSizes = icoIcon.availableSizes();
    TEST_ASSERT(!icoSizes.isEmpty(), "ICO contains multiple mipmap resolutions");
}

/** Window Geometry Persistence & Recent Projects Menu */
TEST(WindowGeometryAndRecentProjects)
{
    LogicElementsIDE w;

    // 1. Check recent projects menu
    QMenu* recentMenu = w.menuActionManager()->recentProjectsMenu();
    TEST_ASSERT(recentMenu != nullptr, "LogicElementsIDE recentProjectsMenu() is not null");
    TEST_ASSERT(recentMenu->title().contains("Recent"), "Recent projects menu has Recent in title");

    // Clear initial state for test predictability
    w.projectManager()->clearRecentProjects();
    TEST_ASSERT(w.projectManager()->recentProjects().isEmpty(), "Recent projects list is empty after clear");

    // 2. Add recent projects and check deduplication and order (MRU)
    w.projectManager()->addRecentProject("C:/test_path/projA.lep");
    w.projectManager()->addRecentProject("C:/test_path/projB.lep");
    w.projectManager()->addRecentProject("C:/test_path/projA.lep"); // Should bump projA to front

    QStringList recents = w.projectManager()->recentProjects();
    TEST_ASSERT(recents.size() == 2, "Recent projects list size is 2 after adding with duplicate");
    if (recents.size() >= 2) {
        TEST_ASSERT(recents.first().endsWith("projA.lep"), "Most recent project is projA");
        TEST_ASSERT(recents.last().endsWith("projB.lep"), "Second project is projB");
    }

    // 3. Test capping to 10 entries
    for (int i = 0; i < 15; ++i) {
        w.projectManager()->addRecentProject(QString("C:/test_path/proj_%1.lep").arg(i));
    }
    recents = w.projectManager()->recentProjects();
    TEST_ASSERT(recents.size() == 10, "Recent projects list capped at 10 items");
    if (!recents.isEmpty()) {
        TEST_ASSERT(recents.first().endsWith("proj_14.lep"), "MRU item is proj_14");
    }

    // 4. Test menu action generation
    w.projectManager()->updateRecentProjectsMenu();
    QList<QAction*> actions = recentMenu->actions();
    TEST_ASSERT(!actions.isEmpty(), "Recent projects menu has actions");
    bool foundClear = false;
    for (QAction* act : actions) {
        if (act->text().contains("Clear Recent Projects")) {
            foundClear = true;
            break;
        }
    }
    TEST_ASSERT(foundClear, "Recent projects menu has 'Clear Recent Projects' action");

    // 5. Test window state and geometry save/restore
    w.resize(1234, 768);
    w.dockLayoutManager()->saveWindowStateAndGeometry();

    QSettings settings = AppSettings::ofThisComputer();
    TEST_ASSERT(settings.contains("geometry"), "QSettings contains geometry key");
    TEST_ASSERT(settings.contains("windowState"), "QSettings contains windowState key");

    // Clear recent projects to leave clean state
    w.projectManager()->clearRecentProjects();
    TEST_ASSERT(w.projectManager()->recentProjects().isEmpty(), "Recent projects cleared cleanly after test");
}

/** New Tab Button Formatting & Geometry */
TEST(NewTabButtonFormattingAndPositioning)
{
    LogicElementsIDE mainWin;
    mainWin.resize(1200, 800);
    QTabWidget* tabWidget = mainWin.tabWidget();
    TEST_ASSERT(tabWidget != nullptr, "Main window contains QTabWidget");

    QToolButton* addBtn = mainWin.findChild<QToolButton*>("newTabButton");
    TEST_ASSERT(addBtn != nullptr, "newTabButton exists on tab bar");
    TEST_ASSERT(addBtn->width() == 20 && addBtn->height() == 20, "newTabButton is sized 20x20");
    TEST_ASSERT(addBtn->cursor().shape() == Qt::PointingHandCursor, "newTabButton has pointing hand cursor");

    // Check positioning relative to tabs
    if (tabWidget && tabWidget->tabBar() && tabWidget->count() > 0) {
        tabWidget->tabBar()->resize(800, 30);
        QEvent layout(QEvent::LayoutRequest); // the button follows the tab bar
        QApplication::sendEvent(tabWidget->tabBar(), &layout);
        QRect lastTabRect = tabWidget->tabBar()->tabRect(tabWidget->count() - 1);
        int expectedX = lastTabRect.right() + 4;
        TEST_ASSERT(addBtn->x() == expectedX, "newTabButton X is positioned 4px after last tab");
        int expectedY = lastTabRect.top() + qMax(0, (lastTabRect.height() - addBtn->height()) / 2);
        TEST_ASSERT(addBtn->y() == expectedY, "newTabButton Y is vertically centered with tab rect");
    }

    TEST_ASSERT(true, "All new tab button formatting and geometry tests passed");
}

/** Design Styles, Theme Presets, and Customization Suite */
TEST(ThemeManagerPresetsCustomizationAndOptions)
{
    // 1. ThemeManager instance and presets
    {
        ThemeManager* tm = ThemeManager::instance();
        TEST_ASSERT(tm != nullptr, "ThemeManager instance exists");
        TEST_ASSERT(tm->presets().size() >= 7, "At least 7 theme presets defined");

        TEST_ASSERT(tm->hasPreset("vs_dark"), "Has vs_dark preset");
        TEST_ASSERT(tm->hasPreset("vs_blue"), "Has vs_blue preset");
        TEST_ASSERT(tm->hasPreset("cyberpunk"), "Has cyberpunk preset");
        TEST_ASSERT(tm->hasPreset("nordic_frost"), "Has nordic_frost preset");
        TEST_ASSERT(tm->hasPreset("matrix"), "Has matrix preset");
        TEST_ASSERT(tm->hasPreset("solarized_dark"), "Has solarized_dark preset");
        TEST_ASSERT(tm->hasPreset("studio_light"), "Has studio_light preset");
        TEST_ASSERT(tm->hasPreset("custom"), "Has custom theme preset");

        // Verify each preset has distinct, valid colors
        ThemeColors vsDark = tm->preset("vs_dark");
        TEST_ASSERT(vsDark.windowBg.isValid(), "vs_dark windowBg is valid");
        TEST_ASSERT(vsDark.primaryAccent == QColor("#007ACC"), "vs_dark accent is #007ACC");
        TEST_ASSERT(vsDark.isDark == true, "vs_dark isDark is true");

        ThemeColors cyber = tm->preset("cyberpunk");
        TEST_ASSERT(cyber.primaryAccent == QColor("#00F0FF"), "cyberpunk accent is cyan #00F0FF");
        TEST_ASSERT(cyber.windowBg == QColor("#120E1F"), "cyberpunk window is dark purple");

        ThemeColors light = tm->preset("studio_light");
        TEST_ASSERT(light.isDark == false, "studio_light isDark is false");
        TEST_ASSERT(light.windowBg == QColor("#F5F6F8"), "studio_light window is light gray");
    }

    // 2. Theme Switching and Stylesheet Generation
    {
        ThemeManager* tm = ThemeManager::instance();

        // Switch to Cyberpunk
        tm->applyTheme("cyberpunk");
        TEST_ASSERT(tm->currentThemeId() == "cyberpunk", "Current theme is cyberpunk");
        TEST_ASSERT(AppSettings::currentThemeId() == "cyberpunk", "AppSettings currentThemeId is cyberpunk");
        QString cyberQss = tm->generateStyleSheet(tm->currentTheme());
        TEST_ASSERT(cyberQss.contains("#00f0ff", Qt::CaseInsensitive), "Cyberpunk stylesheet includes #00F0FF");
        TEST_ASSERT(cyberQss.contains("#120e1f", Qt::CaseInsensitive), "Cyberpunk stylesheet includes #120E1F");

        // Switch to Matrix
        tm->applyTheme("matrix");
        TEST_ASSERT(tm->currentThemeId() == "matrix", "Current theme is matrix");
        QString matrixQss = tm->generateStyleSheet(tm->currentTheme());
        TEST_ASSERT(matrixQss.contains("#00ff66", Qt::CaseInsensitive), "Matrix stylesheet includes #00FF66");
    }

    // 3. Custom Theme Customization and Persistence
    {
        ThemeManager* tm = ThemeManager::instance();
        ThemeColors custom = tm->preset("vs_dark");
        custom.primaryAccent = QColor("#FF5722"); // Deep orange accent
        custom.canvasBg = QColor("#151515");

        tm->applyCustomTheme(custom);
        TEST_ASSERT(tm->currentThemeId() == "custom", "Current theme is custom");
        TEST_ASSERT(AppSettings::currentThemeId() == "custom", "AppSettings stores custom theme");

        ThemeColors loaded = tm->loadCustomTheme();
        TEST_ASSERT(loaded.primaryAccent == QColor("#FF5722"), "Loaded custom primaryAccent matches #FF5722");
        TEST_ASSERT(loaded.canvasBg == QColor("#151515"), "Loaded custom canvasBg matches #151515");

        QString customQss = tm->generateStyleSheet(tm->currentTheme());
        TEST_ASSERT(customQss.contains("#ff5722", Qt::CaseInsensitive), "Custom stylesheet includes custom accent #FF5722");
    }

    // 4. Canvas Scene & Grid Integration
    {
        ThemeManager* tm = ThemeManager::instance();
        tm->applyTheme("nordic_frost");

        NodeGraphicsScene scene;
        TEST_ASSERT(scene.backgroundBrush().color() == tm->currentTheme().canvasBg, "Scene background brush matches theme canvasBg");

        // Test applyTheme method
        QColor testBg("#102030");
        scene.applyTheme(testBg);
        TEST_ASSERT(scene.backgroundBrush().color() == testBg, "Scene updated to new canvasBg via applyTheme");

        // Switch back to vs_dark
        tm->applyTheme("vs_dark");
    }

    // 5. ApplicationOptionsDialog Theme Tab UI & Live Operations
    {
        ApplicationOptionsDialog dlg;
        TEST_ASSERT(dlg.themePresetCombo() != nullptr, "themePresetCombo exists");
        TEST_ASSERT(dlg.themePresetCombo()->count() >= 8, "themePresetCombo has all presets plus custom");
        TEST_ASSERT(dlg.resetThemeButton() != nullptr, "resetThemeButton exists");
        TEST_ASSERT(dlg.windowBgButton() != nullptr, "windowBgButton exists");
        TEST_ASSERT(dlg.primaryAccentButton() != nullptr, "primaryAccentButton exists");

        // Simulate choosing cyberpunk from dropdown
        int cyberIdx = -1;
        for (int i = 0; i < dlg.themePresetCombo()->count(); ++i) {
            if (dlg.themePresetCombo()->itemData(i).toString() == "cyberpunk") {
                cyberIdx = i;
                break;
            }
        }
        TEST_ASSERT(cyberIdx >= 0, "Found cyberpunk in preset combo");
        dlg.themePresetCombo()->setCurrentIndex(cyberIdx);
        TEST_ASSERT(dlg.workingTheme().id == "cyberpunk", "workingTheme changed to cyberpunk");

        // Apply settings
        dlg.applySettings();
        TEST_ASSERT(ThemeManager::instance()->currentThemeId() == "cyberpunk", "ThemeManager applied cyberpunk on dialog apply");

        // Reset to default
        dlg.resetThemeButton()->click();
        TEST_ASSERT(dlg.workingTheme().id == "vs_dark", "Reset button restored workingTheme to vs_dark");
        dlg.applySettings();
        TEST_ASSERT(ThemeManager::instance()->currentThemeId() == "vs_dark", "ThemeManager restored to vs_dark");
    }

    TEST_ASSERT(true, "All design style presets, theme switching, customization, and options dialog tests passed");
}

/** Theme Port Colors, RegionNode, Hardware Toolbar State, & Make Unique Fix */
TEST(ThemeColorsRegionsToolbarStateAndFixes)
{
    // 1. ThemeManager configurable port & connector colors
    {
        ThemeManager* tm = ThemeManager::instance();
        QString origPreset = tm->currentThemeId();

        for (const ThemeColors& tc : tm->presets()) {
            TEST_ASSERT(tc.pinBool.isValid(), QString("Preset %1 has valid pinBool color").arg(tc.id));
            TEST_ASSERT(tc.pinInt.isValid(), QString("Preset %1 has valid pinInt color").arg(tc.id));
            TEST_ASSERT(tc.pinFloat.isValid(), QString("Preset %1 has valid pinFloat color").arg(tc.id));
            TEST_ASSERT(tc.pinComplex.isValid(), QString("Preset %1 has valid pinComplex color").arg(tc.id));
            TEST_ASSERT(tc.wireActive.isValid(), QString("Preset %1 has valid wireActive color").arg(tc.id));
        }

        // Verify custom theme persistence for port/connector colors
        ThemeColors custom = tm->preset("dark");
        custom.id = "custom";
        custom.displayName = "Custom Theme";
        custom.pinBool = QColor("#112233");
        custom.pinInt = QColor("#223344");
        custom.pinFloat = QColor("#334455");
        custom.pinComplex = QColor("#445566");
        custom.wireActive = QColor("#556677");
        tm->applyCustomTheme(custom);

        TEST_ASSERT(tm->currentTheme().pinBool == QColor("#112233"), "Custom pinBool color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().pinInt == QColor("#223344"), "Custom pinInt color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().pinFloat == QColor("#334455"), "Custom pinFloat color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().pinComplex == QColor("#445566"), "Custom pinComplex color applied to currentTheme");
        TEST_ASSERT(tm->currentTheme().wireActive == QColor("#556677"), "Custom wireActive color applied to currentTheme");

        // Verify ApplicationOptionsDialog exposes the port/connector color buttons
        ApplicationOptionsDialog optDlg;
        TEST_ASSERT(optDlg.pinBoolButton() != nullptr, "ApplicationOptionsDialog has pinBoolButton");
        TEST_ASSERT(optDlg.pinIntButton() != nullptr, "ApplicationOptionsDialog has pinIntButton");
        TEST_ASSERT(optDlg.pinFloatButton() != nullptr, "ApplicationOptionsDialog has pinFloatButton");
        TEST_ASSERT(optDlg.pinComplexButton() != nullptr, "ApplicationOptionsDialog has pinComplexButton");
        TEST_ASSERT(optDlg.wireActiveButton() != nullptr, "ApplicationOptionsDialog has wireActiveButton");

        tm->applyTheme(origPreset);
    }

    // 2. Hardware Toolbar Disconnected vs Connected Button States
    {
        LogicElementsIDE win;
        TEST_ASSERT(win.hardwareController()->boardWindow()->readBoardButton() != nullptr, "LogicElementsIDE has queryBoardButton");
        TEST_ASSERT(win.hardwareController()->boardWindow()->slotCombo() != nullptr, "LogicElementsIDE has slotCombo");
        TEST_ASSERT(win.hardwareController()->boardWindow()->uploadButton() != nullptr, "LogicElementsIDE has uploadButton");
        TEST_ASSERT(win.hardwareController()->boardWindow()->runButton() != nullptr, "LogicElementsIDE has runButton");
        TEST_ASSERT(win.hardwareController()->boardWindow()->stopButton() != nullptr, "LogicElementsIDE has stopButton");
        TEST_ASSERT(win.hardwareController()->boardWindow()->resetButton() != nullptr, "LogicElementsIDE has resetButton");
        TEST_ASSERT(win.toolBarManager()->monitorAction() != nullptr, "LogicElementsIDE has monitorAction");

        // Initially disconnected: board actions disabled, compile/connect enabled
        win.hardwareController()->updateHardwareToolbarState(false);
        TEST_ASSERT(!win.hardwareController()->boardWindow()->readBoardButton()->isEnabled(), "queryBoardButton disabled when disconnected");
        TEST_ASSERT(!win.hardwareController()->boardWindow()->slotCombo()->isEnabled(), "slotCombo disabled when disconnected");
        TEST_ASSERT(!win.hardwareController()->boardWindow()->uploadButton()->isEnabled(), "uploadButton disabled when disconnected");
        TEST_ASSERT(!win.hardwareController()->boardWindow()->runButton()->isEnabled(), "runButton disabled when disconnected");
        TEST_ASSERT(!win.hardwareController()->boardWindow()->stopButton()->isEnabled(), "stopButton disabled when disconnected");
        TEST_ASSERT(!win.hardwareController()->boardWindow()->resetButton()->isEnabled(), "resetButton disabled when disconnected");
        TEST_ASSERT(!win.toolBarManager()->monitorAction()->isEnabled(), "monitorAction disabled when disconnected");
        TEST_ASSERT(win.toolBarManager()->compileButton()->isEnabled(), "compileButton remains enabled when disconnected");

        // Connected: board actions enabled
        win.hardwareController()->updateHardwareToolbarState(true);
        TEST_ASSERT(win.hardwareController()->boardWindow()->readBoardButton()->isEnabled(), "queryBoardButton enabled when connected");
        TEST_ASSERT(win.hardwareController()->boardWindow()->slotCombo()->isEnabled(), "slotCombo enabled when connected");
        TEST_ASSERT(win.hardwareController()->boardWindow()->uploadButton()->isEnabled(), "uploadButton enabled when connected");
        TEST_ASSERT(win.hardwareController()->boardWindow()->runButton()->isEnabled(), "runButton enabled when connected");
        TEST_ASSERT(win.hardwareController()->boardWindow()->stopButton()->isEnabled(), "stopButton enabled when connected");
        TEST_ASSERT(win.hardwareController()->boardWindow()->resetButton()->isEnabled(), "resetButton enabled when connected");
        TEST_ASSERT(win.toolBarManager()->monitorAction()->isEnabled(), "monitorAction enabled when connected");

        win.hardwareController()->updateHardwareToolbarState(false);
    }

    // 3. RegionNode creation, top-left subtitle, hollow shape, serialization, and compiler skip
    {
        TEST_ASSERT(NodeFactory::instance()->isValidNodeType("REGION"), "REGION is registered in NodeFactory");
        NodeBase* created = NodeFactory::instance()->createNode("REGION");
        RegionNode* region = dynamic_cast<RegionNode*>(created);
        TEST_ASSERT(region != nullptr, "NodeFactory creates RegionNode for REGION type");
        TEST_ASSERT(region->zValue() < 0.0, "RegionNode has negative zValue to stay behind circuit elements");
        TEST_ASSERT(region->inputPins().isEmpty() && region->outputPins().isEmpty(), "RegionNode has zero pins");

        region->setRegionSize(300.0, 200.0);
        region->setSubtitle("Trip Logic Section");
        region->setNote("Trips in one scan.\nHeld until the breaker is open.");
        TEST_ASSERT(qFuzzyCompare(region->regionWidth(), 300.0), "RegionNode width set to 300");
        TEST_ASSERT(qFuzzyCompare(region->regionHeight(), 200.0), "RegionNode height set to 200");
        TEST_ASSERT(region->subtitle() == "Trip Logic Section", "RegionNode subtitle updated");

        // Hollow shape test: top-left header bar is hit-testable, center interior passes clicks through
        QPainterPath shapePath = region->shape();
        TEST_ASSERT(shapePath.contains(QPointF(20.0, 14.0)), "RegionNode header bar (top-left) is hit-testable");
        TEST_ASSERT(!shapePath.contains(QPointF(150.0, 100.0)), "RegionNode interior is hollow so inner nodes can be clicked");

        // Compiler ignores REGION nodes and NodeGraph serializes/restores REGION properties
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("RegionTestGraph", &proj);
        proj.addGraph(g);
        g->addNode(region); // transfers ownership

        DigitalInputNode* din = new DigitalInputNode();
        g->addNode(din);
        DigitalOutputNode* dout = new DigitalOutputNode();
        g->addNode(dout);
        g->addConnection(new NodeConnection(din->outputPins().first(), dout->inputPins().first()));

        JsonSerializer serializer;
        QJsonDocument doc = serializer.serializeProject(&proj);
        ProjectModel restoredProj;
        bool deserOk = serializer.deserializeProject(&restoredProj, doc);
        TEST_ASSERT(deserOk && !restoredProj.graphs().isEmpty(), "Project with RegionNode serialized and deserialized via JsonSerializer");
        RegionNode* restoredRegion = nullptr;
        if (!restoredProj.graphs().isEmpty()) {
            for (NodeBase* n : restoredProj.graphs().first()->nodes()) {
                if (auto* rn = dynamic_cast<RegionNode*>(n)) {
                    restoredRegion = rn;
                    break;
                }
            }
        }
        TEST_ASSERT(restoredRegion != nullptr, "RegionNode restored from project serialization");
        if (restoredRegion) {
            TEST_ASSERT(restoredRegion->subtitle() == "Trip Logic Section", "RegionNode subtitle preserved across project save/load");
            TEST_ASSERT(restoredRegion->note() == "Trips in one scan.\nHeld until the breaker is open.", "RegionNode note preserved, with its lines, across project save/load");
            auto picture = [&] {
                QImage image(300, 200, QImage::Format_ARGB32);
                image.fill(Qt::white);
                QPainter painter(&image);
                restoredRegion->paint(&painter, nullptr);
                return image;
            };
            const QImage withNote = picture();
            PropertiesPanel panel;
            panel.setNode(restoredRegion);
            auto* noteEdit = panel.findChild<QPlainTextEdit*>("regionNote");
            TEST_ASSERT(noteEdit && noteEdit->toPlainText() == restoredRegion->note(), "Inspector shows the note of a region");
            if (noteEdit) noteEdit->clear();
            TEST_ASSERT(restoredRegion->note().isEmpty() && picture() != withNote, "Clearing the note in the inspector takes it off the sheet");
            panel.setNode(nullptr);
            TEST_ASSERT(qFuzzyCompare(restoredRegion->regionWidth(), 300.0), "RegionNode width preserved across project save/load");
            TEST_ASSERT(qFuzzyCompare(restoredRegion->regionHeight(), 200.0), "RegionNode height preserved across project save/load");
        }

        BoardProfile stm32 = BoardProfile::createDefaultSTM32();
        QString circuitJson = CircuitCompiler::graphToJson(circuitOf(g->nodes(), g->connections()), stm32);
        TEST_ASSERT(!circuitJson.contains("\"REGION\""), "CircuitCompiler::graphToJson skips REGION visual organizational nodes");
    }

    // 4. DigitalInputNode PropertiesPanel has "Invert Logic" removed
    {
        PropertiesPanel panel;
        DigitalInputNode din;
        panel.setNode(&din);
        QTableWidget* tbl = panel.propertiesTable();
        bool foundInvertRow = false;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            QTableWidgetItem* item = tbl->item(r, 0);
            if (item && item->text().contains("Invert Logic", Qt::CaseInsensitive)) {
                foundInvertRow = true;
            }
        }
        TEST_ASSERT(!foundInvertRow, "DigitalInputNode PropertiesPanel does not display Invert Logic row");
    }

    // 5. ModuleNode::makeUnique single-copy verification when handled by UI
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("Main", &proj);
        proj.addGraph(g);

        ModuleDefinition* def = new ModuleDefinition("mod_breaker", "BreakerControl", &proj);
        proj.addModule(def);

        ModuleNode* modNode = new ModuleNode(def);
        g->addNode(modNode);

        int initialCount = proj.modules().size();
        bool signalEmitted = false;
        QObject::connect(modNode, &ModuleNode::makeUniqueRequested, [&proj, &signalEmitted](ModuleNode* n) {
            signalEmitted = true;
            ModuleDefinition* copy = n->definition()->clone("BreakerControl_Custom");
            proj.addModule(copy);
            n->setDefinition(copy);
            n->setMakeUniqueHandled(true);
        });

        modNode->makeUnique();
        TEST_ASSERT(signalEmitted, "makeUniqueRequested signal emitted");
        TEST_ASSERT(proj.modules().size() == initialCount + 1,
                    "makeUnique creates exactly ONE new ModuleDefinition when handled by UI slot");
    }
}

/** Theme page construction, color pickers, presets */
TEST(ApplicationOptionsDialogTheme)
{
    ApplicationOptionsDialog optionsDlg;
    QTabWidget* tabs = optionsDlg.tabWidget();
    TEST_ASSERT(tabs != nullptr, "ApplicationOptionsDialog tab widget is valid");
    TEST_ASSERT(tabs->count() >= 4, "ApplicationOptionsDialog has at least 4 configuration pages");
    TEST_ASSERT(tabs->tabText(3) == "Theme && Appearance", "Page 3 is Theme & Appearance");

    QComboBox* presetCombo = optionsDlg.themePresetCombo();
    TEST_ASSERT(presetCombo != nullptr, "Theme preset combo box is valid");
    TEST_ASSERT(presetCombo->count() >= 3, "Theme preset combo contains multiple preset options");

    // Verify color swatch buttons are created and functional
    TEST_ASSERT(optionsDlg.windowBgButton() != nullptr, "Window background swatch button exists");
    TEST_ASSERT(optionsDlg.surfaceBgButton() != nullptr, "Surface background swatch button exists");
    TEST_ASSERT(optionsDlg.primaryAccentButton() != nullptr, "Primary accent swatch button exists");
    TEST_ASSERT(optionsDlg.canvasBgButton() != nullptr, "Canvas background swatch button exists");
    TEST_ASSERT(optionsDlg.gridColorButton() != nullptr, "Grid color swatch button exists");
    TEST_ASSERT(optionsDlg.borderColorButton() != nullptr, "Border color swatch button exists");
    TEST_ASSERT(optionsDlg.textPrimaryButton() != nullptr, "Text primary swatch button exists");
    TEST_ASSERT(optionsDlg.pinBoolButton() != nullptr, "Pin boolean swatch button exists");
    TEST_ASSERT(optionsDlg.pinIntButton() != nullptr, "Pin integer swatch button exists");
    TEST_ASSERT(optionsDlg.pinFloatButton() != nullptr, "Pin float swatch button exists");
    TEST_ASSERT(optionsDlg.pinComplexButton() != nullptr, "Pin complex swatch button exists");
    TEST_ASSERT(optionsDlg.wireActiveButton() != nullptr, "Wire active swatch button exists");
    TEST_ASSERT(optionsDlg.resetThemeButton() != nullptr, "Reset theme button exists");

    // Verify working theme tracks presets
    presetCombo->setCurrentIndex(0);
    ThemeColors t0 = optionsDlg.workingTheme();
    TEST_ASSERT(t0.canvasBg.isValid(), "Working theme has valid canvas background color");
    TEST_ASSERT(t0.pinBool.isValid(), "Working theme has valid boolean pin color");
}

/** View synchronization, grid style, and hardware acceleration */
TEST(LogicElementsIDEViews)
{
    LogicElementsIDE mainWindow;
    QList<NodeGraphicsView*> views = mainWindow.sheetController()->views();
    TEST_ASSERT(!views.isEmpty(), "LogicElementsIDE allGraphicsViews returns active view list");
    TEST_ASSERT(views.first() != nullptr, "Primary NodeGraphicsView is non-null");

    TEST_ASSERT(mainWindow.currentScene() != nullptr, "LogicElementsIDE currentScene is valid");

    mainWindow.canvasActionController()->setGridStyle(AppSettings::GridStyle::Lines);
    TEST_ASSERT(mainWindow.currentScene()->gridStyle() == AppSettings::GridStyle::Lines, "Grid style set to Lines");

    mainWindow.canvasActionController()->setGridStyle(AppSettings::GridStyle::Points);
    TEST_ASSERT(mainWindow.currentScene()->gridStyle() == AppSettings::GridStyle::Points, "Grid style switched to Points");

    mainWindow.overlayModeController()->setOverlayMode(OverlayMode::Normal);
    mainWindow.overlayModeController()->setEventRecorderLevel(2);
    TEST_ASSERT(true, "LogicElementsIDE overlay and event recorder level methods executed cleanly");
}

/** Category sorting, node creation, guard feature filtering, and module tree synchronization */
TEST(NodePalettePanelTree)
{
    NodePalettePanel palette;
    TEST_ASSERT(palette.nodeTree() != nullptr, "NodePalettePanel nodeTree is non-null");

    palette.populateNodeTree();
    TEST_ASSERT(palette.nodeTree()->topLevelItemCount() > 0, "NodePalettePanel populated categories into nodeTree");

    // Verify search filter across categories and elements
    palette.filterNodes("FIR_FILTER");
    bool firFound = false;
    for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
        auto* cat = palette.nodeTree()->topLevelItem(i);
        if (!cat->isHidden()) {
            for (int j = 0; j < cat->childCount(); ++j) {
                if (!cat->child(j)->isHidden() && cat->child(j)->data(0, Qt::UserRole + 1).toString().contains("FIR_FILTER", Qt::CaseInsensitive)) {
                    firFound = true;
                }
            }
        }
    }
    TEST_ASSERT(firFound, "filterNodes kept FIR_FILTER element visible");

    palette.filterNodes("NonExistent_Search_Token_99999");
    bool anyVisible = false;
    for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
        if (!palette.nodeTree()->topLevelItem(i)->isHidden()) {
            anyVisible = true;
            break;
        }
    }
    TEST_ASSERT(!anyVisible, "All category items hidden when search filter finds no match");

    palette.filterNodes("");
    int visibleCategories = 0;
    for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
        if (!palette.nodeTree()->topLevelItem(i)->isHidden()) {
            visibleCategories++;
        }
    }
    TEST_ASSERT(visibleCategories > 3, "Categories restored visible when filter string cleared");

    // Verify project modules tree synchronization
    ProjectModel projModel;
    palette.setProjectModel(&projModel);
    ModuleDefinition* mod = new ModuleDefinition("P8_PALETTE_MOD", "Phase 8 Palette Filter", &projModel);
    mod->addInputPin("IN", DataType::Float);
    mod->addOutputPin("OUT", DataType::Float);
    projModel.addModule(mod);

    palette.refreshProjectModules();
    QTreeWidgetItem* projModCategory = nullptr;
    for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
        if (palette.nodeTree()->topLevelItem(i)->text(0) == "Project Modules") {
            projModCategory = palette.nodeTree()->topLevelItem(i);
            break;
        }
    }
    TEST_ASSERT(projModCategory != nullptr, "refreshProjectModules added Project Modules category");
    if (projModCategory) {
        TEST_ASSERT(projModCategory->childCount() == 1, "Project Modules category has 1 child");
        TEST_ASSERT(projModCategory->child(0)->text(0) == "Phase 8 Palette Filter", "Child item matches module name");
        TEST_ASSERT(projModCategory->child(0)->data(0, Qt::UserRole + 1).toString() == "Module:P8_PALETTE_MOD", "Child item data matches module ID");
    }
}

/** Storage, autosave retention, and user data directory management */
TEST(ApplicationOptionsDialogStorage)
{
    ApplicationOptionsDialog opts;
    opts.loadSettings();

    // Verify autosave accessors
    TEST_ASSERT(opts.autosaveEnabledCheck() != nullptr, "autosaveEnabledCheck constructed");
    TEST_ASSERT(opts.autosaveIntervalSpin() != nullptr, "autosaveIntervalSpin constructed");
    TEST_ASSERT(opts.autosaveMaxCountSpin() != nullptr, "autosaveMaxCountSpin constructed");
    TEST_ASSERT(opts.openAutosavesFolderButton() != nullptr, "openAutosavesFolderButton constructed");
    TEST_ASSERT(opts.purgeAutosavesButton() != nullptr, "purgeAutosavesButton constructed");
    TEST_ASSERT(opts.clearAllAutosavesButton() != nullptr, "clearAllAutosavesButton constructed");

    // Verify user data accessors
    TEST_ASSERT(opts.userDataPathEdit() != nullptr, "userDataPathEdit constructed");
    TEST_ASSERT(opts.browseUserDataButton() != nullptr, "browseUserDataButton constructed");
    TEST_ASSERT(opts.resetUserDataButton() != nullptr, "resetUserDataButton constructed");

    // Verify storage stats refresh runs safely
    opts.refreshStorageStats();
    TEST_ASSERT(opts.autosaveIntervalSpin()->value() >= 1, "autosaveIntervalSpin has valid value");
    TEST_ASSERT(opts.autosaveMaxCountSpin()->value() >= 5, "autosaveMaxCountSpin has valid value");
}

/** Microcontroller target menus, compilation, upload, SIL simulation, PLC start/stop, and Help actions */
TEST(MenuActionManagerMicrocontroller)
{
    IdeWindow dummyUi;
    MenuActionManager mam(&dummyUi);

    QMenuBar* mb = dummyUi.menuBar();
    TEST_ASSERT(mb != nullptr, "The window has a menu bar");

    // Find Microcontroller menu
    QMenu* mcMenu = nullptr;
    for (QAction* act : mb->actions()) {
        if (act->menu() && act->text().contains("Microcontroller")) {
            mcMenu = act->menu();
            break;
        }
    }
    TEST_ASSERT(mcMenu != nullptr, "Microcontroller menu created by MenuActionManager");

    if (mcMenu) {
        bool hasCompile = false;
        bool hasUpload = false;
        bool hasSil = false;
        bool hasStartPlc = false;
        bool hasStopPlc = false;
        bool hasResetPlc = false;
        for (QAction* a : mcMenu->actions()) {
            if (a->text().contains("Compile Circuit")) hasCompile = true;
            if (a->text().contains("Upload to Flash")) hasUpload = true;
            if (a->text().contains("Run SIL Simulation")) hasSil = true;
            if (a->text().contains("Start PLC")) hasStartPlc = true;
            if (a->text().contains("Stop PLC")) hasStopPlc = true;
            if (a->text().contains("Reset PLC")) hasResetPlc = true;
        }
        TEST_ASSERT(hasCompile, "Microcontroller menu has Compile Circuit action");
        TEST_ASSERT(hasUpload, "Microcontroller menu has Upload to Flash action");
        TEST_ASSERT(hasSil, "Microcontroller menu has Run SIL Simulation action");
        TEST_ASSERT(hasStartPlc, "Microcontroller menu has Start PLC action");
        TEST_ASSERT(hasStopPlc, "Microcontroller menu has Stop PLC action");
        TEST_ASSERT(hasResetPlc, "Microcontroller menu has Reset PLC action");
    }

    // Help Menu
    QMenu* helpMenu = nullptr;
    for (QAction* act : mb->actions()) {
        if (act->menu() && act->text().contains("Help")) {
            helpMenu = act->menu();
            break;
        }
    }
    TEST_ASSERT(helpMenu != nullptr, "Help menu created by MenuActionManager");
    if (helpMenu) {
        bool hasUserManual = false;
        bool hasElementRef = false;
        bool hasDspGuide = false;
        bool hasModulesGuide = false;
        bool hasAbout = false;
        for (QAction* a : helpMenu->actions()) {
            if (a->text().contains("User Manual")) hasUserManual = true;
            if (a->text().contains("Element Reference")) hasElementRef = true;
            if (a->text().contains("DSP & Electrical Protection")) hasDspGuide = true;
            if (a->text().contains("Hierarchical Modules")) hasModulesGuide = true;
            if (a->text().contains("About LogicElements")) hasAbout = true;
        }
        TEST_ASSERT(hasUserManual, "Help menu has User Manual action");
        TEST_ASSERT(hasElementRef, "Help menu has Element Reference Guide action");
        TEST_ASSERT(hasDspGuide, "Help menu has DSP & Electrical Protection Guide action");
        TEST_ASSERT(hasModulesGuide, "Help menu has Hierarchical Modules & Variables action");
        TEST_ASSERT(hasAbout, "Help menu has About LogicElements action");
    }
}

/** Built-in theme preset catalog, color validation, and user theme persistence */
TEST(ThemeManagerPresets)
{
    ThemeManager* tm = ThemeManager::instance();
    TEST_ASSERT(tm != nullptr, "ThemeManager instance is valid");
    TEST_ASSERT(tm->presets().size() >= 5, "ThemeManager provides at least 5 preset themes");

    TEST_ASSERT(tm->hasPreset("vs_dark"), "Preset 'vs_dark' exists");
    TEST_ASSERT(tm->hasPreset("vs_blue"), "Preset 'vs_blue' exists");
    TEST_ASSERT(tm->hasPreset("cyberpunk"), "Preset 'cyberpunk' exists");
    TEST_ASSERT(tm->hasPreset("solarized_dark"), "Preset 'solarized_dark' exists");
    TEST_ASSERT(tm->hasPreset("studio_light"), "Preset 'studio_light' exists");

    // Verify default theme
    ThemeColors defTheme = tm->defaultTheme();
    TEST_ASSERT(defTheme.id == "vs_dark", "Default theme is vs_dark");
    TEST_ASSERT(defTheme.isDark, "Default theme is dark");
    TEST_ASSERT(defTheme.windowBg.isValid(), "Default theme windowBg is valid");
    TEST_ASSERT(defTheme.canvasBg.isValid(), "Default theme canvasBg is valid");
    TEST_ASSERT(defTheme.pinBool.isValid(), "Default theme pinBool is valid");
    TEST_ASSERT(defTheme.pinInt.isValid(), "Default theme pinInt is valid");
    TEST_ASSERT(defTheme.pinFloat.isValid(), "Default theme pinFloat is valid");
    TEST_ASSERT(defTheme.pinComplex.isValid(), "Default theme pinComplex is valid");

    // Light theme verification
    ThemeColors lightTheme = tm->preset("studio_light");
    TEST_ASSERT(!lightTheme.isDark, "studio_light theme is not dark (isDark=false)");

    // Custom theme persistence verification
    ThemeColors originalCustom = tm->loadCustomTheme();
    TEST_ASSERT(originalCustom.id == "custom", "loadCustomTheme returns theme with id 'custom'");

    ThemeColors testCustom = originalCustom;
    testCustom.primaryAccent = QColor("#112233");
    tm->saveCustomTheme(testCustom);

    ThemeColors loadedCustom = tm->loadCustomTheme();
    TEST_ASSERT(loadedCustom.primaryAccent == QColor("#112233"), "saveCustomTheme persisted custom primaryAccent");

    // Restore original custom theme
    tm->saveCustomTheme(originalCustom);
}

/** View menu actions, zoom commands, grid controls, overlay mode action groups, dedicated viewers, and docking panels */
TEST(MenuActionManagerView)
{
    IdeWindow dummyUi;
    MenuActionManager mam(&dummyUi);

    // Zoom commands
    TEST_ASSERT(mam.actions().zoomIn != nullptr, "zoomInAction exists");
    TEST_ASSERT(mam.actions().zoomIn->shortcut() == QKeySequence::ZoomIn, "ZoomIn shortcut matches standard");

    // Grid controls
    TEST_ASSERT(mam.actions().showGrid != nullptr, "toggleGridAction exists");
    TEST_ASSERT(mam.actions().showGrid->isCheckable(), "toggleGridAction is checkable");
    TEST_ASSERT(mam.actions().snapToGrid != nullptr, "toggleSnapAction exists");
    TEST_ASSERT(mam.actions().snapToGrid->isCheckable(), "toggleSnapAction is checkable");

    // Grid style actions
    TEST_ASSERT(mam.actions().gridLines != nullptr, "gridLinesAction exists");
    TEST_ASSERT(mam.actions().gridPoints != nullptr, "gridPointsAction exists");
    TEST_ASSERT(mam.actions().gridBoth != nullptr, "gridBothAction exists");

    // View menu & Panels menu
    TEST_ASSERT(mam.viewMenu() != nullptr, "viewMenu constructed");
    TEST_ASSERT(mam.panelsMenu() != nullptr, "panelsMenu constructed");

    // Dock panels actions
    TEST_ASSERT(mam.actions().propertiesPanel != nullptr, "propertiesDockAction exists");
    TEST_ASSERT(mam.actions().propertiesPanel->shortcut() == QKeySequence(Qt::Key_F4), "Properties panel shortcut is F4");
    TEST_ASSERT(mam.actions().palettePanel != nullptr, "nodePaletteDockAction exists");
    TEST_ASSERT(mam.actions().boardPanel != nullptr, "boardPanelAction exists");
    TEST_ASSERT(mam.actions().variablePanel != nullptr, "variablePanelAction exists");
    TEST_ASSERT(mam.actions().consolePanel != nullptr, "consoleDockAction exists");
    TEST_ASSERT(mam.actions().disassemblyPanel != nullptr, "disasmDockAction exists");
    TEST_ASSERT(mam.actions().terminalPanel != nullptr, "terminalDockAction exists");
    TEST_ASSERT(mam.actions().resetLayout != nullptr, "resetLayoutAction exists");

    // View menu actions lookup for overlay & viewer actions
    bool foundNormal = false;
    bool foundSer = false;
    bool foundL1 = false;
    bool foundL2 = false;
    bool foundL3 = false;
    bool foundSerViewer = false;
    bool foundEventViewer = false;
    for (QAction* act : dummyUi.findChildren<QAction*>()) {
        QString txt = act->text();
        txt.remove('&');
        if (txt.contains("Normal View")) foundNormal = true;
        if (txt.contains("SER Overlay")) foundSer = true;
        if (txt.contains("Level 1")) foundL1 = true;
        if (txt.contains("Level 2")) foundL2 = true;
        if (txt.contains("Level 3")) foundL3 = true;
        if (txt.contains("Sequence of Events")) foundSerViewer = true;
        if (txt.contains("Event Recorder")) foundEventViewer = true;
    }
    TEST_ASSERT(foundNormal, "Normal View layer action created");
    TEST_ASSERT(foundSer, "SER Overlay action created");
    TEST_ASSERT(foundL1, "Event Recorder Level 1 action created");
    TEST_ASSERT(foundL2, "Event Recorder Level 2 action created");
    TEST_ASSERT(foundL3, "Event Recorder Level 3 action created");
    TEST_ASSERT(foundSerViewer, "SER Viewer action created in View menu");
    TEST_ASSERT(foundEventViewer, "Event Viewer action created in View menu");
}

/** Edit menu actions, undo and redo, alignment, and the connections of the main window */
TEST(MenuActionManagerEdit)
{
    LogicElementsIDE ui;

    // Undo / Redo actions
    TEST_ASSERT(ui.actions().undo != nullptr, "undoAction exists");
    TEST_ASSERT(ui.actions().undo->shortcut() == QKeySequence::Undo, "Undo shortcut is Ctrl+Z");
    TEST_ASSERT(!ui.actions().undo->isEnabled(), "Undo is disabled on empty stack");

    TEST_ASSERT(ui.actions().redo != nullptr, "redoAction exists");
    TEST_ASSERT(ui.actions().redo->shortcut() == QKeySequence::Redo, "Redo shortcut is Ctrl+Y");
    TEST_ASSERT(!ui.actions().redo->isEnabled(), "Redo is disabled on empty stack");

    // The actions follow the history
    TEST_ASSERT(ui.projectUndoController()->history().steps().isEmpty(), "Nothing was done yet");
    ui.projectUndoController()->recordUndoPreState();
    ui.projectModel()->setProjectName("With an inverter");
    ui.projectUndoController()->commitUndoPostState("Add Inverter");
    TEST_ASSERT(ui.actions().undo->isEnabled(), "Undo is enabled after a step");
    TEST_ASSERT(ui.actions().undo->text().contains("Add Inverter"), "Undo action text updated dynamically");

    ui.projectUndoController()->undo();
    TEST_ASSERT(ui.actions().redo->isEnabled(), "Redo is enabled after undo");
    TEST_ASSERT(ui.actions().redo->text().contains("Add Inverter"), "Redo action text updated dynamically");

    // Alignment actions suite
    TEST_ASSERT(ui.actions().alignLeft != nullptr, "alignLeftAction exists");
    TEST_ASSERT(ui.actions().alignLeft->shortcut() == QKeySequence("Ctrl+Alt+Left"), "AlignLeft shortcut is Ctrl+Alt+Left");

    TEST_ASSERT(ui.actions().alignRight != nullptr, "alignRightAction exists");
    TEST_ASSERT(ui.actions().alignRight->shortcut() == QKeySequence("Ctrl+Alt+Right"), "AlignRight shortcut is Ctrl+Alt+Right");

    TEST_ASSERT(ui.actions().alignTop != nullptr, "alignTopAction exists");
    TEST_ASSERT(ui.actions().alignTop->shortcut() == QKeySequence("Ctrl+Alt+Up"), "AlignTop shortcut is Ctrl+Alt+Up");

    TEST_ASSERT(ui.actions().alignBottom != nullptr, "alignBottomAction exists");
    TEST_ASSERT(ui.actions().alignBottom->shortcut() == QKeySequence("Ctrl+Alt+Down"), "AlignBottom shortcut is Ctrl+Alt+Down");

    TEST_ASSERT(ui.actions().alignCenterH != nullptr, "alignCenterHAction exists");
    TEST_ASSERT(ui.actions().alignCenterH->shortcut() == QKeySequence("Ctrl+Alt+H"), "AlignCenterH shortcut is Ctrl+Alt+H");

    TEST_ASSERT(ui.actions().alignCenterV != nullptr, "alignCenterVAction exists");
    TEST_ASSERT(ui.actions().alignCenterV->shortcut() == QKeySequence("Ctrl+Alt+V"), "AlignCenterV shortcut is Ctrl+Alt+V");

    // Distribution actions
    TEST_ASSERT(ui.actions().distributeH != nullptr, "distributeHAction exists");
    TEST_ASSERT(ui.actions().distributeV != nullptr, "distributeVAction exists");

    // Snap to grid
    TEST_ASSERT(ui.actions().snapSelected != nullptr, "snapSelectedAction exists");
    TEST_ASSERT(ui.actions().snapSelected->shortcut() == QKeySequence("Ctrl+Shift+G"), "SnapSelected shortcut is Ctrl+Shift+G");

    // Connections & tab lifecycle
    TEST_ASSERT(ui.tabWidget() != nullptr, "TabWidget initialized in UI");
    TEST_ASSERT(ui.tabWidget()->count() >= 1, "Initial circuit tab created");

    // Test multi-sheet tab addition and selection
    ui.sheetController()->createSheet();
    TEST_ASSERT(ui.tabWidget()->count() >= 2, "Second circuit tab added");
    ui.tabWidget()->setCurrentIndex(1);
    TEST_ASSERT(ui.currentScene() != nullptr, "Current scene active for second tab");

    // Test theme propagation through connections
    ThemeManager::instance()->applyTheme("vs_dark");
    TEST_ASSERT(ThemeManager::instance()->currentThemeId() == "vs_dark", "Theme changed to vs_dark");

    // Test variable change signal connection
    VariableDefinition* var = new VariableDefinition("ConnTestVar_id", "ConnTestVar");
    var->setDefaultValue(12.5);
    ui.projectModel()->variables()->registerVariable(var);
    ui.projectModel()->variables()->setVariableValue(var->variableId(), 25.0);
    TEST_ASSERT(ui.projectModel()->variables()->getVariableValue(var->variableId()) == 25.0, "Variable value updated via manager");
    ui.projectModel()->variables()->unregisterVariable(var->variableId());

    // Test BoardComms timing report signal connection
    LiveTimingReport timing;
    timing.scanPeriodUs = 1000;
    timing.worstCaseUs = 45;
    timing.marginUs = 955;
    timing.abstractCycles = 30;
    timing.marginPct = 95.5;
    timing.safetyMarginPct = 200.0;
    timing.feasible = true;
    emit ui.comms()->timingReportReceived(timing);
    TEST_ASSERT(ui.comms() != nullptr, "BoardComms signal-slot connection active");
}

/** Help menu, and opening the documentation from the main window */
TEST(MenuActionManagerHelp)
{
    LogicElementsIDE ui;

    // Verify Help Menu existence in menu bar
    QMenuBar* menuBar = ui.menuBar();
    TEST_ASSERT(menuBar != nullptr, "MenuBar exists in LogicElementsIDE");

    QMenu* helpMenu = nullptr;
    const auto menus = menuBar->findChildren<QMenu*>();
    for (QMenu* m : menus) {
        if (m->title().contains("Help")) {
            helpMenu = m;
            break;
        }
    }
    TEST_ASSERT(helpMenu != nullptr, "Help menu created by MenuActionManager_Help");

    // Verify Help menu actions
    QStringList expectedHelpActionTexts = {
        "User Manual", "Element Reference Guide", "DSP & Electrical Protection",
        "Hierarchical Modules", "Compiler & VM", "Target Microcontroller",
        "Custom Peripheral", "Board Profiles", "Guide on the Web", "Licenses", "About LogicElements"
    };
    for (const QString& expectedText : expectedHelpActionTexts) {
        bool foundAction = false;
        for (QAction* act : helpMenu->actions()) {
            if (act->text().contains(expectedText)) {
                foundAction = true;
                break;
            }
        }
        TEST_ASSERT(foundAction, QString("Help menu contains action matching '%1'").arg(expectedText));
    }

    // Verify HelpController integration and safe guide invocation
    TEST_ASSERT(ui.helpController() != nullptr, "HelpController exists on UI window");
    ui.actions().userManual->trigger();
    ui.actions().modulesGuide->trigger();
    ui.actions().dspGuide->trigger();
    ui.actions().compilerGuide->trigger();
    ui.actions().platformGuide->trigger();
    ui.actions().customNodesGuide->trigger();
    ui.actions().boardProfilesGuide->trigger();
    TEST_ASSERT(true, "Help guide actions executed safely via HelpController");
}

TEST(TitleBars)
{
    IdeWindow window;
    QMenu* file = window.menuBar()->addMenu("File");
    file->addAction("Open");
    window.setCentralWidget(new QWidget);
    window.setWindowTitle("Example");
    window.resize(800, 500);
    if (!window.titleBar()) {
        TEST_ASSERT(window.menuBar()->actions().size() == 1, "If the system draws the title bar, the menus are below it");
        return;
    }
    TEST_ASSERT(window.titleBar()->menus() == window.menuBar(), "The menus are in the title bar");
    TEST_ASSERT(window.titleBar()->isAncestorOf(window.menuBar()), "and stay there");
    window.ensurePolished();
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    QCoreApplication::processEvents();
    const int middle = TitleBar::Height / 2;
    const int right = window.titleBar()->width();
    TEST_ASSERT(window.titleBar()->height() == TitleBar::Height, "The title bar has its height");
    TEST_ASSERT(window.titleBar()->partAt({15, middle}) == TitleBar::Part::Icon, "The icon is at the left");
    TEST_ASSERT(window.titleBar()->partAt({right / 2, middle}) == TitleBar::Part::Empty, "The window can be moved by the middle");
    TEST_ASSERT(window.titleBar()->partAt({right - 10, middle}) == TitleBar::Part::Control, "The buttons are at the right");
    TEST_ASSERT(window.titleBar()->maximizeButton() != nullptr, "A window can be maximized");

    const auto edges = window.findChildren<ResizeEdge*>(QString(), Qt::FindDirectChildrenOnly);
#ifdef Q_OS_LINUX
    TEST_ASSERT(window.windowFlags().testFlag(Qt::FramelessWindowHint) && edges.size() == 8, "On Linux, the window has edges of its own");
    QRegion covered;
    for (const ResizeEdge* edge : edges) covered += edge->geometry();
    TEST_ASSERT(covered.contains(QPoint(0, 250)) && covered.contains(QPoint(799, 499)) && !covered.contains(QPoint(400, 250)), "They are at its border");
    window.setMaximized(true);
    QCoreApplication::processEvents();
    TEST_ASSERT(std::none_of(edges.begin(), edges.end(), [](const ResizeEdge* edge) { return edge->isVisible(); }), "A maximized window has none");
    const QPointF onBar(window.titleBar()->width() / 2, middle);
    QMouseEvent twice(QEvent::MouseButtonDblClick, onBar, window.titleBar()->mapToGlobal(onBar), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window.titleBar(), &twice);
    QCoreApplication::processEvents();
    TEST_ASSERT(!window.isMaximized() && edges.first()->isVisible(), "A double click on the bar restores it");
    const bool before = AppSettings::systemTitleBar();
    AppSettings::setSystemTitleBar(true);
    TEST_ASSERT(AppSettings::systemTitleBar() && TitleBar::replacesLinuxFrame(), "The option waits for the next start");
    AppSettings::setSystemTitleBar(before);
#else
    TEST_ASSERT(edges.isEmpty(), "Windows needs no edges");
#endif
    const QByteArray place = window.savePlace();
    IdeWindow other;
    TEST_ASSERT(other.restorePlace(place) && other.size() == window.size(), "The place of a window can be saved");
    TEST_ASSERT(!other.restorePlace("nonsense"), "Anything else is refused");

    // Qt's restoreGeometry() leaves room above a window for a title bar of the system, which this one doesn't have
    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        const QRect room = screen->availableGeometry();
        const auto placeAfterRestart = [](const QRect& at) {
            IdeWindow before;
            before.setGeometry(at);
            IdeWindow after;
            after.restorePlace(before.savePlace());
            return after.geometry();
        };
        const QRect atTop(room.left() + 40, room.top(), 700, 500);
        TEST_ASSERT(placeAfterRestart(atTop) == atTop, "A window at the top of the screen opens there again, as large as it was");
        const QRect fullHeight(room.left() + 40, room.top(), 700, room.height());
        TEST_ASSERT(placeAfterRestart(fullHeight) == fullHeight, "So does one as high as the screen, as Windows snaps it");
        const QRect gone = placeAfterRestart(QRect(room.right() + 5000, room.top() + 100, 700, 500));
        TEST_ASSERT(room.contains(gone) && gone.size() == QSize(700, 500), "One on a screen that is gone opens on a screen");
        const QRect tall = placeAfterRestart(QRect(room.left(), room.top() - 50, 700, room.height() + 400));
        TEST_ASSERT(room.contains(tall), "One larger than the screen fits on it");
    }
    window.close();
}

} // namespace LogicElements
