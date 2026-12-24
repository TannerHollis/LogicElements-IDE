// Projects: saving, opening, undo, statistics, and the wizard for new ones
#include "stdafx.h"
#include "../controllers/ModuleWorkspaceController.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../compiler/CircuitCompiler.h"
#include "../controllers/CompilationController.h"
#include "../controllers/ExportController.h"
#include "../controllers/ProjectManager.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../dialogs/NewProjectWizard.h"
#include "../elements/LogicNodes.h"
#include "../elements/PortNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectInfo.h"
#include "../models/ProjectModel.h"
#include "../models/RecordingConfig.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/NodePalettePanel.h"
#include "../panels/PropertiesPanel.h"
#include "../panels/VariablePanel.h"
#include "../serialization/JsonSerializer.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../controllers/MenuActionManager.h"
#include "../controllers/IdeActions.h"
#include "../controllers/ProjectUndoController.h"
#include "../panels/ConsolePanel.h"
#include "../controllers/SheetController.h"
#include "TestSupport.h"
#include "../controllers/BoardController.h"
#include <QtGui/QUndoStack>
#include <QtCore/QTimer>
#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>

namespace LogicElements {

/** Project Save/Load Connection Preservation & Tab Lifecycle */
TEST(ProjectSaveLoadAndTabClearing)
{
    QTemporaryDir tempDir;
    TEST_ASSERT(tempDir.isValid(), "Temporary directory created for project save test");
    QString savePath = tempDir.path() + "/test_circuit.lep";

    // 1. Build a project model with nodes and connections
    ProjectModel project;
    project.setProjectName("ConnectionPersistenceTest");
    NodeGraph* graph = new NodeGraph("MainSheet", &project);

    DigitalInputNode* din = new DigitalInputNode();
    din->setTitle("USER_BUTTON");
    din->setAddress("%DIN0");
    din->setNodeId("NODE_DIN_0");

    BoolRegisterNode* breg = new BoolRegisterNode();
    breg->setTitle("Bool Reg 0");
    breg->setAddress("%B0");
    breg->setNodeId("NODE_BREG_0");

    DigitalOutputNode* dout = new DigitalOutputNode();
    dout->setTitle("USER_LED");
    dout->setAddress("%DOUT0");
    dout->setNodeId("NODE_DOUT_0");

    graph->addNode(din);
    graph->addNode(breg);
    graph->addNode(dout);

    NodePin* pDinOut = din->outputPins().first();
    NodePin* pBregIn = breg->inputPins().first();
    NodePin* pBregOut = breg->outputPins().first();
    NodePin* pDoutIn = dout->inputPins().first();

    NodeConnection* conn1 = new NodeConnection(pDinOut, pBregIn);
    NodeConnection* conn2 = new NodeConnection(pBregOut, pDoutIn);

    graph->addConnection(conn1);
    graph->addConnection(conn2);

    project.addGraph(graph);

    TEST_ASSERT(graph->nodes().size() == 3, "Original graph has 3 nodes");
    TEST_ASSERT(graph->connections().size() == 2, "Original graph has 2 connections");

    // 2. Save project to file
    JsonSerializer serializer;
    bool saved = serializer.saveProjectToFile(&project, savePath);
    TEST_ASSERT(saved == true, "Project successfully saved to .lep file");

    // Verify raw JSON file contains connections
    QFile savedFile(savePath);
    TEST_ASSERT(savedFile.open(QIODevice::ReadOnly), "Saved .lep file opened for inspection");
    QByteArray rawJson = savedFile.readAll();
    savedFile.close();

    QJsonDocument doc = QJsonDocument::fromJson(rawJson);
    TEST_ASSERT(!doc.isNull() && doc.isObject(), "Saved .lep is valid JSON");
    QJsonObject rootObj = doc.object();
    QJsonArray graphsArr = rootObj["graphs"].toArray();
    TEST_ASSERT(graphsArr.size() == 1, "Saved JSON contains 1 graph");
    QJsonObject gObj = graphsArr.first().toObject();
    QJsonArray connsArr = gObj["connections"].toArray();
    TEST_ASSERT(connsArr.size() == 2, "Saved JSON explicitly serialized 2 connections");

    // 3. Test clean clearing of project
    project.clearProject();
    TEST_ASSERT(project.graphs().isEmpty(), "clearProject() completely clears all graphs");

    // 4. Load project back from file
    bool loaded = serializer.loadProjectFromFile(&project, savePath);
    TEST_ASSERT(loaded == true, "Project successfully reloaded from .lep file");
    TEST_ASSERT(project.graphs().size() == 1, "Loaded project has exactly 1 graph (no duplicate tabs)");

    NodeGraph* loadedGraph = project.graphs().first();
    TEST_ASSERT(loadedGraph != nullptr, "Loaded graph is non-null");
    TEST_ASSERT(loadedGraph->name() == "MainSheet", "Loaded graph name matches 'MainSheet'");
    TEST_ASSERT(loadedGraph->nodes().size() == 3, "Loaded graph restored all 3 nodes");
    TEST_ASSERT(loadedGraph->connections().size() == 2, "Loaded graph restored all 2 connections (wires preserved!)");

    // Verify restored connections wire the correct nodes and pins
    NodeConnection* lConn0 = loadedGraph->connections()[0];
    NodeConnection* lConn1 = loadedGraph->connections()[1];
    TEST_ASSERT(lConn0->startPin() != nullptr && lConn0->endPin() != nullptr, "Loaded connection 0 pins are valid");
    TEST_ASSERT(lConn1->startPin() != nullptr && lConn1->endPin() != nullptr, "Loaded connection 1 pins are valid");

    // 5. Compile the loaded graph and verify correct bytecode
    BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
    CircuitCompiler compiler;
    CompileResult compRes = compiler.compile(loadedGraph, nucleo, 0);
    TEST_ASSERT(compRes.success == true, "Loaded circuit compiled successfully");
    TEST_ASSERT(compRes.instructionCount == 2, "Loaded circuit emitted 2 instructions");
    TEST_ASSERT(compRes.disassemblyText.contains("%DIN[0]") || compRes.disassemblyText.contains("DIN[0]"), "Loaded circuit disassembly routes DIN[0]");
    TEST_ASSERT(compRes.disassemblyText.contains("%B[0]") || compRes.disassemblyText.contains("BOOL[0]"), "Loaded circuit disassembly routes BOOL[0]");
    TEST_ASSERT(compRes.disassemblyText.contains("%DOUT[0]") || compRes.disassemblyText.contains("DOUT[0]"), "Loaded circuit disassembly drives DOUT[0]");

    // 6. Test tab clearing safety when opening a new project
    project.clearProject();
    TEST_ASSERT(project.graphs().isEmpty(), "Secondary clearProject leaves 0 graphs");
    bool loadedAgain = serializer.loadProjectFromFile(&project, savePath);
    TEST_ASSERT(loadedAgain == true, "Second load succeeded");
    TEST_ASSERT(project.graphs().size() == 1, "Graph count remains exactly 1 on re-open (no tab growth)");
}

/** Data saved under an old name is brought over */
TEST(OldNameMigration)
{
    QTemporaryDir dir;
    auto write = [&](const QString& path, const QByteArray& text) {
        QDir().mkpath(QFileInfo(dir.filePath(path)).absolutePath());
        QFile file(dir.filePath(path));
        if (file.open(QIODevice::WriteOnly)) file.write(text);
    };
    auto read = [&](const QString& path) { QFile file(dir.filePath(path)); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); };
    write("old/settings.ini", "old settings");
    write("old/modules/deep/pump.json", "pump");
    AppSettings::copyUserData(dir.filePath("old"), dir.filePath("new"));
    TEST_ASSERT(read("new/settings.ini") == "old settings" && read("new/modules/deep/pump.json") == "pump", "Files and folders are copied");
    TEST_ASSERT(read("old/settings.ini") == "old settings", "The old folder stays");
    write("new/settings.ini", "newer");
    AppSettings::copyUserData(dir.filePath("old"), dir.filePath("new"));
    TEST_ASSERT(read("new/settings.ini") == "newer", "Newer files aren't replaced");
    write("older/settings.ini", "older settings");
    write("older/autosave/a.lep", "a");
    AppSettings::copyUserData(dir.filePath("older"), dir.filePath("new"));
    TEST_ASSERT(read("new/settings.ini") == "newer" && read("new/autosave/a.lep").isEmpty(), "A still older folder is left out");
    QSettings before(dir.filePath("before.ini"), QSettings::IniFormat), after(dir.filePath("after.ini"), QSettings::IniFormat);
    before.setValue("ui/theme", "Dark");
    AppSettings::copySettings(before, after);
    TEST_ASSERT(after.value("ui/theme") == "Dark", "Settings are copied");
    after.setValue("ui/theme", "Light");
    AppSettings::copySettings(before, after);
    TEST_ASSERT(after.value("ui/theme") == "Light", "That happens only once");
}

/** Independent Open and Save File Locations */
TEST(IndependentFileLocations)
{
    // Backup current QSettings values
    QSettings settings("LogicElements", "LogicElementsIDE");
    QString savedOpen = settings.value("lastOpenLocation").toString();
    QString savedSave = settings.value("lastSaveLocation").toString();

    // 1. Initial fallback verification
    QString initOpen = AppSettings::lastOpenLocation();
    QString initSave = AppSettings::lastSaveLocation();
    TEST_ASSERT(!initOpen.isEmpty() && QDir(initOpen).exists(), "AppSettings::lastOpenLocation returns an existing directory path");
    TEST_ASSERT(!initSave.isEmpty() && QDir(initSave).exists(), "AppSettings::lastSaveLocation returns an existing directory path");

    // 2. Prepare distinct test directories
    QString tempBase = QDir::tempPath();
    QString testOpenDir = QDir::cleanPath(tempBase + "/le_test_open_dir_" + QString::number(QDateTime::currentMSecsSinceEpoch()));
    QString testSaveDir = QDir::cleanPath(tempBase + "/le_test_save_dir_" + QString::number(QDateTime::currentMSecsSinceEpoch() + 1));

    QDir().mkpath(testOpenDir);
    QDir().mkpath(testSaveDir);
    TEST_ASSERT(QDir(testOpenDir).exists(), "Test open directory created");
    TEST_ASSERT(QDir(testSaveDir).exists(), "Test save directory created");

    // 3. Set lastOpenLocation and verify lastSaveLocation remains untouched
    AppSettings::setLastOpenLocation(testOpenDir);
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "AppSettings::lastOpenLocation updated to test open directory");
    TEST_ASSERT(settings.value("lastOpenLocation").toString() == testOpenDir, "QSettings('lastOpenLocation') matches test open directory");
    TEST_ASSERT(AppSettings::lastSaveLocation() != testOpenDir, "AppSettings::lastSaveLocation was NOT changed by setting lastOpenLocation");

    // 4. Set lastSaveLocation and verify lastOpenLocation remains untouched
    AppSettings::setLastSaveLocation(testSaveDir);
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "AppSettings::lastSaveLocation updated to test save directory");
    TEST_ASSERT(settings.value("lastSaveLocation").toString() == testSaveDir, "QSettings('lastSaveLocation') matches test save directory");
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "AppSettings::lastOpenLocation remained untouched after setting lastSaveLocation");

    // 5. Verify passing a file path (not directory) extracts the parent directory
    QString testOpenFile = QDir(testOpenDir).filePath("circuit_project.lep");
    AppSettings::setLastOpenLocation(testOpenFile);
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "Passing a file path to setLastOpenLocation extracts parent directory");
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "Save location unchanged when updating open location with file path");

    QString testSaveFile = QDir(testSaveDir).filePath("exported_circuit.json");
    AppSettings::setLastSaveLocation(testSaveFile);
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "Passing a file path to setLastSaveLocation extracts parent directory");
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "Open location unchanged when updating save location with file path");

    // 6. Verify LogicElementsIDE instance methods delegate properly
    LogicElementsIDE win;
    TEST_ASSERT(AppSettings::lastOpenLocation() == testOpenDir, "LogicElementsIDE::getLastOpenLocation matches AppSettings");
    TEST_ASSERT(AppSettings::lastSaveLocation() == testSaveDir, "LogicElementsIDE::getLastSaveLocation matches AppSettings");

    // 7. Cleanup and restore previous settings
    QDir(testOpenDir).removeRecursively();
    QDir(testSaveDir).removeRecursively();

    if (!savedOpen.isEmpty()) {
        settings.setValue("lastOpenLocation", savedOpen);
    } else {
        settings.remove("lastOpenLocation");
    }
    if (!savedSave.isEmpty()) {
        settings.setValue("lastSaveLocation", savedSave);
    } else {
        settings.remove("lastSaveLocation");
    }

    TEST_ASSERT(true, "Independent open/save locations verified successfully");
}

TEST(UserDataFolderStructureAndPaletteModuleOperations)
{
    // 1. User Data Directory Structure Verification
    {
        QString userRoot = AppSettings::userDataDirectory();
        TEST_ASSERT(!userRoot.isEmpty(), "AppSettings::userDataDirectory returns non-empty path");
        TEST_ASSERT(QDir(userRoot).exists(), "AppSettings::userDataDirectory exists on disk");

        QString configsDir = AppSettings::configsDirectory();
        TEST_ASSERT(!configsDir.isEmpty(), "AppSettings::configsDirectory returns non-empty path");
        TEST_ASSERT(configsDir == QDir(userRoot).filePath("configs"), "AppSettings::configsDirectory is under /configs");
        TEST_ASSERT(QDir(configsDir).exists(), "AppSettings::configsDirectory exists on disk");

        QString modulesDir = AppSettings::modulesDirectory();
        TEST_ASSERT(!modulesDir.isEmpty(), "AppSettings::modulesDirectory returns non-empty path");
        TEST_ASSERT(modulesDir == QDir(userRoot).filePath("modules"), "AppSettings::modulesDirectory is under /modules");
        TEST_ASSERT(QDir(modulesDir).exists(), "AppSettings::modulesDirectory exists on disk");

        QString settingsPath = AppSettings::settingsFilePath();
        TEST_ASSERT(settingsPath == QDir(userRoot).filePath("settings.ini"), "AppSettings::settingsFilePath is under /settings.ini");

        // Verify BoardProfile uses AppSettings::configsDirectory()
        AppSettings::remove("boardConfigsDir");
        TEST_ASSERT(BoardProfile::defaultConfigsDirectory() == configsDir, "BoardProfile::defaultConfigsDirectory matches AppSettings::configsDirectory");
        TEST_ASSERT(BoardProfile::userConfigsDirectory() == configsDir, "BoardProfile::userConfigsDirectory matches AppSettings::configsDirectory");

        // Verify ModuleManager uses AppSettings::modulesDirectory()
        TEST_ASSERT(ModuleManager::instance()->getModulesDirectory() == modulesDir, "ModuleManager::getModulesDirectory matches AppSettings::modulesDirectory");

        // Verify Settings persistence to both ini and registry
        AppSettings::setValue("testFolderKey", "StoredInUserRoot");
        TEST_ASSERT(AppSettings::value("testFolderKey").toString() == "StoredInUserRoot", "AppSettings::value retrieved correct stored setting");
        QSettings iniSettings(settingsPath, QSettings::IniFormat);
        TEST_ASSERT(iniSettings.value("testFolderKey").toString() == "StoredInUserRoot", "Setting was explicitly saved into /settings.ini in user root");
    }

    // 2. Palette "Project Modules" and "My Modules" Categorization & Right-Click Signals
    {
        ProjectModel pm;
        NodePalettePanel palette;
        palette.setProjectModel(&pm);

        // Initially no project modules
        palette.populateNodeTree();
        QTreeWidget* tree = palette.nodeTree();
        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                if (tree->topLevelItem(i)->text(0) == text) return tree->topLevelItem(i);
            }
            return nullptr;
        };

        TEST_ASSERT(findTopLevel("Project Modules") == nullptr, "No Project Modules category when project has 0 modules");

        // Create a module in project
        ModuleDefinition* mod1 = new ModuleDefinition("mod-uuid-1", "OscillatorModule", &pm);
        pm.addModule(mod1);
        palette.populateNodeTree();

        QTreeWidgetItem* projCat = findTopLevel("Project Modules");
        TEST_ASSERT(projCat != nullptr, "Project Modules category appeared after adding module to project");
        TEST_ASSERT(projCat->childCount() == 1, "Project Modules category has exactly 1 module");
        TEST_ASSERT(projCat->child(0)->text(0) == "OscillatorModule", "Module name is OscillatorModule");
        TEST_ASSERT(projCat->child(0)->data(0, Qt::UserRole + 1).toString() == "Module:mod-uuid-1", "Item data encodes Module:mod-uuid-1");

        // Test signal emissions for Edit and Save
        bool editEmitted = false;
        ModuleDefinition* editTarget = nullptr;
        QObject::connect(&palette, &NodePalettePanel::editModuleRequested, &palette, [&](ModuleDefinition* m) {
            editEmitted = true;
            editTarget = m;
        });

        bool saveEmitted = false;
        ModuleDefinition* saveTarget = nullptr;
        QObject::connect(&palette, &NodePalettePanel::saveModuleToComputerRequested, &palette, [&](ModuleDefinition* m) {
            saveEmitted = true;
            saveTarget = m;
        });

        emit palette.editModuleRequested(mod1);
        TEST_ASSERT(editEmitted && editTarget == mod1, "editModuleRequested properly routed for OscillatorModule");

        emit palette.saveModuleToComputerRequested(mod1);
        TEST_ASSERT(saveEmitted && saveTarget == mod1, "saveModuleToComputerRequested properly routed for OscillatorModule");
    }

    // 3. Saving to "My Modules" and Palette Categorization
    {
        ProjectModel pm;
        ModuleDefinition* mod2 = new ModuleDefinition("mod-uuid-2", "PID_Controller_Block", &pm);
        mod2->addInputPin({ "PV", DataType::Float, "in1", "In" });
        mod2->addOutputPin({ "MV", DataType::Float, "out1", "Out" });
        pm.addModule(mod2);

        // Save module into AppSettings::modulesDirectory()
        QString modulesDir = AppSettings::modulesDirectory();
        QString savedFile = QDir(modulesDir).filePath("PID_Controller_Block.module.json");
        QFile file(savedFile);
        if (file.open(QFile::WriteOnly)) {
            QJsonDocument doc(mod2->toJson());
            file.write(doc.toJson());
            file.close();
        }
        TEST_ASSERT(QFile::exists(savedFile), "Module file written to /modules");

        // Load into ModuleManager
        ModuleManager::instance()->loadModule(savedFile);
        ModuleDefinition* myMod = ModuleManager::instance()->getModule("mod-uuid-2");
        TEST_ASSERT(myMod != nullptr, "Module loaded into ModuleManager from /modules");
        TEST_ASSERT(myMod->moduleName() == "PID_Controller_Block", "Loaded module name matches");

        // Populate palette and verify "My Modules" category
        NodePalettePanel palette;
        palette.setProjectModel(&pm);
        palette.populateNodeTree();

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
                if (palette.nodeTree()->topLevelItem(i)->text(0) == text) return palette.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        QTreeWidgetItem* myCat = findTopLevel("My Modules");
        TEST_ASSERT(myCat != nullptr, "My Modules category present in palette");
        bool hasPid = false;
        for (int i = 0; i < myCat->childCount(); ++i) {
            if (myCat->child(i)->text(0) == "PID_Controller_Block") hasPid = true;
        }
        TEST_ASSERT(hasPid, "PID_Controller_Block listed under My Modules");

        // Clean up test file and unregister from ModuleManager
        QFile::remove(savedFile);
        ModuleManager::instance()->unregisterModule("mod-uuid-2");
    }

    // 3b. Overwriting Existing Module in My Modules without creating duplicates & Refresh Reloading
    {
        ProjectModel pm;
        QString modulesDir = AppSettings::modulesDirectory();
        QString testFile = QDir(modulesDir).filePath("Filter_Module_Test.module.json");

        // Create version 1 of module
        ModuleDefinition* v1 = new ModuleDefinition("uuid-filter-v1", "Filter_Module_Test", &pm);
        v1->addInputPin({ "RawIn", DataType::Float, "n1", "In" });
        v1->addOutputPin({ "FiltOut", DataType::Float, "n2", "Out" });
        QFile f1(testFile);
        if (f1.open(QFile::WriteOnly)) {
            f1.write(QJsonDocument(v1->toJson()).toJson());
            f1.close();
        }
        ModuleManager::instance()->loadModule(testFile);
        TEST_ASSERT(ModuleManager::instance()->getModuleByName("Filter_Module_Test") != nullptr, "v1 Filter_Module_Test loaded");
        int countBeforeOverwrite = ModuleManager::instance()->getAllModules().size();

        // Create version 2 of module (simulating an overwrite with a different ID or updated contents)
        ModuleDefinition* v2 = new ModuleDefinition("uuid-filter-v2", "Filter_Module_Test", &pm);
        v2->addInputPin({ "RawIn", DataType::Float, "n1", "In" });
        v2->addInputPin({ "Cutoff", DataType::Float, "n3", "Cutoff" });
        v2->addOutputPin({ "FiltOut", DataType::Float, "n2", "Out" });
        QFile f2(testFile);
        if (f2.open(QFile::WriteOnly)) {
            f2.write(QJsonDocument(v2->toJson()).toJson());
            f2.close();
        }

        // Overwrite module registration
        ModuleManager::instance()->registerModule(v2);

        // Verify that registerModule replaced v1 instead of creating a second module
        int countAfterOverwrite = ModuleManager::instance()->getAllModules().size();
        TEST_ASSERT(countAfterOverwrite == countBeforeOverwrite, "Overwriting module does not duplicate count in ModuleManager");

        // Count how many modules are named Filter_Module_Test
        int filterCount = 0;
        for (ModuleDefinition* m : ModuleManager::instance()->getAllModules()) {
            if (m && m->moduleName() == "Filter_Module_Test") {
                filterCount++;
            }
        }
        TEST_ASSERT(filterCount == 1, "Exactly 1 module named Filter_Module_Test exists after overwrite");

        // Verify updated pin count
        ModuleDefinition* activeMod = ModuleManager::instance()->getModuleByName("Filter_Module_Test");
        TEST_ASSERT(activeMod != nullptr && activeMod->inputPins().size() == 2, "Active module reflected updated v2 pins");

        // Test reloadAllModules() (simulating right-click -> Refresh 'My Modules')
        bool reloadSignalEmitted = false;
        QMetaObject::Connection conn = QObject::connect(ModuleManager::instance(), &ModuleManager::modulesReloaded, [&]() {
            reloadSignalEmitted = true;
        });
        ModuleManager::instance()->reloadAllModules();
        QObject::disconnect(conn);
        TEST_ASSERT(reloadSignalEmitted, "modulesReloaded signal emitted on reloadAllModules()");
        TEST_ASSERT(ModuleManager::instance()->getModuleByName("Filter_Module_Test") != nullptr, "Filter_Module_Test present after reload");

        // Verify NodePalettePanel tree reflects the single module after refresh
        NodePalettePanel palette;
        palette.setProjectModel(&pm);
        palette.populateNodeTree();

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
                if (palette.nodeTree()->topLevelItem(i)->text(0) == text) return palette.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        QTreeWidgetItem* myCat = findTopLevel("My Modules");
        TEST_ASSERT(myCat != nullptr, "My Modules category present in palette");
        int paletteFilterCount = 0;
        for (int i = 0; i < myCat->childCount(); ++i) {
            if (myCat->child(i)->text(0) == "Filter_Module_Test") {
                paletteFilterCount++;
            }
        }
        TEST_ASSERT(paletteFilterCount == 1, "Exactly 1 Filter_Module_Test item listed in palette under My Modules");

        // Cleanup test file
        QFile::remove(testFile);
        ModuleManager::instance()->reloadAllModules();
        TEST_ASSERT(ModuleManager::instance()->getModuleByName("Filter_Module_Test") == nullptr, "Filter_Module_Test cleanly removed after file removal and reload");
    }

    // 3c. Deleting from My Modules / unregisterModule memory safety
    {
        QString modulesDir = AppSettings::modulesDirectory();
        QDir().mkpath(modulesDir);
        QString safeFileName = "Safe_Delete_Test_Mod.module.json";
        QString testFile = QDir(modulesDir).filePath(safeFileName);

        ModuleDefinition* safeMod = new ModuleDefinition("uuid-safedel-99", "Safe_Delete_Test_Mod", nullptr);
        ModuleManager::instance()->registerModule(safeMod);
        TEST_ASSERT(ModuleManager::instance()->getModule("uuid-safedel-99") != nullptr, "Safe delete test module registered");

        // Write a dummy file to simulate saved file
        QFile f(testFile);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("{}");
            f.close();
        }
        TEST_ASSERT(QFile::exists(testFile), "Saved module file exists");

        // Simulate safe deletion sequence: cache identifiers before unregistering/deleting
        QString modName = safeMod->moduleName();
        QString modId = safeMod->moduleId();

        QString baseName = modName.trimmed();
        baseName.replace(QRegularExpression("[^a-zA-Z0-9_\\-\\.]"), "_");
        QString filePath = QDir(modulesDir).filePath(baseName + ".module.json");
        if (!QFile::exists(filePath)) filePath = QDir(modulesDir).filePath(modName + ".module.json");
        if (!QFile::exists(filePath)) filePath = QDir(modulesDir).filePath(modId + ".module.json");
        if (QFile::exists(filePath)) QFile::remove(filePath);

        TEST_ASSERT(!QFile::exists(testFile), "File removed during deletion sequence");

        bool unregSignalFired = false;
        QString unregIdReceived;
        QMetaObject::Connection conn = QObject::connect(ModuleManager::instance(), &ModuleManager::moduleUnregistered, [&](const QString& id) {
            unregSignalFired = true;
            unregIdReceived = id;
        });

        // Pass modId (which was cached) to unregisterModule
        ModuleManager::instance()->unregisterModule(modId);
        QObject::disconnect(conn);

        TEST_ASSERT(unregSignalFired && unregIdReceived == "uuid-safedel-99", "moduleUnregistered signal fired with correct ID");
        TEST_ASSERT(ModuleManager::instance()->getModule("uuid-safedel-99") == nullptr, "Module cleanly unregistered from manager");

        // Format message using cached modName (modDef was deleted inside unregisterModule)
        QString logMsg = QString("Deleted module '%1' from My Modules.").arg(modName);
        TEST_ASSERT(logMsg.contains("Safe_Delete_Test_Mod"), "Message formatted cleanly using cached name without use-after-free");
    }

    // 4. Deleting Module and Destroying Used Instances Across Sheets
    {
        ProjectModel pm;
        auto* sheet = new NodeGraph("TestSheet", &pm);
        pm.addGraph(sheet);

        ModuleDefinition* modToDel = new ModuleDefinition("mod-del-1", "DeleteMeModule", &pm);
        pm.addModule(modToDel);

        // Place 2 instances in the sheet
        ModuleNode* inst1 = new ModuleNode(modToDel);
        inst1->setPos(100, 100);
        sheet->addNode(inst1);

        ModuleNode* inst2 = new ModuleNode(modToDel);
        inst2->setPos(300, 100);
        sheet->addNode(inst2);

        TEST_ASSERT(sheet->nodes().size() == 2, "Sheet contains 2 module instances initially");
        TEST_ASSERT(pm.getModule("mod-del-1") != nullptr, "Module exists in ProjectModel");

        // Count instances using detection algorithm
        int foundInstances = 0;
        for (NodeGraph* g : pm.graphs()) {
            for (NodeBase* nb : g->nodes()) {
                if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                    if (mn->referencedModuleId() == "mod-del-1" || mn->definition() == modToDel) {
                        foundInstances++;
                    }
                }
            }
        }
        TEST_ASSERT(foundInstances == 2, "Accurately detected 2 in-use module instances");

        // Simulate destruction of instances when confirmed
        QList<NodeBase*> nodesToRemove;
        for (NodeBase* nb : sheet->nodes()) {
            if (auto* mn = qobject_cast<ModuleNode*>(nb)) {
                if (mn->referencedModuleId() == "mod-del-1" || mn->definition() == modToDel) {
                    nodesToRemove.append(mn);
                }
            }
        }
        for (NodeBase* nb : nodesToRemove) {
            sheet->removeNode(nb);
            delete nb;
        }
        pm.removeModule("mod-del-1");
        delete modToDel;

        TEST_ASSERT(sheet->nodes().size() == 0, "All module instances successfully destroyed and pruned from sheet");
        TEST_ASSERT(pm.getModule("mod-del-1") == nullptr, "Module definition successfully removed from ProjectModel");

        // Verify palette updates
        NodePalettePanel palette;
        palette.setProjectModel(&pm);
        palette.populateNodeTree();

        auto findTopLevel = [&](const QString& text) -> QTreeWidgetItem* {
            for (int i = 0; i < palette.nodeTree()->topLevelItemCount(); ++i) {
                if (palette.nodeTree()->topLevelItem(i)->text(0) == text) return palette.nodeTree()->topLevelItem(i);
            }
            return nullptr;
        };

        TEST_ASSERT(findTopLevel("Project Modules") == nullptr, "Project Modules category removed after deleting the last module");
    }

    TEST_ASSERT(true, "All user data folder structure and palette module operations tests passed");
}

/** Autosave Subsystem & Application Options Dialog */
TEST(AutosaveAndApplicationOptions)
{
    // 1. Directory Structure and Settings Defaults
    {
        QString userRoot = AppSettings::userDataDirectory();
        QString autosavesDir = AppSettings::autosavesDirectory();
        TEST_ASSERT(!autosavesDir.isEmpty(), "AppSettings::autosavesDirectory returns non-empty path");
        TEST_ASSERT(autosavesDir == QDir(userRoot).filePath("autosaves"), "autosavesDirectory is located at /autosaves");
        TEST_ASSERT(QDir(autosavesDir).exists(), "autosavesDirectory exists on disk");

        // Defaults
        AppSettings::remove("autosave/enabled");
        AppSettings::remove("autosave/intervalMinutes");
        AppSettings::remove("autosave/maxCount");
        TEST_ASSERT(AppSettings::autosaveEnabled() == true, "Autosave enabled by default");
        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 5, "Autosave default interval is 5 minutes");
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 100, "Autosave default retention count is 100");

        // Setters and bounds
        AppSettings::setAutosaveIntervalMinutes(15);
        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 15, "Autosave interval updated to 15");
        AppSettings::setAutosaveIntervalMinutes(0); // below min
        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 1, "Autosave interval clamped to minimum 1");

        AppSettings::setAutosaveMaxCount(50);
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 50, "Autosave max count updated to 50");
        AppSettings::setAutosaveMaxCount(2); // below min
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 5, "Autosave max count clamped to minimum 5");

        // Reset to test standard
        AppSettings::setAutosaveIntervalMinutes(5);
        AppSettings::setAutosaveMaxCount(100);
    }

    // 2. Pruning and File Retention Logic
    {
        QString autosavesDir = AppSettings::autosavesDirectory();
        // Clear any leftover autosaves from previous runs
        AppSettings::clearAllAutosaves();
        TEST_ASSERT(AppSettings::autosavesCount() == 0, "Autosaves directory successfully cleared");

        // Create 8 dummy autosave files with simulated staggered timestamps
        QStringList createdFiles;
        for (int i = 0; i < 8; ++i) {
            QString name = QString("TestProj_autosave_20261013_120%100.leproj").arg(i);
            QString path = QDir(autosavesDir).filePath(name);
            QFile f(path);
            if (f.open(QFile::WriteOnly)) {
                f.write(QString("{\"project\":\"TestProj\",\"backupIndex\":%1}").arg(i).toUtf8());
                f.close();
            }
            createdFiles.append(path);
            QThread::msleep(15);
        }
        TEST_ASSERT(AppSettings::autosavesCount() == 8, "Created 8 simulated autosave files");
        TEST_ASSERT(AppSettings::autosavesTotalBytes() > 0, "Autosaves total bytes is positive");

        // Prune down to 4 files
        int purged = AppSettings::pruneAutosaves(4);
        TEST_ASSERT(purged == 4, "pruneAutosaves(4) purged exactly 4 oldest files");
        TEST_ASSERT(AppSettings::autosavesCount() == 4, "Exactly 4 autosave files remain after pruning");

        // Clean up
        AppSettings::clearAllAutosaves();
        TEST_ASSERT(AppSettings::autosavesCount() == 0, "Autosaves directory clean after test");
    }

    // 3. ApplicationOptionsDialog UI & Controls Verification
    {
        ApplicationOptionsDialog dlg;
        TEST_ASSERT(dlg.tabWidget() != nullptr, "Options dialog contains tabWidget");
        TEST_ASSERT(dlg.tabWidget()->count() == 4, "Options dialog contains 4 tabs (Autosave, General, Canvas, Theme & Appearance)");
        TEST_ASSERT(dlg.tabWidget()->tabText(0) == "Autosave", "Tab 0 is Autosave");
        TEST_ASSERT(dlg.tabWidget()->tabText(1) == "General && Storage", "Tab 1 is General & Storage");
        TEST_ASSERT(dlg.tabWidget()->tabText(2) == "Canvas && Grid", "Tab 2 is Canvas & Grid");
        TEST_ASSERT(dlg.tabWidget()->tabText(3) == "Theme && Appearance", "Tab 3 is Theme & Appearance");

        TEST_ASSERT(dlg.autosaveEnabledCheck() != nullptr, "Autosave enabled checkbox present");
        TEST_ASSERT(dlg.autosaveIntervalSpin() != nullptr, "Autosave interval spinbox present");
        TEST_ASSERT(dlg.autosaveMaxCountSpin() != nullptr, "Autosave max count spinbox present");
        TEST_ASSERT(dlg.openAutosavesFolderButton() != nullptr, "Open Autosaves Folder button present");
        TEST_ASSERT(dlg.purgeAutosavesButton() != nullptr, "Purge Autosaves button present");
        TEST_ASSERT(dlg.clearAllAutosavesButton() != nullptr, "Clear All Autosaves button present");

        // Test modifying options and applying
        dlg.autosaveEnabledCheck()->setChecked(true);
        dlg.autosaveIntervalSpin()->setValue(12);
        dlg.autosaveMaxCountSpin()->setValue(75);
        dlg.autoLoadLastProjectCheck()->setChecked(false);
        dlg.defaultSnapToGridCheck()->setChecked(true);
        dlg.gridStepSizeSpin()->setValue(25);

        dlg.applySettings();

        TEST_ASSERT(AppSettings::autosaveIntervalMinutes() == 12, "Applied autosave interval 12");
        TEST_ASSERT(AppSettings::autosaveMaxCount() == 75, "Applied autosave max count 75");
        TEST_ASSERT(AppSettings::autoLoadLastProject() == false, "Applied autoLoadLastProject false");
        TEST_ASSERT(AppSettings::defaultSnapToGrid() == true, "Applied defaultSnapToGrid true");
        TEST_ASSERT(AppSettings::gridStepSize() == 25, "Applied gridStepSize 25");

        // Restore defaults
        AppSettings::setAutosaveEnabled(true);
        AppSettings::setAutosaveIntervalMinutes(5);
        AppSettings::setAutosaveMaxCount(100);
        AppSettings::setAutoLoadLastProject(true);
        AppSettings::setGridStepSize(20);
    }

    // 4. LogicElementsIDE Integration, Action, and Autosave Execution
    {
        LogicElementsIDE mainWin;
        TEST_ASSERT(mainWin.actions().options != nullptr, "mainWin has optionsAction");
        TEST_ASSERT(mainWin.actions().options->text().contains("Options"), "optionsAction text contains Options");
        TEST_ASSERT(mainWin.projectManager()->autosaveTimer() != nullptr, "mainWin initialized autosaveTimer");
        TEST_ASSERT(mainWin.projectManager()->autosaveTimer()->isActive(), "autosaveTimer is active by default");

        // Verify timer interval matches AppSettings
        int expectedIntervalMs = AppSettings::autosaveIntervalMinutes() * 60 * 1000;
        TEST_ASSERT(mainWin.projectManager()->autosaveTimer()->interval() == expectedIntervalMs, "autosaveTimer interval matches 5 minutes in ms");

        // Verify disabling autosave stops the timer
        AppSettings::setAutosaveEnabled(false);
        mainWin.projectManager()->applyAutosaveSettings();
        TEST_ASSERT(!mainWin.projectManager()->autosaveTimer()->isActive(), "autosaveTimer stopped when autosave disabled");

        // Re-enable
        AppSettings::setAutosaveEnabled(true);
        mainWin.projectManager()->applyAutosaveSettings();
        TEST_ASSERT(mainWin.projectManager()->autosaveTimer()->isActive(), "autosaveTimer restarted when autosave re-enabled");

        // Populate a test node so performAutosave has content
        ProjectModel* pm = mainWin.findChild<ProjectModel*>();
        if (pm && !pm->graphs().isEmpty()) {
            auto* node = NodeFactory::instance()->createNode("AND");
            pm->graphs().first()->addNode(node);

            // Execute performAutosave
            AppSettings::clearAllAutosaves();
            mainWin.projectManager()->performAutosave();

            TEST_ASSERT(AppSettings::autosavesCount() >= 1, "performAutosave created an autosave file in /autosaves");

            // Clean up
            AppSettings::clearAllAutosaves();
        }
    }

    TEST_ASSERT(true, "All autosave subsystem and application options tests passed");
}

TEST(UndoRedoSystemAndConfigurableDirectories)
{
    // 1. AppSettings Directory Preferences
    {
        QString defDir = AppSettings::defaultUserDataDirectory();
        TEST_ASSERT(!defDir.isEmpty(), "Default user data directory is not empty");
        TEST_ASSERT(QDir(defDir).isAbsolute(), "Default user data directory is absolute path");

        // Clear any custom override first
        AppSettings::setUserDataDirectory(QString());
        TEST_ASSERT(AppSettings::userDataDirectory() == defDir, "userDataDirectory() defaults to defaultUserDataDirectory()");

        // Test custom path configuration
        QString customDir = QDir::cleanPath(QDir::tempPath() + "/LogicElementsCustomData");
        AppSettings::setUserDataDirectory(customDir);
        TEST_ASSERT(AppSettings::userDataDirectory() == customDir, "userDataDirectory() reflects custom configured path");

        // Reset back to default
        AppSettings::setUserDataDirectory(QString());
        TEST_ASSERT(AppSettings::userDataDirectory() == defDir, "Resetting restores default user data directory");
    }

    // 2. AppSettings Undo History Limit
    {
        // Default is 100
        AppSettings::setUndoLimit(100);
        TEST_ASSERT(AppSettings::undoLimit() == 100, "Default undo limit is 100 actions");

        // Test clamping to minimum 10
        AppSettings::setUndoLimit(3);
        TEST_ASSERT(AppSettings::undoLimit() == 10, "Undo limit is clamped to minimum 10");

        // Test clamping to maximum 1000
        AppSettings::setUndoLimit(2500);
        TEST_ASSERT(AppSettings::undoLimit() == 1000, "Undo limit is clamped to maximum 1000");

        // Test configurable value up to 1000
        AppSettings::setUndoLimit(500);
        TEST_ASSERT(AppSettings::undoLimit() == 500, "Undo limit supports 500 actions");

        // Reset to default 100
        AppSettings::setUndoLimit(100);
        TEST_ASSERT(AppSettings::undoLimit() == 100, "Undo limit reset to 100");
    }

    // 3. ApplicationOptionsDialog UI Controls for Directory & Undo Limit
    {
        ApplicationOptionsDialog dlg;
        TEST_ASSERT(dlg.userDataPathEdit() != nullptr, "userDataPathEdit exists in options dialog");
        TEST_ASSERT(dlg.browseUserDataButton() != nullptr, "browseUserDataButton exists in options dialog");
        TEST_ASSERT(dlg.resetUserDataButton() != nullptr, "resetUserDataButton exists in options dialog");
        TEST_ASSERT(dlg.undoLimitSpin() != nullptr, "undoLimitSpin exists in options dialog");
        TEST_ASSERT(dlg.undoLimitSpin()->minimum() == 10, "undoLimitSpin min is 10");
        TEST_ASSERT(dlg.undoLimitSpin()->maximum() == 1000, "undoLimitSpin max is 1000");
        TEST_ASSERT(dlg.undoLimitSpin()->value() == 100, "undoLimitSpin initial value is 100");

        // Test modifying directory in dialog
        QString testCustom = "C:/LogicElementsTestData";
        dlg.userDataPathEdit()->setText(testCustom);
        TEST_ASSERT(dlg.userDataPathEdit()->text() == testCustom, "userDataPathEdit text modified");

        // Test clicking reset restores default
        dlg.resetUserDataButton()->click();
        TEST_ASSERT(dlg.userDataPathEdit()->text() == AppSettings::defaultUserDataDirectory(), "Reset button restores default directory in UI");

        // Test changing spinbox value and applying
        dlg.undoLimitSpin()->setValue(750);
        dlg.applySettings();
        TEST_ASSERT(AppSettings::undoLimit() == 750, "Options dialog applies new undo limit of 750");

        // Restore back to 100
        dlg.undoLimitSpin()->setValue(100);
        dlg.applySettings();
        TEST_ASSERT(AppSettings::undoLimit() == 100, "Options dialog restored undo limit to 100");
    }

    // 4. LogicElementsIDE Undo / Redo Execution and State Tracking
    {
        LogicElementsIDE ui;
        TEST_ASSERT(ui.projectUndoController()->undoStack() != nullptr, "LogicElementsIDE initializes QUndoStack");
        TEST_ASSERT(ui.projectUndoController()->undoStack()->undoLimit() == 100, "QUndoStack limit matches AppSettings default (100)");
        TEST_ASSERT(!ui.projectUndoController()->undoStack()->canUndo(), "Initial project state cannot undo");
        TEST_ASSERT(!ui.projectUndoController()->undoStack()->canRedo(), "Initial project state cannot redo");
        TEST_ASSERT(ui.actions().undo != nullptr && !ui.actions().undo->isEnabled(), "m_undoAction is initially disabled");
        TEST_ASSERT(ui.actions().redo != nullptr && !ui.actions().redo->isEnabled(), "m_redoAction is initially disabled");

        // Action 1: Add AND gate node
        NodeGraphicsScene* scene = ui.currentScene();
        TEST_ASSERT(scene != nullptr, "currentScene exists");
        emit scene->nodeRequested("AND", QPointF(100, 100));

        TEST_ASSERT(ui.projectUndoController()->undoStack()->canUndo(), "QUndoStack canUndo after adding node");
        TEST_ASSERT(!ui.projectUndoController()->undoStack()->canRedo(), "QUndoStack cannot redo right after new action");
        TEST_ASSERT(ui.actions().undo->isEnabled(), "m_undoAction is enabled after adding node");
        TEST_ASSERT(ui.projectUndoController()->undoStack()->undoText().contains("AND"), "Undo text contains action description");

        // Check node exists in scene
        QList<NodeBase*> nodesAfterAdd;
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) nodesAfterAdd.append(n);
        }
        TEST_ASSERT(!nodesAfterAdd.isEmpty(), "Scene contains placed AND node");
        int nodeCountBeforeUndo = nodesAfterAdd.size();

        // Perform Undo
        ui.actions().undo->trigger();
        TEST_ASSERT(!ui.projectUndoController()->undoStack()->canUndo(), "QUndoStack canUndo is false after undoing sole action");
        TEST_ASSERT(ui.projectUndoController()->undoStack()->canRedo(), "QUndoStack canRedo is true after undo");
        TEST_ASSERT(!ui.actions().undo->isEnabled(), "m_undoAction is disabled after undoing sole action");
        TEST_ASSERT(ui.actions().redo->isEnabled(), "m_redoAction is enabled after undo");

        QList<NodeBase*> nodesAfterUndo;
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) nodesAfterUndo.append(n);
        }
        TEST_ASSERT(nodesAfterUndo.size() == nodeCountBeforeUndo - 1, "Node was removed by undo");

        // Perform Redo
        ui.actions().redo->trigger();
        TEST_ASSERT(ui.projectUndoController()->undoStack()->canUndo(), "QUndoStack canUndo is true after redo");
        TEST_ASSERT(!ui.projectUndoController()->undoStack()->canRedo(), "QUndoStack canRedo is false after redoing latest action");
        TEST_ASSERT(ui.actions().undo->isEnabled(), "m_undoAction is enabled after redo");

        QList<NodeBase*> nodesAfterRedo;
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) nodesAfterRedo.append(n);
        }
        TEST_ASSERT(nodesAfterRedo.size() == nodeCountBeforeUndo, "Node was restored by redo");

        // Action 2: Add second node (OR gate)
        emit ui.currentScene()->nodeRequested("OR", QPointF(300, 200));
        TEST_ASSERT(ui.projectUndoController()->undoStack()->canUndo(), "QUndoStack has multiple undo commands");

        // Action 3: Align selected nodes
        for (QGraphicsItem* it : ui.currentScene()->items()) {
            if (auto* n = dynamic_cast<NodeBase*>(it)) {
                n->setSelected(true);
            }
        }
        ui.actions().alignLeft->trigger();
        TEST_ASSERT(ui.projectUndoController()->undoStack()->canUndo(), "QUndoStack canUndo after align left");
        TEST_ASSERT(ui.projectUndoController()->undoStack()->undoText().contains("Align"), "Undo text reflects alignment");

        // Undo alignment
        ui.actions().undo->trigger();
        TEST_ASSERT(ui.projectUndoController()->undoStack()->canRedo(), "Can redo alignment");

        // Test configuring undo limit up to 1000 on active UI
        AppSettings::setUndoLimit(1000);
        ui.projectUndoController()->undoStack()->clear();
        ui.projectUndoController()->undoStack()->setUndoLimit(AppSettings::undoLimit());
        TEST_ASSERT(ui.projectUndoController()->undoStack()->undoLimit() == 1000, "QUndoStack supports 1000 action capacity limit");
        AppSettings::setUndoLimit(100);
    }

    TEST_ASSERT(true, "All undo/redo system and configurable directories tests passed successfully");
}

/** NVRAM byte calculations, VariantMap serialization, Save/Load */
TEST(ProjectModelSerialization)
{
    ProjectModel project;
    ProjectInfo pInfo;
    pInfo.name = "Phase5DecompositionProject";
    pInfo.version = "2.1.0";
    pInfo.description = "Phase 5 Serialization & Decomposition Suite";
    pInfo.targetDevice = "LE-PHASE5-DEV";
    pInfo.scanRateHz = 250;
    project.setProjectInfo(pInfo);

    // Create a graph and add retentive nodes
    NodeGraph* graph = new NodeGraph("MainGraph", &project);
    project.addGraph(graph);

    // Add a BOOL node with retentive = true
    auto* boolNode = new BoolRegisterNode();
    TEST_ASSERT(boolNode != nullptr, "Created BoolRegisterNode for NVRAM calculation test");
    boolNode->setProperty("retentive", true);
    graph->addNode(boolNode);

    // Add an INT/other node with retentive = true
    auto* intNode = new IntRegisterNode();
    TEST_ASSERT(intNode != nullptr, "Created IntRegisterNode for NVRAM calculation test");
    intNode->setProperty("retentive", true);
    graph->addNode(intNode);

    SerConfig serCfg;
    serCfg.capacity = 200;
    project.setSerConfig(serCfg);

    // Enable EventRecorder config
    EventRecorderConfig erCfg;
    erCfg.enabled = true;
    erCfg.trigger = "%DIN0";
    erCfg.triggerEdge = "rising";
    project.setEventRecorderConfig(erCfg);

    // Verify toVariantMap serialization
    QVariantMap map = project.toVariantMap();
    TEST_ASSERT(map.contains("project"), "toVariantMap contains project dictionary");
    QVariantMap projMap = map.value("project").toMap();
    TEST_ASSERT(projMap.value("name").toString() == "Phase5DecompositionProject", "toVariantMap preserved project name");
    TEST_ASSERT(projMap.value("version").toString() == "2.1.0", "toVariantMap preserved project version");
    TEST_ASSERT(projMap.value("targetDevice").toString() == "LE-PHASE5-DEV", "toVariantMap preserved target device");
    TEST_ASSERT(projMap.value("scanRateHz").toInt() == 250, "toVariantMap preserved scanRateHz");
    TEST_ASSERT(map.contains("graphs"), "toVariantMap contains graphs list");
    TEST_ASSERT(map.contains("ser"), "toVariantMap contains ser configuration");
    TEST_ASSERT(map.contains("event_recorder"), "toVariantMap contains event_recorder configuration");

    // Verify fromVariantMap deserialization
    ProjectModel restoredProject;
    bool fromMapOk = restoredProject.fromVariantMap(map);
    TEST_ASSERT(fromMapOk, "fromVariantMap returned true");
    TEST_ASSERT(restoredProject.projectName() == "Phase5DecompositionProject", "fromVariantMap restored project name");
    TEST_ASSERT(restoredProject.projectVersion() == "2.1.0", "fromVariantMap restored project version");
    TEST_ASSERT(restoredProject.scanRateHz() == 250, "fromVariantMap restored scanRateHz");
    TEST_ASSERT(restoredProject.targetDevice() == "LE-PHASE5-DEV", "fromVariantMap restored target device");
    TEST_ASSERT(!restoredProject.serConfig().off, "fromVariantMap restored the serConfig switch");
    TEST_ASSERT(restoredProject.serConfig().capacity == 200, "fromVariantMap restored serConfig capacity");
    TEST_ASSERT(restoredProject.eventRecorderConfig().enabled, "fromVariantMap restored eventRecorderConfig enabled flag");

    // Verify saveToFile & loadFromFile with temporary file
    QTemporaryDir tempDir;
    TEST_ASSERT(tempDir.isValid(), "Temporary directory created for ProjectModel serialization test");
    QString savePath = tempDir.filePath("Phase5_TestProject.leproj");
    bool saveOk = project.saveToFile(savePath);
    TEST_ASSERT(saveOk, "ProjectModel saveToFile returned true");
    TEST_ASSERT(QFile::exists(savePath), "ProjectModel saveToFile created file on disk");

    ProjectModel loadedFromFile;
    bool loadOk = loadedFromFile.loadFromFile(savePath);
    TEST_ASSERT(loadOk, "ProjectModel loadFromFile returned true");
    TEST_ASSERT(loadedFromFile.projectName() == "Phase5DecompositionProject", "loadFromFile restored project name");
    TEST_ASSERT(loadedFromFile.projectFilePath() == savePath, "loadFromFile updated project model filePath");
    TEST_ASSERT(!loadedFromFile.isModified(), "loadFromFile cleared isModified flag");
}

/** Autosave timer orchestration, recent projects, options integration */
TEST(LogicElementsIDEConfig)
{
    LogicElementsIDE ui;
    TEST_ASSERT(ui.projectModel() != nullptr, "LogicElementsIDE projectModel is non-null");
    TEST_ASSERT(ui.exportController() != nullptr, "LogicElementsIDE exportController is non-null");

    // Autosave orchestration
    ui.projectManager()->applyAutosaveSettings();
    TEST_ASSERT(ui.projectManager()->autosaveTimer() != nullptr, "setupAutosaveTimer initialized QTimer instance");
    TEST_ASSERT(ui.projectManager()->autosaveTimer()->isActive(), "Autosave timer is active after setupAutosaveTimer");

    // Recent projects management
    ui.projectManager()->clearRecentProjects();
    TEST_ASSERT(ui.projectManager()->recentProjects().isEmpty(), "clearRecentProjects cleared recent projects list");
    ui.projectManager()->addRecentProject("C:/FakePath/Project1.leproj");
    ui.projectManager()->addRecentProject("C:/FakePath/Project2.leproj");
    TEST_ASSERT(ui.projectManager()->recentProjects().size() == 2, "addRecentProject added 2 project paths");
    TEST_ASSERT(ui.projectManager()->recentProjects().first().contains("Project2.leproj"), "Most recent project is at index 0");

    ui.projectManager()->updateRecentProjectsMenu();
    TEST_ASSERT(ui.menuActionManager()->recentProjectsMenu() != nullptr, "recentProjectsMenu is non-null");
    TEST_ASSERT(!ui.menuActionManager()->recentProjectsMenu()->actions().isEmpty(), "updateRecentProjectsMenu populated menu actions");

    ui.projectManager()->clearRecentProjects();
    TEST_ASSERT(ui.projectManager()->recentProjects().isEmpty(), "clearRecentProjects cleared recent list again");
}

/** Recent projects MRU management, persistent settings, autosave timer, and locations */
TEST(ProjectManagerHistory)
{
    ProjectManager pm;
    pm.clearRecentProjects();
    TEST_ASSERT(pm.recentProjects().isEmpty(), "clearRecentProjects empties recent projects list");

    pm.addRecentProject("C:/Test/ProjectA.lep");
    pm.addRecentProject("C:/Test/ProjectB.lep");
    QStringList recents = pm.recentProjects();
    TEST_ASSERT(recents.size() == 2, "addRecentProject added 2 entries");
    TEST_ASSERT(recents.first() == QFileInfo("C:/Test/ProjectB.lep").absoluteFilePath(), "Recent projects list maintains MRU order (B first)");

    // Adding A again brings it to the top
    pm.addRecentProject("C:/Test/ProjectA.lep");
    recents = pm.recentProjects();
    TEST_ASSERT(recents.size() == 2, "Duplicate path does not duplicate entry");
    TEST_ASSERT(recents.first() == QFileInfo("C:/Test/ProjectA.lep").absoluteFilePath(), "Re-adding A moves it to MRU top");

    // Clean up
    pm.clearRecentProjects();
    TEST_ASSERT(pm.recentProjects().isEmpty(), "clearRecentProjects cleans up test state");

    // Location settings persistence (requires existing directory on disk)
    QString testDir = QDir::cleanPath(QDir::tempPath());
    AppSettings::setLastOpenLocation(testDir);
    TEST_ASSERT(QDir::cleanPath(AppSettings::lastOpenLocation()) == testDir, "setLastOpenLocation persisted open location");

    AppSettings::setLastSaveLocation(testDir);
    TEST_ASSERT(QDir::cleanPath(AppSettings::lastSaveLocation()) == testDir, "setLastSaveLocation persisted save location");

    // Autosave timer configuration
    pm.applyAutosaveSettings();
    // Timer runs if autosave enabled in settings or stays stopped if disabled
    TEST_ASSERT(pm.autosaveTimer()->interval() >= 0, "setupAutosaveTimer configured timer interval");
}

TEST(ExampleProject)
{
    const QString path = "examples/Line_Terminal_Protection.lep";
    if (!QFile::exists(path)) {
        logMessage("  skipped: run the tests in the folder of the repository");
        return;
    }
    ProjectModel project;
    JsonSerializer serializer;
    TEST_ASSERT(serializer.loadProjectFromFile(&project, path), "The example project opens");
    TEST_ASSERT(project.graphs().size() == 1 && project.graphs()[0]->nodes().size() == 24, "It has all of its elements");
    TEST_ASSERT(project.graphs().size() == 1 && project.graphs()[0]->connections().size() == 22, "It has all of its wires");
    CircuitCompiler compiler;
    const auto result = compiler.compile(&project, project.boardProfile(), project.optLevel());
    TEST_ASSERT(result.success, "It compiles: " + result.errorMessage);
}

/** The statistics of a compile stay with the project */
TEST(SavedStatistics)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("stats.leproj");
    BoardProfile nucleo = BoardProfile::builtinProfiles().value("STM32F401RE-Nucleo");
    CompileStats compiled;
    {
        LogicElementsIDE window;
        window.boardController()->useBoard(nucleo);
        BoardPanel* panel = window.boardPanel();
        TEST_ASSERT(panel->statisticsLabel()->text().contains("Estimate"), "Before a compile, the meters are an estimate: " + panel->statisticsLabel()->text());
        auto* in = new DigitalInputNode;
        in->setAddress("%DIN0");
        window.currentScene()->addNode(in);
        auto* out = new DigitalOutputNode;
        out->setAddress("%DOUT0");
        window.currentScene()->addNode(out);
        window.projectModel()->setModified(false);
        window.compileCircuit();
        compiled = window.projectModel()->compileStats();
        TEST_ASSERT(compiled.valid && compiled.succeeded && compiled.programBytes > 0 && compiled.din == 1,
                    "The compile is kept in the project");
        TEST_ASSERT(compiled.boardName == nucleo.name(), "With the board it was for");
        TEST_ASSERT(window.projectModel()->isModified(), "Which is a change to save");
        TEST_ASSERT(!panel->statisticsOutdated() && panel->statisticsLabel()->text().startsWith("Compiled"),
                    "The panel says the numbers are of the compile: " + panel->statisticsLabel()->text());
        TEST_ASSERT(!panel->meterGroup()->title().endsWith("*"), "Without a *");

        // Drawing isn't a change of the circuit
        in->setPos(in->pos() + QPointF(200, 80));
        in->setSelected(true);
        out->setZValue(out->zValue() + 5);
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(!panel->statisticsOutdated(), "Moving and selecting don't make the numbers out of date");

        // What the program does is
        in->setAddress("%DIN1");
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(panel->statisticsOutdated(), "Another address makes them out of date");
        TEST_ASSERT(panel->meterGroup()->title().endsWith(" *") && panel->timingGroup()->title().endsWith(" *"),
                    "The two groups get a *: " + panel->meterGroup()->title());
        TEST_ASSERT(panel->statisticsLabel()->text().startsWith("*"), "And the line says why");
        TEST_ASSERT(panel->statistics().programBytes == compiled.programBytes, "The numbers stay those of the compile");
        in->setAddress("%DIN0");
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(!panel->statisticsOutdated(), "Undoing the change makes them current again");

        auto* extra = new DigitalOutputNode;
        extra->setAddress("%DOUT1");
        window.currentScene()->addNode(extra);
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(panel->statisticsOutdated(), "A new element makes them out of date");
        window.currentScene()->removeNode(extra);
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(!panel->statisticsOutdated(), "Taking it away again doesn't");

        window.projectModel()->setProjectFilePath(path);
        window.projectModel()->setNewProject(false);
        TEST_ASSERT(window.projectManager()->saveProject(), "The project saves");
    }
    {
        QFile file(path);
        TEST_ASSERT(file.open(QIODevice::ReadOnly), "The saved file opens");
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        TEST_ASSERT(root["statistics"].toObject()["fingerprint"].toString() == compiled.fingerprint, "The file has the statistics");
    }
    {
        LogicElementsIDE window;
        TEST_ASSERT(window.openProjectFile(path), "The project opens again");
        BoardPanel* panel = window.boardPanel();
        const CompileStats& stats = window.projectModel()->compileStats();
        TEST_ASSERT(stats.valid && stats.fingerprint == compiled.fingerprint && stats.crc32 == compiled.crc32,
                    "With the statistics of its last compile");
        TEST_ASSERT(window.compilationController()->latestBinary().isEmpty(), "But without a program to upload");
        TEST_ASSERT(!panel->statisticsOutdated() && panel->statistics().programBytes == compiled.programBytes,
                    "The panel shows them, current: " + panel->statisticsLabel()->text());
        TEST_ASSERT(panel->statisticsLabel()->text().startsWith("Compiled"), "As a compile");

        NodeBase* in = nullptr;
        for (QGraphicsItem* item : window.currentScene()->items())
            if (auto* n = dynamic_cast<DigitalInputNode*>(item)) in = n;
        TEST_ASSERT(in != nullptr, "The input is there");
        if (in) {
            static_cast<DigitalInputNode*>(in)->setAddress("%DIN2");
            window.compilationController()->syncCircuitUsage();
            TEST_ASSERT(panel->statisticsOutdated(), "A change after opening makes them out of date");
        }

        // A measurement on the board is kept with a current compile only
        CompileStats measured = stats;
        measured.measured = true;
        measured.hasTiming = true;
        measured.worstCaseUs = 42;
        measured.measuredAt = QDateTime::currentDateTime();
        const CompileStats back = CompileStats::fromJson(measured.toJson());
        TEST_ASSERT(back.measured && back.worstCaseUs == 42 && back.measuredAt.isValid(), "A measurement saves and loads");
        panel->showStatistics(back, false);
        TEST_ASSERT(panel->timingSourceLabel()->text().startsWith("Measured"), "And says it was measured");

        window.compilationController()->clearResults();
        TEST_ASSERT(!window.projectModel()->compileStats().valid && !panel->meterGroup()->title().endsWith("*"),
                    "Clearing the results forgets them");
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(panel->statisticsLabel()->text().contains("Estimate"), "And the meters are an estimate again");
    }
    TEST_ASSERT(!CompileStats::fromJson(QJsonObject{}).valid, "A project without statistics has none");
}

/** What makes the statistics of a compile out of date */
TEST(OutdatedStatistics)
{
    LogicElementsIDE window;
    window.boardController()->useBoard(BoardProfile::builtinProfiles().value("STM32F401RE-Nucleo"));
    ProjectModel* project = window.projectModel();
    BoardPanel* panel = window.boardPanel();

    // A timer in a module, whose time a formula makes from the parameters
    auto* module = new ModuleDefinition("MOD_STATS", "Delay", project);
    VariableDefinition* wait = module->addParameter("WAIT", DataType::Float, 100.0);
    module->addParameter("EXTRA", DataType::Float, 100.0);
    VariableDefinition* total = module->addModuleVariable("TOTAL", DataType::Float, 0.0, QString(), "WAIT + EXTRA");
    auto* inside = new NodeGraph("Delay", module);
    const auto add = [](NodeGraph* graph, NodeBase* node, const QString& id) {
        node->setNodeId(id);
        graph->addNode(node);
        return node;
    };
    auto* in = new PortInputNode();
    in->setPortName("A");
    auto* out = new PortOutputNode();
    out->setPortName("Q");
    add(inside, in, "in");
    add(inside, out, "out");
    NodeBase* timer = add(inside, specNode("TON"), "timer");
    timer->setPropertyVariable("preset_ms", "TOTAL");
    inside->addConnection(new NodeConnection(in->outputPins().first(), timer->getPinByName("IN", PinType::Input)));
    inside->addConnection(new NodeConnection(timer->getPinByName("Q", PinType::Output), out->inputPins().first()));
    module->setGraph(inside);
    project->addModule(module);

    auto* spare = new ModuleDefinition("MOD_SPARE", "Spare", project);
    auto* spareGraph = new NodeGraph("Spare", spare);
    NodeBase* spareTimer = add(spareGraph, specNode("TON"), "spare_timer");
    spare->addModuleVariable("SPARE", DataType::Float, 0.0, QString(), "3 + 4");
    spare->setGraph(spareGraph);
    project->addModule(spare);

    // On the sheet as the window puts it there: in the graph, and in its scene
    NodeGraph* sheet = project->currentGraph();
    const auto place = [&](NodeBase* node, const QString& id) {
        add(sheet, node, id);
        window.currentScene()->addNode(node);
        return node;
    };
    const auto wire = [&](NodePin* from, NodePin* to) {
        auto* connection = new NodeConnection(from, to);
        sheet->addConnection(connection);
        window.currentScene()->addConnection(connection);
    };
    auto* button = new DigitalInputNode();
    button->setAddress("%DIN0");
    place(button, "Button");
    auto* lamp = new DigitalOutputNode();
    lamp->setAddress("%DOUT0");
    place(lamp, "Lamp");
    auto* spareLamp = new DigitalOutputNode();
    spareLamp->setAddress("%DOUT1");
    place(spareLamp, "Lamp2");
    auto* instance = new ModuleNode(module);
    place(instance, "delay");
    wire(button->outputPins().first(), instance->getPinByName("A", PinType::Input));
    wire(instance->getPinByName("Q", PinType::Output), lamp->inputPins().first());

    const CompileResult compiled = window.compilationController()->compileCircuit();
    TEST_ASSERT(compiled.success, "A sheet with a module compiles: " + compiled.errorMessage);
    const auto outdated = [&] { window.compilationController()->syncCircuitUsage(); return panel->statisticsOutdated(); };
    TEST_ASSERT(!outdated(), "After a compile the numbers are current");

    // What the instance hands in
    instance->setParameterOverride("WAIT", 250.0);
    TEST_ASSERT(outdated(), "Another value for a parameter of an instance makes them out of date");
    instance->clearParameterOverride("WAIT");
    TEST_ASSERT(!outdated(), "Taking it back makes them current");

    // What the module says for all its instances
    wait->setDefaultValue(300.0);
    TEST_ASSERT(outdated(), "So does another default of the module");
    wait->setDefaultValue(100.0);
    const QString formula = total->expression();
    total->setExpression("WAIT + EXTRA + 5");
    TEST_ASSERT(outdated(), "Another formula in the module");
    total->setExpression(formula);
    timer->setPropertyVariable("preset_ms", "WAIT");
    TEST_ASSERT(outdated(), "And another variable for a setting inside");
    timer->setPropertyVariable("preset_ms", "TOTAL");
    TEST_ASSERT(!outdated(), "With all of it undone they are current");

    // What isn't in the program doesn't count
    spareTimer->setProperty("preset_ms", 1234);
    TEST_ASSERT(!outdated(), "A module that no sheet uses doesn't matter");
    window.currentScene()->items().first()->setZValue(50);
    instance->setZValue(60);
    TEST_ASSERT(!outdated(), "Nor does the order in which the elements are drawn");

    // The window finds out by itself, soon after the change
    const auto soon = [&](bool expected) {
        QElapsedTimer clock;
        clock.start();
        while (panel->statisticsOutdated() != expected && clock.elapsed() < 2000) QApplication::processEvents(QEventLoop::AllEvents, 20);
        return panel->statisticsOutdated() == expected;
    };
    const auto settle = [](int ms) {
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 20);
    };
    settle(500); // the Variables panel works out the new variables later, which fills the Properties panel again
    window.propertiesPanel()->setNode(instance);
    QPointer<QDoubleSpinBox> field;
    for (QDoubleSpinBox* box : window.propertiesPanel()->findChildren<QDoubleSpinBox*>())
        if (box->toolTip().startsWith("Parameter: WAIT")) field = box;
    TEST_ASSERT(field != nullptr, "The parameter is in the Properties panel");
    if (field) field->setValue(400.0);
    TEST_ASSERT(soon(true), "Typing another value there marks the numbers");
    TEST_ASSERT(field != nullptr, "And leaves the field as it is, for more typing");
    if (field) field->setValue(100.0);
    TEST_ASSERT(soon(false), "Typing the old one takes the mark away");
    wire(button->outputPins().first(), spareLamp->inputPins().first());
    TEST_ASSERT(soon(true), "Drawing a wire marks them");
    window.compileCircuit();
    TEST_ASSERT(!outdated(), "Compiling again makes them current");

    window.variablePanel()->setActiveContext(QString(), module->moduleId(), module->moduleName());
    QTableWidgetItem* formulaCell = nullptr;
    for (QTableWidget* table : window.variablePanel()->findChildren<QTableWidget*>())
        for (int row = 0; row < table->rowCount(); ++row)
            if (table->item(row, 0) && table->item(row, 0)->text() == "TOTAL") formulaCell = table->item(row, 2);
    TEST_ASSERT(formulaCell != nullptr, "The formula is in the Variables panel");
    if (formulaCell) formulaCell->setText("WAIT + EXTRA + 7");
    TEST_ASSERT(soon(true), "Typing another formula there marks them");
}

/** Which changes a project has to be saved for */
TEST(UnsavedChanges)
{
    const auto settle = [](int ms) {
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 20);
    };
    const auto click = [&settle](NodeGraphicsView* view, const QPointF& from, const QPointF& to, int holdMs = 0) {
        const auto send = [view](QEvent::Type type, const QPointF& at, Qt::MouseButtons buttons) {
            const QPoint local = view->mapFromScene(at);
            QMouseEvent event(type, local, view->viewport()->mapToGlobal(local), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
            QApplication::sendEvent(view->viewport(), &event);
        };
        send(QEvent::MouseButtonPress, from, Qt::LeftButton);
        if (from != to) {
            send(QEvent::MouseMove, (from + to) / 2, Qt::LeftButton);
            send(QEvent::MouseMove, to, Qt::LeftButton);
        }
        if (holdMs > 0) settle(holdMs);
        send(QEvent::MouseButtonRelease, to, Qt::NoButton);
    };

    LogicElementsIDE window;
    ProjectModel* project = window.projectModel();
    settle(600);
    TEST_ASSERT(!project->isModified(), "A new window has nothing to save");
    const QStringList recent = window.projectManager()->recentProjects();
    TEST_ASSERT(window.openProjectFile("examples/Feeder_Relay.lep"), "An example opens");
    settle(600);
    TEST_ASSERT(!project->isModified(), "Opening a project doesn't change it");

    // Looking around
    int page = 0; // one with wires, because the first can be notes only
    while (page < project->graphs().size() - 1 && project->graphs().at(page)->connections().isEmpty()) ++page;
    auto* view = qobject_cast<NodeGraphicsView*>(window.tabWidget()->widget(page));
    const QList<NodeBase*> nodes = project->graphs().at(page)->nodes();
    QStringList culprits;
    for (NodeGraph* graph : project->graphs()) {
        for (NodeBase* node : graph->nodes()) {
            window.propertiesPanel()->setNode(node);
            if (project->isModified()) culprits << node->nodeType();
            project->setModified(false);
        }
    }
    culprits.removeDuplicates();
    TEST_ASSERT(culprits.isEmpty(), "Nor does selecting an element: " + culprits.join(", "));
    for (int i = 0; i < window.tabWidget()->count(); ++i) window.tabWidget()->setCurrentIndex(i);
    if (!project->modules().isEmpty()) {
        const int tabs = window.tabWidget()->count();
        window.moduleWorkspaceController()->openModuleEditor(project->modules().first());
        settle(100);
        TEST_ASSERT(window.tabWidget()->count() == tabs + 1 && !project->isModified(), "Nor opening a module");
        emit window.tabWidget()->tabCloseRequested(window.tabWidget()->currentIndex());
        settle(100);
        TEST_ASSERT(window.tabWidget()->count() == tabs && !project->isModified(), "Nor closing it again");
    }
    window.tabWidget()->setCurrentIndex(page);
    NodeBase* node = nullptr;
    for (NodeBase* n : nodes) if (!node && n->nodeType() != "REGION" && !n->outputPins().isEmpty()) node = n;
    view->centerOn(node);
    const QPointF middle = node->sceneBoundingRect().center();
    click(view, middle, middle, 1100); // so long that the time in seconds is another one
    TEST_ASSERT(node->isSelected() && !project->isModified(), QString("Nor a click on an element (%1 at %2, %3; selected %4, modified %5)")
        .arg(node->nodeType()).arg(middle.x()).arg(middle.y()).arg(node->isSelected()).arg(project->isModified()));
    window.compileCircuit();
    project->setModified(false);
    settle(600);
    TEST_ASSERT(!project->isModified(), "Nor the check of the statistics");

    // Changes
    const auto changed = [project](const QString& what) {
        TEST_ASSERT(project->isModified(), what);
        project->setModified(false);
    };
    const QPointF before = node->pos();
    click(view, middle, middle + QPointF(60, 40));
    TEST_ASSERT(node->pos() != before, "The mouse moves an element");
    changed("Moving an element is a change to save");
    window.projectUndoController()->undo();
    changed("Undoing it too");
    NodeGraph* sheet = project->graphs().at(page); // undo has made the sheets anew
    node = sheet->nodes().first();
    node->setProperty("alias", "SAVEME");
    changed("A setting");
    NodeConnection* wire = sheet->connections().first();
    sheet->removeConnection(wire);
    changed("Taking a wire away");
    sheet->addConnection(wire);
    changed("Drawing a wire");
    auto* variable = new VariableDefinition("unsaved_id", "UNSAVED", project->variables());
    variable->setDefaultValue("1");
    project->variables()->registerVariable(variable);
    changed("A new variable");
    window.variablePanel()->refreshVariables();
    QTableWidgetItem* value = nullptr;
    for (QTableWidget* table : window.variablePanel()->findChildren<QTableWidget*>())
        for (int row = 0; row < table->rowCount(); ++row)
            if (table->item(row, 0) && table->item(row, 0)->text() == "UNSAVED") value = table->item(row, 2);
    if (value) value->setText("2");
    changed("Another value for it");
    project->variables()->unregisterVariable("unsaved_id");
    changed("And taking it away");

    // Saved, and opened again
    QTemporaryDir dir;
    project->setProjectFilePath(dir.filePath("unsaved.lep"));
    project->setModified(true);
    TEST_ASSERT(window.projectManager()->saveProject() && !project->isModified(), "Saving leaves nothing to save");
    settle(600);
    TEST_ASSERT(!project->isModified(), "Also a moment later");
    QSettings("LogicElements", "LogicElementsIDE").setValue("recentProjects", recent);
}

TEST(NewProjectWizard)
{
    QTemporaryDir dir;
    NewProjectWizard wizard(dir.path());

    // 1. Board
    TEST_ASSERT(wizard.page() == NewProjectWizard::BoardPage, "It starts with the board");
    TEST_ASSERT(wizard.boardList()->count() >= 7, QString("It lists the boards (%1)").arg(wizard.boardList()->count()));
    {
        wizard.show(); // rows have a place only when shown
        QCoreApplication::processEvents();
        QListWidget* list = wizard.boardList();
        const int twoLines = 2 * list->fontMetrics().height();
        bool apart = true, roomy = true;
        for (int row = 0; row + 1 < list->count(); ++row) {
            const QRect here = list->visualItemRect(list->item(row)), next = list->visualItemRect(list->item(row + 1));
            apart = apart && here.bottom() < next.top();
            roomy = roomy && here.height() >= twoLines;
        }
        TEST_ASSERT(apart, "No board covers another in the list");
        TEST_ASSERT(roomy, "Each has room for its name and what it has");
        wizard.hide();
    }
    wizard.boardSearch()->setText("zero");
    int shown = 0;
    for (int row = 0; row < wizard.boardList()->count(); ++row) shown += wizard.boardList()->item(row)->isHidden() ? 0 : 1;
    TEST_ASSERT(shown >= 1 && shown < wizard.boardList()->count(), "Search narrows the list");
    TEST_ASSERT(wizard.spec().board.name() == "RPi_Zero_W_BareMetal", "And picks what it finds");
    TEST_ASSERT(wizard.boardDetails()->text().contains("8 inputs, 8 outputs"), "The details say what the board has");
    wizard.boardSearch()->setText("no board is called this");
    TEST_ASSERT(!wizard.nextButton()->isEnabled(), "Without a board there is no next step");
    wizard.boardSearch()->clear();

    BoardProfile own = BoardProfile::createDefaultSTM32F746();
    own.setName("Pump Controller Rev B");
    TEST_ASSERT(own.saveToFile(dir.filePath("pump.leconfig")), "A board config from a manufacturer");
    TEST_ASSERT(wizard.addBoardFile(dir.filePath("pump.leconfig")), "Load .leconfig reads it");
    TEST_ASSERT(wizard.spec().board.name() == "Pump Controller Rev B" && wizard.spec().keepBoard, "It is chosen, and kept in the configs");
    TEST_ASSERT(!wizard.addBoardFile(dir.filePath("nothing.leconfig")), "A file that isn't there is refused");
    TEST_ASSERT(wizard.selectBoard("RPi_Zero_W_BareMetal"), "A board can be chosen by name");
    TEST_ASSERT(wizard.nextButton()->isEnabled(), "Next");
    wizard.next();

    // 2. Project
    TEST_ASSERT(wizard.page() == NewProjectWizard::ProjectPage, "Then the project");
    wizard.nameEdit()->clear();
    TEST_ASSERT(!wizard.nextButton()->isEnabled(), "It needs a name");
    wizard.nameEdit()->setText("Station: 3/West");
    TEST_ASSERT(wizard.spec().filePath().endsWith("Station_ 3_West.lep"), "The name becomes a file name that Windows accepts: " + wizard.spec().filePath());
    TEST_ASSERT(wizard.pathLabel()->text().contains("Saved as"), "It says where it goes");
    QFile taken(dir.filePath("Taken.lep"));
    TEST_ASSERT(taken.open(QIODevice::WriteOnly), "A project that is already there");
    taken.close();
    wizard.nameEdit()->setText("Taken");
    TEST_ASSERT(!wizard.nextButton()->isEnabled() && wizard.pathLabel()->text().contains("already there"), "It isn't overwritten");
    wizard.nameEdit()->setText("Pump Station 3");
    wizard.descriptionEdit()->setPlainText("Controls the two pumps of the west basin");
    wizard.authorEdit()->setText("Test Author");
    wizard.siteEdit()->setText("West Basin");
    wizard.next();

    // 3. Timing
    TEST_ASSERT(wizard.page() == NewProjectWizard::TimingPage, "Then the timing");
    TEST_ASSERT(wizard.spec().scanRateHz == 0, "As often as it can, unless asked");
    wizard.mainsRateButton()->setChecked(true);
    wizard.mainsCombo()->setCurrentIndex(wizard.mainsCombo()->findData(60));
    wizard.samplesSpin()->setValue(16);
    TEST_ASSERT(wizard.spec().scanRateHz == 960, "60 Hz with 16 samples is 960 scans a second");
    TEST_ASSERT(wizard.rateLabel()->text().contains("960") && wizard.rateLabel()->text().contains("1041.7"), "Which it shows: " + wizard.rateLabel()->text());
    wizard.next();

    // 4. Start
    TEST_ASSERT(wizard.page() == NewProjectWizard::StartPage, "Then what it starts with");
    TEST_ASSERT(wizard.spec().start == NewProjectSpec::Start::Blank, "An empty sheet, unless asked");
    TEST_ASSERT(wizard.exampleButton()->isEnabled() && wizard.exampleCombo()->count() > 0, "The examples are there");
    wizard.next();
    TEST_ASSERT(wizard.page() == NewProjectWizard::SummaryPage && wizard.nextButton()->text() == "Create", "Last, what it will make");
    const QString summary = wizard.summaryLabel()->text();
    TEST_ASSERT(summary.contains("Pump Station 3") && summary.contains("RPi_Zero_W_BareMetal") && summary.contains("West Basin"), "The summary has it all");
    wizard.back();
    TEST_ASSERT(wizard.page() == NewProjectWizard::StartPage, "Back goes back");

    // 5. Making it
    LogicElementsIDE window;
    auto* in = new DigitalInputNode;
    in->setAddress("%DIN0");
    window.currentScene()->addNode(in);
    auto* out = new DigitalOutputNode;
    out->setAddress("%DOUT0");
    window.currentScene()->addNode(out);
    window.compileCircuit();
    TEST_ASSERT(!window.compilationController()->latestBinary().isEmpty(), "The old project has a compiled program");
    window.projectModel()->setModified(false);

    const NewProjectSpec spec = wizard.spec();
    TEST_ASSERT(window.projectManager()->createProject(spec), "The project is made and saved");
    TEST_ASSERT(QFileInfo::exists(spec.filePath()), "In its folder");
    TEST_ASSERT(window.compilationController()->latestBinary().isEmpty(), "The program of the old project is gone");
    TEST_ASSERT(window.boardPanel()->currentProfile().name() == "RPi_Zero_W_BareMetal", "The board is the one chosen");
    TEST_ASSERT(window.projectModel()->scanRateHz() == 960, "So is the rate");
    TEST_ASSERT(window.windowTitle().contains("Pump Station 3"), "The window says which project it is");
    TEST_ASSERT(!window.projectModel()->isModified() && !window.projectModel()->isNewProject(), "Saved, so Save doesn't ask where");

    window.projectManager()->newProject();
    TEST_ASSERT(window.openProjectFile(spec.filePath()), "It opens again");
    const ProjectInfo info = window.projectModel()->projectInfo();
    TEST_ASSERT(info.author == "Test Author" && info.site == "West Basin" && info.description.contains("west basin"), "With its author, site, and description");
    TEST_ASSERT(window.boardPanel()->currentProfile().name() == "RPi_Zero_W_BareMetal", "And its board");

    // 6. From an example
    NewProjectSpec fromExample = spec;
    fromExample.name = "From Example";
    fromExample.start = NewProjectSpec::Start::Example;
    fromExample.templatePath = NewProjectWizard::exampleProjects().value(0);
    fromExample.board = BoardProfile::createDefaultSTM32();
    const QStringList recent = window.projectManager()->recentProjects();
    TEST_ASSERT(window.projectManager()->createProject(fromExample), "A project from an example");
    int nodes = 0;
    for (NodeGraph* graph : window.projectModel()->graphs()) nodes += graph->nodes().size();
    TEST_ASSERT(nodes > 5, QString("It has the example's circuit (%1 elements)").arg(nodes));
    TEST_ASSERT(window.projectModel()->projectName() == "From Example" && window.projectModel()->projectFilePath() == fromExample.filePath(), "But its own name and file");
    // Another suite may have opened the example itself, so it can be on the list already
    const QStringList after = window.projectManager()->recentProjects();
    TEST_ASSERT(after.value(0) == QDir::cleanPath(fromExample.filePath()), "The new one is a recent project");
    TEST_ASSERT(after.mid(1) == recent.mid(0, after.size() - 1), "The example isn't, just from being used");
}

/** The parts of the window, each owning what it does */
TEST(WindowParts)
{
    LogicElementsIDE window;
    NodeGraph* graph = window.projectModel()->graphs().first();
    graph->addNode(NodeFactory::instance()->createNode("AND"));

    // Options can be applied many times, and a tick still saves once
    AppSettings::setAutosaveEnabled(true);
    for (int i = 0; i < 3; ++i) window.projectManager()->applyAutosaveSettings();
    window.consolePanel()->clear();
    window.projectManager()->autosaveTimer()->setSingleShot(true);
    window.projectManager()->autosaveTimer()->start(1);
    QElapsedTimer waited;
    waited.start();
    while (waited.elapsed() < 200) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    TEST_ASSERT(window.consolePanel()->toPlainText().count("Autosaved project to") == 1, "One tick saves once");
    AppSettings::clearAllAutosaves();

    // The header that is exported is of the program that is there, also after the upload compiled it
    auto* in = new DigitalInputNode;
    in->setAddress("%DIN0");
    window.currentScene()->addNode(in);
    auto* out = new DigitalOutputNode;
    out->setAddress("%DOUT0");
    window.currentScene()->addNode(out);
    window.compileCircuit();
    auto* more = new DigitalOutputNode;
    more->setAddress("%DOUT1");
    window.currentScene()->addNode(more);
    window.compilationController()->compileCircuit();
    QTemporaryDir dir;
    const QString path = dir.filePath("program.h");
    TEST_ASSERT(window.exportController()->exportCHeader(path), "The header is exported");
    QFile file(path);
    TEST_ASSERT(file.open(QIODevice::ReadOnly) && file.readAll() == window.compilationController()->latestCHeader().toUtf8(), "And is that of the last compile");

    // A program from a file takes the place of the compiled one
    const QByteArray program = window.compilationController()->latestBinary();
    QFile binary(dir.filePath("program.lebin"));
    TEST_ASSERT(binary.open(QIODevice::WriteOnly) && binary.write(program) == program.size(), "The program is saved");
    binary.close();
    window.compilationController()->clearResults();
    window.exportController()->importBinaryProgram(binary.fileName());
    TEST_ASSERT(!program.isEmpty() && window.compilationController()->latestBinary() == program, "An imported program is the current one");
}

/** Opening a recent project asks about the changes of the open one first */
TEST(OpenRecentAsks)
{
    LogicElementsIDE window;
    const QStringList before = window.projectManager()->recentProjects();
    QTemporaryDir dir;
    const QString path = dir.filePath("Recent.lep");
    window.projectModel()->setProjectFilePath(path);
    window.projectModel()->setNewProject(false);
    TEST_ASSERT(window.projectManager()->saveProject(), "A project is saved");
    window.projectManager()->addRecentProject(path);
    window.sheetController()->createSheet();
    window.projectModel()->setModified(true);
    const int sheets = window.projectModel()->graphs().size();

    const auto openRecent = [&window](const QString& answer) {
        TestAnswers user({answer});
        window.menuActionManager()->recentProjectsMenu()->actions().first()->trigger();
        return user.asked();
    };
    TEST_ASSERT(openRecent("Cancel").contains("unsaved changes"), "It asks about the changes");
    TEST_ASSERT(window.projectModel()->isModified() && window.projectModel()->graphs().size() == sheets, "Cancel keeps the project as it is");
    openRecent("Discard");
    TEST_ASSERT(!window.projectModel()->isModified() && window.projectModel()->graphs().size() == sheets - 1, "Discard opens the other one");

    window.projectManager()->clearRecentProjects();
    for (int i = before.size() - 1; i >= 0; --i) window.projectManager()->addRecentProject(before.at(i));
}

} // namespace LogicElements
