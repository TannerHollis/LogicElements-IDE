#pragma once

#include "../circuit/DataType.h"
#include <QtWidgets/QGraphicsItem>
#include <QtGui/QPainter>
#include <QtCore/QString>
#include <QtWidgets/QStyleOptionGraphicsItem>
#include <QtWidgets/QWidget>
#include "../nodes/NodeBase.h"

class PortInputNode : public NodeBase
{
    Q_OBJECT

public:
    explicit PortInputNode(QGraphicsItem* parent = nullptr);

    QString portName() const;
    void setPortName(const QString& name);

    DataType portDataType() const;
    void setPortDataType(DataType dt);

    void setTitle(const QString& title) override;
    bool hasEditableTitle() const override { return false; }
    void syncConfiguration() override;

signals:
    void portChanged();

protected:
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;
};

class PortOutputNode : public NodeBase
{
    Q_OBJECT

public:
    explicit PortOutputNode(QGraphicsItem* parent = nullptr);

    QString portName() const;
    void setPortName(const QString& name);

    DataType portDataType() const;
    void setPortDataType(DataType dt);

    void setTitle(const QString& title) override;
    bool hasEditableTitle() const override { return false; }
    void syncConfiguration() override;

signals:
    void portChanged();

protected:
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;
};

