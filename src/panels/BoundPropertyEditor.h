#pragma once

#include <QtWidgets/QWidget>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QVariant>
#include <functional>

class NodeBase;
class QHBoxLayout;

/**
 * The editor of a setting that a variable can give (@NAME). It shows the editor of the value, or the name of the
 * variable, and a button with the variables to choose from.
 */
class BoundPropertyEditor : public QWidget
{
    Q_OBJECT

public:
    /** literalEditor edits the value itself. onChanged gets the setting and its new value, and onRefresh asks for new rows */
    explicit BoundPropertyEditor(NodeBase* node,
                                 const QString& propKey,
                                 QWidget* literalEditor,
                                 std::function<void(const QString&, const QVariant&)> onChanged = nullptr,
                                 std::function<void()> onRefresh = nullptr,
                                 QWidget* parent = nullptr);

    QString propertyKey() const { return m_key; }
    /** A variable gives the value from now on */
    void bind(const QString& variableName);
    /** The setting keeps the value that the variable has now */
    void unbind();

private:
    void addVariableBadge(QHBoxLayout* layout, const QString& variableName);
    void addUnbindButton(QHBoxLayout* layout);
    void addLinkButton(QHBoxLayout* layout);

    void showVariableMenu(const QPoint& at);
    /** Asks for a new variable, and binds it */
    void createVariable();
    void tellChange();

    QPointer<NodeBase> m_node; // the dialog for a new variable can outlast it
    QString m_key;
    std::function<void(const QString&, const QVariant&)> m_onChanged;
    std::function<void()> m_onRefresh;
};
