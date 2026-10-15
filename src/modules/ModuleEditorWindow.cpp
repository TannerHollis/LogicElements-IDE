#include "stdafx.h"
#include "ModuleEditorWindow.h"
#include "ModuleDefinition.h"
#include "ModuleManager.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodePin.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QMessageBox>
#include <QtCore/QDebug>

ModuleEditorWindow::ModuleEditorWindow(ModuleDefinition* module, QWidget* parent)
    : QMainWindow(parent)
    , m_moduleDefinition(module)
    , m_scene(nullptr)
    , m_view(nullptr)
    , m_menuBar(nullptr)
    , m_toolBar(nullptr)
    , m_statusBar(nullptr)
    , m_saveAction(nullptr)
    , m_closeAction(nullptr)
{
    if (!m_moduleDefinition) {
        qWarning() << "ModuleEditorWindow created with null module definition";
        return;
    }
    
    setupUI();
    loadModuleContent();
    
    // Connect to module changes
    connect(m_moduleDefinition, &ModuleDefinition::moduleChanged, this, &ModuleEditorWindow::onModuleChanged);
    
    // Set window title
    setWindowTitle(QString("Module Editor - %1").arg(m_moduleDefinition->moduleName()));
    
    // Apply dark theme
    applyDarkTheme();
}

ModuleEditorWindow::~ModuleEditorWindow()
{
}

void ModuleEditorWindow::setupUI()
{
    // Create central widget
    QWidget* centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);
    
    QVBoxLayout* layout = new QVBoxLayout(centralWidget);
    layout->setContentsMargins(0, 0, 0, 0);
    
    // Create graphics scene and view
    m_scene = new NodeGraphicsScene(this);
    m_view = new NodeGraphicsView(m_scene, this);
    
    layout->addWidget(m_view);
    
    // Setup UI components
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
}

void ModuleEditorWindow::setupMenuBar()
{
    m_menuBar = new QMenuBar(this);
    setMenuBar(m_menuBar);
    
    // File menu
    QMenu* fileMenu = m_menuBar->addMenu("&File");
    
    m_saveAction = fileMenu->addAction("&Save Module");
    m_saveAction->setShortcut(QKeySequence::Save);
    connect(m_saveAction, &QAction::triggered, this, &ModuleEditorWindow::onSaveModule);
    
    fileMenu->addSeparator();
    
    m_closeAction = fileMenu->addAction("&Close");
    m_closeAction->setShortcut(QKeySequence::Close);
    connect(m_closeAction, &QAction::triggered, this, &ModuleEditorWindow::onCloseModule);
}

void ModuleEditorWindow::setupToolBar()
{
    m_toolBar = addToolBar("Main Toolbar");
    m_toolBar->setObjectName("MainToolbar");
    
    m_toolBar->addAction(m_saveAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_closeAction);
}

void ModuleEditorWindow::setupStatusBar()
{
    m_statusBar = new QStatusBar(this);
    setStatusBar(m_statusBar);
    
    m_statusBar->showMessage(QString("Editing module: %1").arg(m_moduleDefinition->moduleName()));
}

void ModuleEditorWindow::loadModuleContent()
{
    if (!m_moduleDefinition || !m_scene) {
        return;
    }
    
    // Clear the scene
    m_scene->clear();
    
    // Load the internal graph
    QJsonObject internalGraph = m_moduleDefinition->internalGraph();
    QJsonArray nodesArray = internalGraph["nodes"].toArray();
    QJsonArray connectionsArray = internalGraph["connections"].toArray();
    
    // Create nodes
    QMap<QString, NodeBase*> nodeMap;
    for (const QJsonValue& value : nodesArray) {
        QJsonObject nodeObject = value.toObject();
        QString nodeType = nodeObject["type"].toString();
        QString nodeId = nodeObject["id"].toString();
        
        // Create node using factory
        NodeFactory* factory = NodeFactory::instance();
        NodeBase* node = factory->createNode(nodeType);
        
        if (node) {
            // Set properties
            node->setNodeId(nodeId);
            node->setTitle(nodeObject["title"].toString());
            
            // Set position
            QJsonObject position = nodeObject["position"].toObject();
            qreal x = position["x"].toDouble();
            qreal y = position["y"].toDouble();
            node->setPos(x, y);
            
            // Set properties
            QJsonObject properties = nodeObject["properties"].toObject();
            for (auto it = properties.begin(); it != properties.end(); ++it) {
                node->setProperty(it.key(), it.value().toVariant());
            }
            
            // Add to scene
            m_scene->addNode(node);
            nodeMap[nodeId] = node;
            
            qDebug() << "Loaded node:" << nodeType << "with ID:" << nodeId;
        }
    }
    
    // Create connections
    for (const QJsonValue& value : connectionsArray) {
        QJsonObject connectionObject = value.toObject();
        QString startNodeId = connectionObject["startNodeId"].toString();
        QString startPinName = connectionObject["startPinName"].toString();
        QString endNodeId = connectionObject["endNodeId"].toString();
        QString endPinName = connectionObject["endPinName"].toString();
        
        NodeBase* startNode = nodeMap.value(startNodeId);
        NodeBase* endNode = nodeMap.value(endNodeId);
        
        if (startNode && endNode) {
            // Find the pins by name
            NodePin* startPin = startNode->getPinByName(startPinName, PinType::Output);
            NodePin* endPin = endNode->getPinByName(endPinName, PinType::Input);
            
            if (startPin && endPin && startPin->canConnectTo(endPin)) {
                NodeConnection* connection = new NodeConnection(startPin, endPin);
                m_scene->addConnection(connection);
                qDebug() << "Loaded connection:" << startPinName << "->" << endPinName;
            }
        }
    }
    
    qDebug() << "Loaded module content with" << nodeMap.size() << "nodes and" << connectionsArray.size() << "connections";
}

void ModuleEditorWindow::saveModuleContent()
{
    if (!m_moduleDefinition || !m_scene) {
        return;
    }
    
    // Serialize the current scene content
    QJsonObject internalGraph;
    QJsonArray nodesArray;
    QJsonArray connectionsArray;
    
    // Get all nodes in the scene
    QList<QGraphicsItem*> allItems = m_scene->items();
    QList<NodeBase*> nodes;
    QList<NodeConnection*> connections;
    
    for (QGraphicsItem* item : allItems) {
        NodeBase* node = dynamic_cast<NodeBase*>(item);
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        
        if (node) {
            nodes.append(node);
        } else if (connection) {
            connections.append(connection);
        }
    }
    
    // Serialize nodes
    for (NodeBase* node : nodes) {
        QJsonObject nodeObject;
        nodeObject["id"] = node->nodeId();
        nodeObject["type"] = node->nodeType();
        nodeObject["title"] = node->title();
        
        // Position
        QJsonObject position;
        position["x"] = node->pos().x();
        position["y"] = node->pos().y();
        nodeObject["position"] = position;
        
        // Properties
        QVariantMap properties = node->properties();
        QJsonObject propertiesObject;
        for (auto it = properties.begin(); it != properties.end(); ++it) {
            propertiesObject[it.key()] = QJsonValue::fromVariant(it.value());
        }
        nodeObject["properties"] = propertiesObject;
        
        // Pins
        QJsonArray pinsArray;
        
        // Input pins
        for (NodePin* pin : node->inputPins()) {
            QJsonObject pinObject;
            pinObject["name"] = pin->name();
            pinObject["type"] = "input";
            pinObject["dataType"] = static_cast<int>(pin->dataType());
            pinsArray.append(pinObject);
        }
        
        // Output pins
        for (NodePin* pin : node->outputPins()) {
            QJsonObject pinObject;
            pinObject["name"] = pin->name();
            pinObject["type"] = "output";
            pinObject["dataType"] = static_cast<int>(pin->dataType());
            pinsArray.append(pinObject);
        }
        
        nodeObject["pins"] = pinsArray;
        nodesArray.append(nodeObject);
    }
    
    // Serialize connections
    for (NodeConnection* connection : connections) {
        if (connection->startPin() && connection->endPin()) {
            NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
            NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
            
            if (startNode && endNode) {
                QJsonObject connectionObject;
                connectionObject["startNodeId"] = startNode->nodeId();
                connectionObject["startPinName"] = connection->startPin()->name();
                connectionObject["endNodeId"] = endNode->nodeId();
                connectionObject["endPinName"] = connection->endPin()->name();
                connectionsArray.append(connectionObject);
            }
        }
    }
    
    internalGraph["nodes"] = nodesArray;
    internalGraph["connections"] = connectionsArray;
    
    // Update the module definition
    m_moduleDefinition->setInternalGraph(internalGraph);
    
    qDebug() << "Saved module content with" << nodes.size() << "nodes and" << connections.size() << "connections";
}

void ModuleEditorWindow::onSaveModule()
{
    saveModuleContent();
    
    // Save the module through the manager
    ModuleManager::instance()->saveModule(m_moduleDefinition);
    
    // Update status bar
    m_statusBar->showMessage(QString("Module saved: %1").arg(m_moduleDefinition->moduleName()), 2000);
    
    emit moduleSaved(m_moduleDefinition);
}

void ModuleEditorWindow::onCloseModule()
{
    // Ask user if they want to save changes
    int ret = QMessageBox::question(this, "Save Changes",
        QString("Do you want to save changes to module '%1'?").arg(m_moduleDefinition->moduleName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    
    if (ret == QMessageBox::Save) {
        onSaveModule();
    } else if (ret == QMessageBox::Cancel) {
        return;
    }
    
    emit moduleClosed(m_moduleDefinition);
    close();
}

void ModuleEditorWindow::onModuleChanged()
{
    // Update window title if module name changed
    setWindowTitle(QString("Module Editor - %1").arg(m_moduleDefinition->moduleName()));
    m_statusBar->showMessage(QString("Editing module: %1").arg(m_moduleDefinition->moduleName()));
}

void ModuleEditorWindow::applyDarkTheme()
{
    QFile styleFile(":/LogicElementsUI/resources/styles/dark_theme.qss");
    if (styleFile.open(QFile::ReadOnly)) {
        QString style = QLatin1String(styleFile.readAll());
        setStyleSheet(style);
        styleFile.close();
    } else {
        // Fallback to basic dark styling
        setStyleSheet(
            "QMainWindow { background-color: #2b2b2b; color: #ffffff; }"
            "QMenuBar { background-color: #404040; color: #ffffff; }"
            "QMenuBar::item { background-color: transparent; color: #ffffff; }"
            "QMenuBar::item:selected { background-color: #505050; }"
            "QToolBar { background-color: #404040; border: 1px solid #555555; color: #ffffff; }"
            "QToolBar QToolButton { color: #ffffff; background-color: transparent; border: none; padding: 4px; }"
            "QToolBar QToolButton:hover { background-color: #505050; }"
            "QToolBar QToolButton:pressed { background-color: #606060; }"
            "QStatusBar { background-color: #404040; color: #ffffff; }"
        );
    }
}






