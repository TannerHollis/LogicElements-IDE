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
#include <QtGui/QPainter>
#include <QtGui/QAction>
#include <QtCore/QUuid>

QIcon BoundPropertyEditor::getLinkVariableIcon(bool isBound)
{
    QIcon icon(":/LogicElementsUI/resources/icons/link.svg");
    if (!icon.isNull()) {
        return icon;
    }
    icon = QIcon(":/LogicElementsUI/resources/icons/link.png");
    if (!icon.isNull()) {
        return icon;
    }
    icon = QIcon("resources/icons/link.svg");
    if (!icon.isNull()) {
        return icon;
    }
    icon = QIcon("resources/icons/link.png");
    if (!icon.isNull()) {
        return icon;
    }

    // High quality vector chain link icon fallback (interlocking diagonal loops)
    QPixmap pix(24, 24);
    pix.fill(Qt::transparent);
    {
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.translate(12.0, 12.0);
        p.rotate(-45.0); // 45-degree diagonal tilt

        QColor color = isBound ? QColor("#ffffff") : QColor("#d0d0d0");
        QPen pen(color, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);

        p.drawRoundedRect(QRectF(-8.0, -3.2, 9.5, 6.4), 3.2, 3.2);
        p.drawRoundedRect(QRectF(-1.5, -3.2, 9.5, 6.4), 3.2, 3.2);
    }
    return QIcon(pix);
}

BoundPropertyEditor::BoundPropertyEditor(NodeBase* node,
                                         const QString& propKey,
                                         QWidget* literalEditor,
                                         std::function<void(const QVariant&)> onLiteralValueChanged,
                                         std::function<void(const QString&, const QVariant&)> onPropertyChanged,
                                         std::function<void()> onRefreshRequested,
                                         QWidget* parent)
    : QWidget(parent)
{
    setupUI(node, propKey, literalEditor, onLiteralValueChanged, onPropertyChanged, onRefreshRequested);
}

QWidget* BoundPropertyEditor::create(NodeBase* node,
                                     const QString& propKey,
                                     QWidget* literalEditor,
                                     std::function<void(const QVariant&)> onLiteralValueChanged,
                                     std::function<void(const QString&, const QVariant&)> onPropertyChanged,
                                     std::function<void()> onRefreshRequested,
                                     QWidget* parent)
{
    return new BoundPropertyEditor(node, propKey, literalEditor, onLiteralValueChanged, onPropertyChanged, onRefreshRequested, parent);
}

void BoundPropertyEditor::setupUI(NodeBase* node,
                                  const QString& propKey,
                                  QWidget* literalEditor,
                                  std::function<void(const QVariant&)> onLiteralValueChanged,
                                  std::function<void(const QString&, const QVariant&)> onPropertyChanged,
                                  std::function<void()> onRefreshRequested)
{
    Q_UNUSED(onLiteralValueChanged);

    if (literalEditor) {
        if (auto* sb = qobject_cast<QAbstractSpinBox*>(literalEditor)) {
            sb->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
        for (auto* childSb : literalEditor->findChildren<QAbstractSpinBox*>()) {
            childSb->setButtonSymbols(QAbstractSpinBox::NoButtons);
        }
    }

    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);

    bool isBound = node && node->hasPropertyVariable(propKey);
    QString boundVarName = isBound ? node->getPropertyVariable(propKey) : QString();

    if (isBound) {
        VariableDefinition* vdef = VariableManager::instance()->getVariableByName(boundVarName);
        QString valStr = vdef ? vdef->currentValue().toString() : "undefined";
        if (valStr.isEmpty() && vdef) valStr = vdef->defaultValue().toString();

        QLabel* badge = new QLabel(QString("@%1  (%2)").arg(boundVarName, valStr), this);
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
        badge->setToolTip(QString("Bound to variable @%1\nResolved value: %2\nClick × to unbind and restore literal value.").arg(boundVarName, valStr));
        badge->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        layout->addWidget(badge);

        if (literalEditor) {
            literalEditor->hide();
            literalEditor->setParent(this);
        }

        QPushButton* unbindBtn = new QPushButton("×", this);
        unbindBtn->setFixedSize(18, 22);
        unbindBtn->setToolTip("Unbind variable (restore literal value)");
        unbindBtn->setCursor(Qt::PointingHandCursor);
        unbindBtn->setStyleSheet(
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
        connect(unbindBtn, &QPushButton::clicked, this, [node, propKey, onPropertyChanged, onRefreshRequested]() {
            if (node) {
                node->clearPropertyVariable(propKey);
                if (onPropertyChanged) {
                    onPropertyChanged(propKey, node->getProperty(propKey));
                }
                if (onRefreshRequested) {
                    onRefreshRequested();
                }
            }
        });
        layout->addWidget(unbindBtn);
    } else {
        if (literalEditor) {
            literalEditor->setParent(this);
            literalEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            layout->addWidget(literalEditor);
        }
    }

    QPushButton* varBtn = new QPushButton(this);
    varBtn->setIcon(getLinkVariableIcon(isBound));
    varBtn->setIconSize(QSize(15, 15));
    varBtn->setFixedSize(22, 22);
    varBtn->setToolTip(isBound ? QString("Bound to variable @%1\nClick for variable binding options").arg(boundVarName)
                               : "Variable binding options (Click to bind to a variable)");
    varBtn->setCursor(Qt::PointingHandCursor);
    if (isBound) {
        varBtn->setStyleSheet(
            "QPushButton {"
            "  background-color: #0e639c;"
            "  border: 1px solid #007acc;"
            "  border-radius: 3px;"
            "  padding: 1px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #1177bb;"
            "  border-color: #1faafc;"
            "}"
            "QPushButton:pressed {"
            "  background-color: #094771;"
            "  border-color: #007acc;"
            "}");
    } else {
        varBtn->setStyleSheet(
            "QPushButton {"
            "  background-color: #2d2d30;"
            "  border: 1px solid #3e3e42;"
            "  border-radius: 3px;"
            "  padding: 1px;"
            "}"
            "QPushButton:hover {"
            "  background-color: #38383c;"
            "  border-color: #007acc;"
            "}"
            "QPushButton:pressed {"
            "  background-color: #0e639c;"
            "  border-color: #007acc;"
            "}");
    }

    connect(varBtn, &QPushButton::clicked, this, [this, node, propKey, isBound, boundVarName, varBtn, onPropertyChanged, onRefreshRequested]() {
        QMenu menu(this);
        menu.setStyleSheet(
            "QMenu {"
            "  background-color: #252526;"
            "  color: #cccccc;"
            "  border: 1px solid #3e3e42;"
            "  border-radius: 4px;"
            "  padding: 4px;"
            "  font-family: 'Segoe UI', sans-serif;"
            "  font-size: 11px;"
            "}"
            "QMenu::item {"
            "  padding: 5px 24px 5px 20px;"
            "  border-radius: 2px;"
            "}"
            "QMenu::item:selected {"
            "  background-color: #094771;"
            "  color: #ffffff;"
            "}"
            "QMenu::item:disabled {"
            "  color: #666666;"
            "}"
            "QMenu::separator {"
            "  height: 1px;"
            "  background-color: #3e3e42;"
            "  margin: 4px 6px;"
            "}");

        QAction* litAct = menu.addAction("Literal Value");
        litAct->setCheckable(true);
        litAct->setChecked(!isBound);
        connect(litAct, &QAction::triggered, this, [node, propKey, onPropertyChanged, onRefreshRequested]() {
            if (node) {
                node->clearPropertyVariable(propKey);
                if (onPropertyChanged) {
                    onPropertyChanged(propKey, node->getProperty(propKey));
                }
                if (onRefreshRequested) {
                    onRefreshRequested();
                }
            }
        });

        menu.addSeparator();

        QList<VariableDefinition*> vars = VariableManager::instance()->getVisibleVariables();
        if (vars.isEmpty()) {
            QAction* noVarsAct = menu.addAction("(No variables defined)");
            noVarsAct->setEnabled(false);
        } else {
            for (VariableDefinition* v : vars) {
                QString valStr = v->currentValue().toString();
                if (valStr.isEmpty()) valStr = v->defaultValue().toString();
                QString text = QString("@%1  (= %2)").arg(v->name(), valStr);
                QAction* varAct = menu.addAction(text);
                varAct->setCheckable(true);
                if (isBound && boundVarName.compare(v->name(), Qt::CaseInsensitive) == 0) {
                    varAct->setChecked(true);
                }
                if (!v->description().isEmpty()) {
                    varAct->setToolTip(QString("%1: %2").arg(v->name(), v->description()));
                }
                connect(varAct, &QAction::triggered, this, [node, propKey, v, onPropertyChanged, onRefreshRequested]() {
                    if (node) {
                        node->setPropertyVariable(propKey, v->name());
                        if (onPropertyChanged) {
                            onPropertyChanged(propKey, node->getProperty(propKey));
                        }
                        if (onRefreshRequested) {
                            onRefreshRequested();
                        }
                    }
                });
            }
        }

        menu.addSeparator();

        QAction* newVarAct = menu.addAction("+ New Variable...");
        connect(newVarAct, &QAction::triggered, this, [this, node, propKey, onPropertyChanged, onRefreshRequested]() {
            QDialog dlg(this);
            dlg.setWindowTitle("Create New Variable");
            dlg.setStyleSheet(
                "QDialog { background-color: #252526; color: #e0e0e0; }"
                "QLabel { color: #cccccc; font-size: 11px; font-weight: bold; }"
                "QLineEdit {"
                "  background-color: #1e1e1e;"
                "  color: #ffffff;"
                "  border: 1px solid #3e3e42;"
                "  border-radius: 3px;"
                "  padding: 4px 8px;"
                "  font-family: Consolas, 'Segoe UI';"
                "  font-size: 11px;"
                "  min-height: 22px;"
                "}"
                "QLineEdit:focus { border-color: #007acc; }");
            QVBoxLayout* dlgLayout = new QVBoxLayout(&dlg);
            dlgLayout->setSpacing(8);
            dlgLayout->setContentsMargins(12, 12, 12, 12);

            QLabel* nameLbl = new QLabel("Variable Name:", &dlg);
            QLineEdit* nameEdit = new QLineEdit(&dlg);
            int idx = 1;
            while (!VariableManager::instance()->isVariableNameAvailable(QString("VAR_%1").arg(idx))) {
                idx++;
            }
            nameEdit->setText(QString("VAR_%1").arg(idx));

            QLabel* valLbl = new QLabel("Expression / Value:", &dlg);
            QLineEdit* valEdit = new QLineEdit("100.0", &dlg);

            QLabel* descLbl = new QLabel("Description (optional):", &dlg);
            QLineEdit* descEdit = new QLineEdit(&dlg);
            descEdit->setPlaceholderText("Notes or documentation...");

            dlgLayout->addWidget(nameLbl);
            dlgLayout->addWidget(nameEdit);
            dlgLayout->addWidget(valLbl);
            dlgLayout->addWidget(valEdit);
            dlgLayout->addWidget(descLbl);
            dlgLayout->addWidget(descEdit);

            QHBoxLayout* btnLayout = new QHBoxLayout();
            QPushButton* okBtn = new QPushButton("Create & Bind", &dlg);
            okBtn->setStyleSheet(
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

            QPushButton* cancelBtn = new QPushButton("Cancel", &dlg);
            cancelBtn->setStyleSheet(
                "QPushButton {"
                "  background-color: #2d2d30;"
                "  color: #cccccc;"
                "  border: 1px solid #3e3e42;"
                "  border-radius: 3px;"
                "  padding: 5px 14px;"
                "  font-size: 11px;"
                "}"
                "QPushButton:hover { background-color: #38383c; color: #ffffff; }");

            btnLayout->addStretch();
            btnLayout->addWidget(cancelBtn);
            btnLayout->addWidget(okBtn);
            dlgLayout->addLayout(btnLayout);

            connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
            connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);

            if (dlg.exec() == QDialog::Accepted) {
                QString newName = nameEdit->text().trimmed();
                if (newName.startsWith('@') || newName.startsWith('$') || newName.startsWith('%')) {
                    newName = newName.mid(1);
                    if (newName.endsWith('%')) newName.chop(1);
                }
                if (!newName.isEmpty()) {
                    VariableManager* vm = VariableManager::instance();
                    QString varId = QUuid::createUuid().toString();
                    VariableDefinition* vd = new VariableDefinition(varId, newName, vm);
                    if (!vm->activeModule().isEmpty()) {
                        vd->setScope(VariableScope::Module);
                        vd->setScopeTarget(vm->activeModule());
                    } else if (!vm->activeCircuit().isEmpty()) {
                        vd->setScope(VariableScope::Circuit);
                        vd->setScopeTarget(vm->activeCircuit());
                    } else {
                        vd->setScope(VariableScope::Project);
                    }
                    vd->setDataType(DataType::Float);
                    vd->setDefaultValue(valEdit->text().trimmed());
                    vd->setCurrentValue(valEdit->text().trimmed());
                    vd->setDescription(descEdit->text().trimmed().isEmpty() ? "Created from properties panel" : descEdit->text().trimmed());
                    vm->registerVariable(vd);
                    vm->saveVariables();
                    vm->evaluateAllVariables();

                    if (node) {
                        node->setPropertyVariable(propKey, newName);
                        if (onPropertyChanged) {
                            onPropertyChanged(propKey, node->getProperty(propKey));
                        }
                        if (onRefreshRequested) {
                            onRefreshRequested();
                        }
                    }
                }
            }
        });

        menu.exec(varBtn->mapToGlobal(QPoint(0, varBtn->height())));
    });

    layout->addWidget(varBtn);
}
