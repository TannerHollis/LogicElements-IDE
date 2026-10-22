#pragma once

#include "../Common.h"
#include "../nodes/NodeBase.h"

class CodeBlockNode : public NodeBase
{
    Q_OBJECT

public:
    explicit CodeBlockNode(QGraphicsItem* parent = nullptr, const QString& typeId = "HDL_BLOCK");
    ~CodeBlockNode() override = default;

    QString code() const;
    void setCode(const QString& code);

    QVariantList inputsList() const;
    void setInputsList(const QVariantList& inputs);

    QVariantList outputsList() const;
    void setOutputsList(const QVariantList& outputs);

    bool hasEditableTitle() const override { return true; }

    void syncConfiguration() override;
    void serializeToJson(QJsonObject& el, const BoardProfile& board,
                         QMap<NodeBase*, QString>& nodeAddresses,
                         int& autoDinIdx, int& autoDoutIdx) const override;
    void openCodeBlockEditor();
    void rebuildPins();

protected:
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
};

using HdlBlockNode = CodeBlockNode;
