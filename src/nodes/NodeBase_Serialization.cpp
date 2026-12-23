#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "NodeBase.h"
#include "NodePin.h"
#include "CustomNodeDefinition.h"
#include "../boards/BoardProfile.h"
#include "../Common.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QMap>
#include <QtCore/QString>

void NodeBase::writeForCompiler(QJsonObject& el, CircuitWriting& circuit) const
{
    // The compiler rejects names that it doesn't know, so only those that it has may go out.
    // Exceptions are the elements and properties that expandElements() rewrites.
    if (const CustomNodeDefinition* custom = circuit.board.findCustomNode(m_nodeType)) {
        el["type"] = "LE_CUSTOM";
        el["custom_type"] = custom->typeId;
        el["function_id"] = static_cast<int>(custom->functionId);
        return;
    }
    const ElementSpec* spec = ElementSpecs::find(m_nodeType);
    if (spec && !spec->make) {
        ElementSpecs::writeSettings(*spec, *this, el);
        return;
    }
    // An element with a class of its own writes its settings there
    el["type"] = m_nodeType.toUpper();
}
