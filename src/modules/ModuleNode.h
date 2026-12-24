#pragma once

#include "../nodes/NodeBase.h"
#include "../variables/VariableEvaluator.h"

class ModuleDefinition;

class ModuleNode : public NodeBase
{
    Q_OBJECT

public:
    explicit ModuleNode(QGraphicsItem* parent = nullptr);
    explicit ModuleNode(ModuleDefinition* definition, QGraphicsItem* parent = nullptr);
    ~ModuleNode();

    // Module definition access
    ModuleDefinition* definition() const { return m_definition; }
    void setDefinition(ModuleDefinition* definition);

    QString referencedModuleId() const { return m_referencedModuleId; }
    void setReferencedModuleId(const QString& id) { m_referencedModuleId = id; }
    
    // Instance overrides
    QVariantMap instanceOverrides() const { return m_instanceOverrides; }
    void setInstanceOverrides(const QVariantMap& overrides);
    QVariant getParameterValue(const QString& paramName) const;
    void setParameterOverride(const QString& paramName, const QVariant& value);
    void clearParameterOverride(const QString& paramName);
    bool hasParameterOverride(const QString& paramName) const;
    QVariantMap parameterOverrides() const { return m_instanceOverrides; }
    
    // Instance-level variable evaluation (scoped per instance)
    QMap<QString, VariableEvalResult> evaluateInstanceVariables() const;
    QVariant getInstanceVariableValue(const QString& varName) const;
    
    // Module operations
    void editModule();
    void editInstance();
    void makeUnique();
    void setMakeUniqueHandled(bool handled) { m_makeUniqueHandled = handled; }
    void openModuleEditorDialog();
    
    // Alias support
    QString alias() const;
    void setAlias(const QString& alias);
    bool isAliasable() const override { return true; }
    void updateTitle();

    // Sizing and stretching support
    QSizeF minimumSize() const;
    qreal customWidth() const;
    qreal customHeight() const;
    void setCustomSize(qreal width, qreal height);
    void resetToMinimumSize();
    bool isInResizeGrip(const QPointF& localPos) const;

    // NodeBase overrides
    void setupNode() override;
    void updateNodeSize() override;
    bool validateConnections() const override;
    QVariant getProperty(const QString& name, const QVariant& defaultValue = QVariant()) const override;

signals:
    void moduleEditRequested(ModuleDefinition* definition);
    void moduleEditorDialogRequested(ModuleNode* instance);
    void instanceEditRequested(ModuleNode* instance);
    void makeUniqueRequested(ModuleNode* instance);
    void unpackRequested(ModuleNode* instance);

public slots:
    void onModuleChanged();
    void onPinsChanged();

protected:
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget = nullptr) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;

private:
    void loadFromDefinition();
    void syncPinsFromDefinition();
    /// Makes the pins of one side those of the module. A pin that stays keeps its wires, if its type stays too.
    void syncPins(PinType side);
    void updateNodeAppearance();
    int getLinkedInstanceCount() const;
    
    ModuleDefinition* m_definition;
    QString m_referencedModuleId;
    QVariantMap m_instanceOverrides;
    bool m_makeUniqueHandled = false;

    // Resizing state
    bool m_resizing = false;
    QPointF m_resizeStartMouseScene;
    QSizeF m_resizeStartSize;
};
