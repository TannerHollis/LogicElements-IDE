#pragma once

#include "../nodes/NodeBase.h"

class VariableDefinition;

class VariableReferenceNode : public NodeBase
{
    Q_OBJECT

public:
    explicit VariableReferenceNode(QGraphicsItem* parent = nullptr);
    explicit VariableReferenceNode(VariableDefinition* definition, QGraphicsItem* parent = nullptr);
    ~VariableReferenceNode();

    // Variable definition access
    VariableDefinition* definition() const { return m_definition; }
    void setDefinition(VariableDefinition* definition);
    
    // NodeBase overrides
    void setupNode() override;
    void processInputs() override;
    void updateOutputs() override;
    bool validateConnections() const override;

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
    void changeVariable();
    
    VariableDefinition* m_definition;
};
