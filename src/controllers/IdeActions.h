#pragma once

class QAction;

/**
 * The actions in the menus of the main window. MenuActionManager makes them, the toolbars show some of them again,
 * and LogicElementsIDE::connectActions() says what each one does.
 */
struct IdeActions
{
    // File
    QAction* newProject = nullptr;
    QAction* openProject = nullptr;
    QAction* save = nullptr;
    QAction* saveAs = nullptr;
    QAction* saveWithoutHistory = nullptr;
    QAction* changeBoard = nullptr;
    QAction* projectSettings = nullptr;
    QAction* compare = nullptr;
    QAction* importCustomNodes = nullptr;
    QAction* exportCustomNodes = nullptr;
    QAction* exportCircuit = nullptr;
    QAction* exportHeader = nullptr;
    QAction* exportDisassembly = nullptr;
    QAction* importBinary = nullptr;
    QAction* options = nullptr;

    // Edit
    QAction* undo = nullptr;
    QAction* redo = nullptr;
    QAction* createModule = nullptr;
    QAction* exitModuleEdit = nullptr;
    QAction* alignLeft = nullptr;
    QAction* alignRight = nullptr;
    QAction* alignTop = nullptr;
    QAction* alignBottom = nullptr;
    QAction* alignCenterH = nullptr;
    QAction* alignCenterV = nullptr;
    QAction* distributeH = nullptr;
    QAction* distributeV = nullptr;
    QAction* snapSelected = nullptr;

    // View
    QAction* zoomIn = nullptr;
    QAction* zoomOut = nullptr;
    QAction* zoomFit = nullptr;
    QAction* showGrid = nullptr;
    QAction* snapToGrid = nullptr;
    QAction* gridLines = nullptr;
    QAction* gridPoints = nullptr;
    QAction* gridBoth = nullptr;
    QAction* propertiesPanel = nullptr;
    QAction* palettePanel = nullptr;
    QAction* boardPanel = nullptr;
    QAction* variablePanel = nullptr;
    QAction* historyPanel = nullptr;
    QAction* consolePanel = nullptr;
    QAction* disassemblyPanel = nullptr;
    QAction* terminalPanel = nullptr;
    QAction* resetLayout = nullptr;
    QAction* layerNormal = nullptr;
    QAction* layerSer = nullptr;
    QAction* layerEvents1 = nullptr;
    QAction* layerEvents2 = nullptr;
    QAction* layerEvents3 = nullptr;
    QAction* openSer = nullptr;
    QAction* openEvents = nullptr;

    // Microcontroller
    QAction* connectAndUpload = nullptr;
    QAction* compile = nullptr;
    QAction* upload = nullptr;
    QAction* simulate = nullptr;
    QAction* startPlc = nullptr;
    QAction* stopPlc = nullptr;
    QAction* resetPlc = nullptr;

    // Help
    QAction* userManual = nullptr;
    QAction* elementReference = nullptr;
    QAction* dspGuide = nullptr;
    QAction* modulesGuide = nullptr;
    QAction* compilerGuide = nullptr;
    QAction* platformGuide = nullptr;
    QAction* customNodesGuide = nullptr;
    QAction* boardProfilesGuide = nullptr;
    QAction* webGuide = nullptr;
    QAction* licenses = nullptr;
    QAction* about = nullptr;
};
