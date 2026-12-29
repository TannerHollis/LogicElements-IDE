#include "stdafx.h"
#include "HelpController.h"
#include "../Version.h"
#include "../utils/HelpManager.h"
#include "../nodes/NodeBase.h"
#include "../widgets/Messages.h"
#include <QtWidgets/QWidget>
#include <QtWidgets/QGraphicsItem>

HelpController::HelpController(QWidget* parentWidget, QObject* parent)
    : QObject(parent ? parent : parentWidget)
    , m_parentWidget(parentWidget)
{
}

void HelpController::openGuide(const QString& guideFileName)
{
    HelpManager::openGuide(guideFileName, m_parentWidget);
}

void HelpController::openContextualDoc(NodeBase* currentNode, const QList<QGraphicsItem*>& selectedItems)
{
    if (currentNode) {
        HelpManager::openElementDoc(currentNode->nodeType(), m_parentWidget);
        return;
    }

    for (QGraphicsItem* item : selectedItems) {
        if (NodeBase* node = dynamic_cast<NodeBase*>(item)) {
            HelpManager::openElementDoc(node->nodeType(), m_parentWidget);
            return;
        }
    }

    HelpManager::openGuide("USER_MANUAL.md", m_parentWidget);
}

void HelpController::openGuideOnTheWeb()
{
    HelpManager::openOnTheWeb();
}

void HelpController::showAboutDialog()
{
    Messages::about(m_parentWidget, "About LogicElements",
        "<h3>LogicElements PLC CAD & Runtime</h3>"
        "<p><b>Version " LOGICELEMENTS_IDE_VERSION "</b></p>"
        "<p>A deterministic, real-time logic execution runtime and visual CAD environment "
        "designed for embedded microcontrollers (RP2040, RP2350, STM32, ESP32).</p>"
        "<p>Includes offline documentation, rich element tooltips, "
        "ANSI/IEEE power protection relays (ANSI 51, 87, 21), and DSP filters.</p>"
        "<p>This is an early version. The protection elements aren't certified. Before a circuit controls or protects "
        "real equipment, test it on the bench, and keep an independent protection in place.</p>"
    );
}
