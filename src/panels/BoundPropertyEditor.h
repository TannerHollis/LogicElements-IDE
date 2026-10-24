#pragma once

#include <QtWidgets/QWidget>
#include <QtGui/QIcon>
#include <QtCore/QVariant>
#include <functional>

class NodeBase;

/**
 * @brief Standalone Bound Property Editor Widget for LogicElements CAD properties.
 *
 * Provides:
 * - Seamless switching between literal values and project/module variable references (@VAR_NAME)
 * - Chain-link icon badge with active binding indicator
 * - Context menu of visible scoped variables with live preview values
 * - Modal dialog for on-the-fly variable definition and binding
 * - High-contrast CAD theming matching the Properties panel
 */
class BoundPropertyEditor : public QWidget
{
    Q_OBJECT

public:
    explicit BoundPropertyEditor(NodeBase* node,
                                const QString& propKey,
                                QWidget* literalEditor,
                                std::function<void(const QVariant&)> onLiteralValueChanged = nullptr,
                                std::function<void(const QString&, const QVariant&)> onPropertyChanged = nullptr,
                                std::function<void()> onRefreshRequested = nullptr,
                                QWidget* parent = nullptr);
    ~BoundPropertyEditor() override = default;

    static QIcon getLinkVariableIcon(bool isBound = false);

    static QWidget* create(NodeBase* node,
                           const QString& propKey,
                           QWidget* literalEditor,
                           std::function<void(const QVariant&)> onLiteralValueChanged = nullptr,
                           std::function<void(const QString&, const QVariant&)> onPropertyChanged = nullptr,
                           std::function<void()> onRefreshRequested = nullptr,
                           QWidget* parent = nullptr);

private:
    void setupUI(NodeBase* node,
                 const QString& propKey,
                 QWidget* literalEditor,
                 std::function<void(const QVariant&)> onLiteralValueChanged,
                 std::function<void(const QString&, const QVariant&)> onPropertyChanged,
                 std::function<void()> onRefreshRequested);
};
