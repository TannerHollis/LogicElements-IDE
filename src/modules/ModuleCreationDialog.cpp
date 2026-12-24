#include "stdafx.h"
#include "ModuleCreationDialog.h"
#include "ModuleDefinition.h"
#include "../nodes/NodeBase.h"
#include "../nodes/NodePin.h"
#include "../nodes/NodeConnection.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../widgets/Messages.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QListWidgetItem>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QGroupBox>
#include <QtCore/QDebug>

ModuleCreationDialog::ModuleCreationDialog(QList<NodeBase*> selectedNodes, NodeGraphicsScene* scene, QWidget* parent)
    : QDialog(parent)
    , m_selectedNodes(selectedNodes)
    , m_scene(scene)
    , m_moduleDefinition(nullptr)
    , m_nameEdit(nullptr)
    , m_descriptionEdit(nullptr)
    , m_inputPinsList(nullptr)
    , m_outputPinsList(nullptr)
    , m_okButton(nullptr)
    , m_cancelButton(nullptr)
{
    setupUI();
    detectBoundaryPins();
    updatePinLists();
}

ModuleCreationDialog::~ModuleCreationDialog()
{
}

void ModuleCreationDialog::setupUI()
{
    setWindowTitle("Create Module");
    setModal(true);
    resize(600, 500);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    
    // Module info section
    QGroupBox* infoGroup = new QGroupBox("Module Information", this);
    QFormLayout* infoLayout = new QFormLayout(infoGroup);
    
    m_nameEdit = new QLineEdit("My Module", this);
    m_descriptionEdit = new QTextEdit(this);
    m_descriptionEdit->setMaximumHeight(80);
    m_descriptionEdit->setPlaceholderText("Enter module description...");
    
    infoLayout->addRow("Name:", m_nameEdit);
    infoLayout->addRow("Description:", m_descriptionEdit);
    
    mainLayout->addWidget(infoGroup);
    
    // Boundary pins section
    QGroupBox* pinsGroup = new QGroupBox("Boundary Pins", this);
    QHBoxLayout* pinsLayout = new QHBoxLayout(pinsGroup);
    
    // Input pins
    QVBoxLayout* inputLayout = new QVBoxLayout();
    inputLayout->addWidget(new QLabel("Input Pins:"));
    m_inputPinsList = new QListWidget(this);
    inputLayout->addWidget(m_inputPinsList);
    
    // Output pins
    QVBoxLayout* outputLayout = new QVBoxLayout();
    outputLayout->addWidget(new QLabel("Output Pins:"));
    m_outputPinsList = new QListWidget(this);
    outputLayout->addWidget(m_outputPinsList);
    
    pinsLayout->addLayout(inputLayout);
    pinsLayout->addLayout(outputLayout);
    
    mainLayout->addWidget(pinsGroup);
    
    // Buttons
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    
    m_cancelButton = new QPushButton("Cancel", this);
    m_okButton = new QPushButton("Create Module", this);
    m_okButton->setDefault(true);
    
    buttonLayout->addWidget(m_cancelButton);
    buttonLayout->addWidget(m_okButton);
    
    mainLayout->addLayout(buttonLayout);
    
    // Connect signals
    connect(m_okButton, &QPushButton::clicked, this, &ModuleCreationDialog::onOkClicked);
    connect(m_cancelButton, &QPushButton::clicked, this, &ModuleCreationDialog::onCancelClicked);
}

void ModuleCreationDialog::detectBoundaryPins()
{
    m_detectedInputPins.clear();
    m_detectedOutputPins.clear();
    
    // Get all connections in the scene
    QList<QGraphicsItem*> allItems = m_scene->items();
    
    for (QGraphicsItem* item : allItems) {
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        if (!connection || !connection->startPin() || !connection->endPin()) {
            continue;
        }
        
        NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
        NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
        
        if (!startNode || !endNode) {
            continue;
        }
        
        bool startInSelection = m_selectedNodes.contains(startNode);
        bool endInSelection = m_selectedNodes.contains(endNode);
        
        // Connection crosses boundary: external output -> internal input
        if (!startInSelection && endInSelection) {
            m_detectedInputPins.append(qMakePair(endNode, connection->endPin()));
        }
        // Connection crosses boundary: internal output -> external input
        else if (startInSelection && !endInSelection) {
            m_detectedOutputPins.append(qMakePair(startNode, connection->startPin()));
        }
    }
    
    qDebug() << "Detected" << m_detectedInputPins.size() << "input pins and" << m_detectedOutputPins.size() << "output pins";
}

void ModuleCreationDialog::updatePinLists()
{
    m_inputPinsList->clear();
    m_outputPinsList->clear();
    
    // Add detected input pins
    for (const auto& pinPair : m_detectedInputPins) {
        NodePin* pin = pinPair.second;
        QString itemText = QString("%1 (%2)").arg(pin->name()).arg(pinPair.first->nodeType());
        m_inputPinsList->addItem(itemText);
    }
    
    // Add detected output pins
    for (const auto& pinPair : m_detectedOutputPins) {
        NodePin* pin = pinPair.second;
        QString itemText = QString("%1 (%2)").arg(pin->name()).arg(pinPair.first->nodeType());
        m_outputPinsList->addItem(itemText);
    }
}

void ModuleCreationDialog::onOkClicked()
{
    qDebug() << "=== ModuleCreationDialog::onOkClicked ===";
    QString moduleName = m_nameEdit->text().trimmed();
    qDebug() << "Module name:" << moduleName;
    
    if (moduleName.isEmpty()) {
        Messages::warn(this, "Invalid Name", "Module name cannot be empty.");
        return;
    }
    
    qDebug() << "Creating module definition...";
    // Create module definition
    m_moduleDefinition = new ModuleDefinition(this);
    m_moduleDefinition->setModuleName(moduleName);
    m_moduleDefinition->setDescription(m_descriptionEdit->toPlainText());
    qDebug() << "Module definition created";
    
    qDebug() << "Creating input pins...";
    // Create input pins
    for (const auto& pinPair : m_detectedInputPins) {
        NodePin* pin = pinPair.second;
        ModuleDefinition::ModulePin modulePin;
        modulePin.name = pin->name();
        modulePin.dataType = pin->dataType();
        modulePin.connectedToInternalNodeId = pinPair.first->nodeId();
        modulePin.connectedToInternalPinName = pin->name();
        m_moduleDefinition->addInputPin(modulePin);
    }
    qDebug() << "Input pins created";
    
    qDebug() << "Creating output pins...";
    // Create output pins
    for (const auto& pinPair : m_detectedOutputPins) {
        NodePin* pin = pinPair.second;
        ModuleDefinition::ModulePin modulePin;
        modulePin.name = pin->name();
        modulePin.dataType = pin->dataType();
        modulePin.connectedToInternalNodeId = pinPair.first->nodeId();
        modulePin.connectedToInternalPinName = pin->name();
        m_moduleDefinition->addOutputPin(modulePin);
    }
    qDebug() << "Output pins created";
    
    qDebug() << "Serializing internal graph...";
    // Serialize internal graph
    QJsonObject internalGraph = serializeInternalGraph();
    m_moduleDefinition->setInternalGraph(internalGraph);
    qDebug() << "Internal graph serialized";
    
    qDebug() << "Calling accept()...";
    accept();
    qDebug() << "accept() called - dialog should close now";
}

void ModuleCreationDialog::onCancelClicked()
{
    reject();
}

void ModuleCreationDialog::onInputPinNameChanged(const QString& text)
{
    Q_UNUSED(text)
    // TODO: Update pin name in list
}

void ModuleCreationDialog::onOutputPinNameChanged(const QString& text)
{
    Q_UNUSED(text)
    // TODO: Update pin name in list
}

QJsonObject ModuleCreationDialog::serializeInternalGraph() const
{
    qDebug() << "=== serializeInternalGraph ===";
    qDebug() << "Selected nodes count:" << m_selectedNodes.size();
    
    QJsonObject graphObject;
    QJsonArray nodesArray;
    QJsonArray connectionsArray;
    
    // Serialize all selected nodes
    for (NodeBase* node : m_selectedNodes) {
        qDebug() << "Serializing node:" << node->nodeType();
        QJsonObject nodeObject;
        nodeObject["id"] = node->nodeId();
        nodeObject["type"] = node->nodeType();
        nodeObject["title"] = node->title();
        
        // Position relative to selection center
        QPointF centerPos = calculateSelectionCenter();
        QPointF relativePos = node->pos() - centerPos;
        QJsonObject position;
        position["x"] = relativePos.x();
        position["y"] = relativePos.y();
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
    
    // Serialize internal connections (connections between selected nodes)
    qDebug() << "Getting all items from scene...";
    QList<QGraphicsItem*> allItems = m_scene->items();
    qDebug() << "Total items in scene:" << allItems.size();
    
    for (QGraphicsItem* item : allItems) {
        NodeConnection* connection = dynamic_cast<NodeConnection*>(item);
        if (!connection || !connection->startPin() || !connection->endPin()) {
            continue;
        }
        
        NodeBase* startNode = dynamic_cast<NodeBase*>(connection->startPin()->parentItem());
        NodeBase* endNode = dynamic_cast<NodeBase*>(connection->endPin()->parentItem());
        
        if (!startNode || !endNode) {
            continue;
        }
        
        bool startInSelection = m_selectedNodes.contains(startNode);
        bool endInSelection = m_selectedNodes.contains(endNode);
        
        // Only include connections between selected nodes (internal connections)
        if (startInSelection && endInSelection) {
            QJsonObject connectionObject;
            connectionObject["startNodeId"] = startNode->nodeId();
            connectionObject["startPinName"] = connection->startPin()->name();
            connectionObject["endNodeId"] = endNode->nodeId();
            connectionObject["endPinName"] = connection->endPin()->name();
            connectionsArray.append(connectionObject);
        }
    }
    
    graphObject["nodes"] = nodesArray;
    graphObject["connections"] = connectionsArray;
    
    return graphObject;
}

QPointF ModuleCreationDialog::calculateSelectionCenter() const
{
    if (m_selectedNodes.isEmpty()) {
        return QPointF();
    }
    
    QPointF total = QPointF();
    for (NodeBase* node : m_selectedNodes) {
        total += node->pos();
    }
    
    return total / m_selectedNodes.size();
}
