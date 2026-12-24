#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../elements/LogicNodes.h"
#include "../nodes/NodeBase.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

/** A button that goes to the other end of a tag */
static QPushButton* linkButton(TagNode* tag, const TagNode::TagTargetInfo& target)
{
    auto* button = new QPushButton(QString("Go to: %1 (%2, %3)").arg(target.sheetName).arg(qRound(target.node->pos().x())).arg(qRound(target.node->pos().y())));
    button->setCursor(Qt::PointingHandCursor);
    button->setStyleSheet("text-align: left; padding: 3px 6px; font-size: 11px;");
    QObject::connect(button, &QPushButton::clicked, tag, [tag, target]() { emit tag->tagNavigationRequested(target.node); });
    return button;
}

void PropertiesPanel::addTagLinkRows(NodeBase* node)
{
    auto* tag = qobject_cast<TagNode*>(node);
    if (!tag) return;

    const bool sends = tag->isSender();
    const QList<TagNode::TagTargetInfo> targets = sends ? tag->findMatchingReceivers() : tag->findMatchingSenders();
    if (targets.isEmpty()) {
        QLabel* none = new QLabel(sends ? "No receivers linked" : "No publisher found");
        none->setStyleSheet(QString("color: %1; font-style: italic;").arg(ThemeManager::instance()->currentTheme().textSecondary.name()));
        addTableRow(sends ? "Linked Receivers" : "Publisher", none);
    } else if (sends) {
        QWidget* list = new QWidget();
        QVBoxLayout* layout = new QVBoxLayout(list);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(2);
        for (const TagNode::TagTargetInfo& receiver : targets) layout->addWidget(linkButton(tag, receiver));
        addTableRow(QString("Linked Receivers (%1)").arg(targets.size()), list);
    } else {
        addTableRow("Publisher", linkButton(tag, targets.first()));
    }
}
