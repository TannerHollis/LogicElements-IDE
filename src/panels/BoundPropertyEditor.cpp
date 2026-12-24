#include "stdafx.h"
#include "BoundPropertyEditor.h"
#include "../nodes/NodeBase.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QDialog>
#include <QtWidgets/QAbstractSpinBox>
#include <QtGui/QAction>
#include <QtGui/QIcon>
#include <QtCore/QUuid>
#include <utility>

namespace {

/** The value of a variable now, or its default */
QString valueText(const VariableDefinition& variable)
{
    const QString now = variable.currentValue().toString();
    return now.isEmpty() ? variable.defaultValue().toString() : now;
}

/** VAR_1, or the next number that is free */
QString freeVariableName()
{
    int number = 1;
    while (!VariableManager::instance()->isVariableNameAvailable(QString("VAR_%1").arg(number))) ++number;
    return QString("VAR_%1").arg(number);
}

/** The name without the marks that people may type around it, such as @NAME or %NAME% */
QString plainName(QString name)
{
    name = name.trimmed();
    if (name.startsWith('@') || name.startsWith('$') || name.startsWith('%')) {
        name = name.mid(1);
        if (name.endsWith('%')) name.chop(1);
    }
    return name;
}

/** Adds a variable for the open module, the open circuit, or else the project */
void addVariable(const QString& name, const QString& value, const QString& description)
{
    VariableManager* vm = VariableManager::instance();
    auto* variable = new VariableDefinition(QUuid::createUuid().toString(), name, vm);
    if (!vm->activeModule().isEmpty()) {
        variable->setScope(VariableScope::Module);
        variable->setScopeTarget(vm->activeModule());
    } else if (!vm->activeCircuit().isEmpty()) {
        variable->setScope(VariableScope::Circuit);
        variable->setScopeTarget(vm->activeCircuit());
    } else {
        variable->setScope(VariableScope::Project);
    }
    variable->setDataType(DataType::Float);
    variable->setDefaultValue(value);
    variable->setCurrentValue(value);
    variable->setDescription(description.isEmpty() ? "Created from properties panel" : description);
    vm->registerVariable(variable);
    vm->saveVariables();
    vm->evaluateAllVariables();
}

/** Asks for the name, value and description of a new variable */
class NewVariableDialog : public QDialog
{
public:
    explicit NewVariableDialog(QWidget* parent)
        : QDialog(parent)
    {
        setWindowTitle("Create New Variable");
        auto* layout = new QVBoxLayout(this);
        layout->setSpacing(8);
        layout->setContentsMargins(12, 12, 12, 12);
        name = addField(layout, "Variable Name:", freeVariableName());
        value = addField(layout, "Expression / Value:", "100.0");
        description = addField(layout, "Description (optional):", {});
        description->setPlaceholderText("Notes or documentation...");
        addButtons(layout);
    }

    QLineEdit* name;
    QLineEdit* value;
    QLineEdit* description;

private:
    QLineEdit* addField(QVBoxLayout* layout, const QString& label, const QString& text)
    {
        auto* edit = new QLineEdit(text, this);
        layout->addWidget(new QLabel(label, this));
        layout->addWidget(edit);
        return edit;
    }

    void addButtons(QVBoxLayout* layout)
    {
        auto* create = new QPushButton("Create & Bind", this);
        create->setStyleSheet(
            "QPushButton {"
            "  background-color: #107c41;"
            "  color: #ffffff;"
            "  font-weight: bold;"
            "  border: 1px solid #107c41;"
            "  border-radius: 3px;"
            "  padding: 5px 14px;"
            "  font-size: 11px;"
            "}"
            "QPushButton:hover { background-color: #185a37; }");
        auto* cancel = new QPushButton("Cancel", this);
        cancel->setStyleSheet(
            "QPushButton {"
            "  background-color: #2d2d30;"
            "  color: #cccccc;"
            "  border: 1px solid #3e3e42;"
            "  border-radius: 3px;"
            "  padding: 5px 14px;"
            "  font-size: 11px;"
            "}"
            "QPushButton:hover { background-color: #38383c; color: #ffffff; }");
        connect(create, &QPushButton::clicked, this, &QDialog::accept);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

        auto* buttons = new QHBoxLayout();
        buttons->addStretch();
        buttons->addWidget(cancel);
        buttons->addWidget(create);
        layout->addLayout(buttons);
    }
};

} // namespace

BoundPropertyEditor::BoundPropertyEditor(NodeBase* node,
                                         const QString& propKey,
                                         QWidget* literalEditor,
                                         std::function<void(const QString&, const QVariant&)> onChanged,
                                         std::function<void()> onRefresh,
                                         QWidget* parent)
    : QWidget(parent)
    , m_node(node)
    , m_key(propKey)
    , m_onChanged(std::move(onChanged))
    , m_onRefresh(std::move(onRefresh))
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);

    if (literalEditor) {
        if (auto* spin = qobject_cast<QAbstractSpinBox*>(literalEditor)) spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        for (auto* spin : literalEditor->findChildren<QAbstractSpinBox*>()) spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        literalEditor->setParent(this);
    }

    if (m_node && m_node->hasPropertyVariable(m_key)) {
        if (literalEditor) literalEditor->hide();
        addVariableBadge(layout, m_node->getPropertyVariable(m_key));
        addUnbindButton(layout);
    } else if (literalEditor) {
        literalEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        layout->addWidget(literalEditor);
    }
    addLinkButton(layout);
}

void BoundPropertyEditor::addVariableBadge(QHBoxLayout* layout, const QString& variableName)
{
    const VariableDefinition* variable = VariableManager::instance()->getVariableByName(variableName);
    const QString value = variable ? valueText(*variable) : "undefined";

    auto* badge = new QLabel(QString("@%1  (%2)").arg(variableName, value), this);
    badge->setStyleSheet(
        "QLabel {"
        "  background-color: #1e1e1e;"
        "  color: #4fc1ff;"
        "  border: 1px solid #007acc;"
        "  border-radius: 3px;"
        "  padding: 2px 6px;"
        "  font-family: Consolas, 'Segoe UI', monospace;"
        "  font-weight: bold;"
        "  font-size: 11px;"
        "}");
    badge->setToolTip(QString("Bound to variable @%1\nResolved value: %2\nClick × to unbind and restore literal value.").arg(variableName, value));
    badge->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    layout->addWidget(badge);
}

void BoundPropertyEditor::addUnbindButton(QHBoxLayout* layout)
{
    auto* button = new QPushButton("×", this);
    button->setFixedSize(18, 22);
    button->setToolTip("Unbind variable (restore literal value)");
    button->setCursor(Qt::PointingHandCursor);
    button->setStyleSheet(
        "QPushButton {"
        "  color: #858585;"
        "  background: transparent;"
        "  border: 1px solid transparent;"
        "  border-radius: 3px;"
        "  font-size: 13px;"
        "  font-weight: bold;"
        "  padding: 0px;"
        "}"
        "QPushButton:hover {"
        "  color: #ffffff;"
        "  background-color: #c62828;"
        "  border-color: #d32f2f;"
        "}");
    connect(button, &QPushButton::clicked, this, &BoundPropertyEditor::unbind);
    layout->addWidget(button);
}

void BoundPropertyEditor::addLinkButton(QHBoxLayout* layout)
{
    const bool isBound = m_node && m_node->hasPropertyVariable(m_key);
    auto* button = new QPushButton(this);
    button->setIcon(isBound ? QIcon(":/LogicElementsIDE/resources/icons/link.svg") : themedIcon("link"));
    button->setIconSize(QSize(15, 15));
    button->setFixedSize(22, 22);
    button->setToolTip(isBound ? QString("Bound to variable @%1\nClick for variable binding options").arg(m_node->getPropertyVariable(m_key))
                               : "Variable binding options (Click to bind to a variable)");
    button->setCursor(Qt::PointingHandCursor);
    const ThemeColors theme = ThemeManager::instance()->currentTheme();
    button->setStyleSheet(QString(
        "QPushButton { background-color: %1; border: 1px solid %2; border-radius: 3px; padding: 1px; }"
        "QPushButton:hover { border-color: %3; }")
        .arg((isBound ? theme.primaryAccent : theme.surfaceVariantBg).name(),
             (isBound ? theme.primaryAccent : theme.borderColor).name(), theme.primaryAccent.name()));
    connect(button, &QPushButton::clicked, this, [this, button]() { showVariableMenu(button->mapToGlobal(QPoint(0, button->height()))); });
    layout->addWidget(button);
}

void BoundPropertyEditor::showVariableMenu(const QPoint& at)
{
    const QString bound = m_node && m_node->hasPropertyVariable(m_key) ? m_node->getPropertyVariable(m_key) : QString();
    QMenu menu(this);

    QAction* literal = menu.addAction("Literal Value");
    literal->setCheckable(true);
    literal->setChecked(bound.isEmpty());
    connect(literal, &QAction::triggered, this, &BoundPropertyEditor::unbind);
    menu.addSeparator();

    const QList<VariableDefinition*> variables = VariableManager::instance()->getVisibleVariables();
    if (variables.isEmpty()) menu.addAction("(No variables defined)")->setEnabled(false);
    for (const VariableDefinition* variable : variables) {
        const QString name = variable->name();
        QAction* choice = menu.addAction(QString("@%1  (= %2)").arg(name, valueText(*variable)));
        choice->setCheckable(true);
        choice->setChecked(bound.compare(name, Qt::CaseInsensitive) == 0);
        if (!variable->description().isEmpty()) choice->setToolTip(QString("%1: %2").arg(name, variable->description()));
        connect(choice, &QAction::triggered, this, [this, name]() { bind(name); });
    }
    menu.addSeparator();

    connect(menu.addAction("+ New Variable..."), &QAction::triggered, this, &BoundPropertyEditor::createVariable);
    menu.exec(at);
}

void BoundPropertyEditor::createVariable()
{
    NewVariableDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return;
    const QString name = plainName(dialog.name->text());
    if (name.isEmpty()) return;
    addVariable(name, dialog.value->text().trimmed(), dialog.description->text().trimmed());
    bind(name);
}

void BoundPropertyEditor::bind(const QString& variableName)
{
    if (!m_node) return;
    m_node->setPropertyVariable(m_key, variableName);
    tellChange();
}

void BoundPropertyEditor::unbind()
{
    if (!m_node) return;
    m_node->clearPropertyVariable(m_key);
    tellChange();
}

void BoundPropertyEditor::tellChange()
{
    if (m_onChanged) m_onChanged(m_key, m_node->getProperty(m_key));
    if (m_onRefresh) m_onRefresh();
}
