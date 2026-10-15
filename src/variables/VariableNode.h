#pragma once

#include "../nodes/NodeBase.h"

class VariableDefinition;

class VariableNode : public NodeBase
{
    Q_OBJECT

public:
    explicit VariableNode(QGraphicsItem* parent = nullptr);
    explicit VariableNode(VariableDefinition* definition, QGraphicsItem* parent = nullptr);
    ~VariableNode();

    // Variable definition access
    VariableDefinition* definition() const { return m_definition; }
    void setDefinition(VariableDefinition* definition);
    
    // NodeBase overrides
    void setupNode() override;
    void processInputs() override;
    void updateOutputs() override;
    bool validateConnections() const override;
    
    // Data type management
    DataType getVariableDataType() const;
    void setVariableDataType(DataType dataType);

protected:
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;

private slots:
    void onVariableChanged();
    void onValueChanged(const QVariant& newValue);

private:
    void updatePinDataType();
    void updateNodeAppearance();
    QString getDataTypeString(DataType dataType) const;
    void loadFromDefinition();
    void createNewVariable();
    void renameVariable();
    void setVariableValue();
    
    VariableDefinition* m_definition;
    bool m_isDefinitionNode; // true if this node defines the variable, false if it references it
};
