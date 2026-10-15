#pragma once

#include "../Common.h"
#include "../nodes/NodeBase.h"

class CodeBlockNode : public NodeBase
{
    Q_OBJECT

public:
    explicit CodeBlockNode(QGraphicsItem* parent = nullptr);
    ~CodeBlockNode() override = default;

    QString code() const;
    void setCode(const QString& code);

    QVariantList inputsList() const;
    void setInputsList(const QVariantList& inputs);

    QVariantList outputsList() const;
    void setOutputsList(const QVariantList& outputs);

    void syncConfiguration() override;
    void openCodeBlockEditor();

protected:
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;

private:
    void rebuildPins();
};
