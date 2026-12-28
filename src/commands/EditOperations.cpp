#include "stdafx.h"
#include "EditOperations.h"
#include "Command.h"
#include "ElementSettings.h"
#include "../elements/ElementSpec.h"
#include "../models/NodeGraph.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleNode.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeDefaultConfigurator.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableEvaluator.h"
#include "../variables/VariableManager.h"
#include <QtCore/QUuid>
#include <algorithm>

namespace {

EditPlace placeOf(Edit& edit, const QJsonObject& operation)
{
    return edit.project.place(operation["sheet"].toString().trimmed(), operation["module"].toString().trimmed());
}

NodeBase& elementOf(Edit& edit, const QJsonObject& operation)
{
    return *edit.project.element(operation["element"].toString(), placeOf(edit, operation));
}

/** Where an element is that has been found */
EditPlace placeOf(Edit& edit, const NodeBase& element)
{
    for (ModuleDefinition* module : edit.project.model().modules()) {
        if (module->graph() && module->graph() == element.graph()) return {module->graph(), module};
    }
    return {element.graph(), nullptr};
}

// --- Elements --------------------------------------------------------------------------------------------------------

/** Whether the module has the other one inside, at any depth */
bool contains(Edit& edit, const ModuleDefinition& module, const ModuleDefinition& other)
{
    if (&module == &other) return true;
    const QJsonArray nodes = module.internalGraph()["nodes"].toArray();
    return std::any_of(nodes.begin(), nodes.end(), [&](const QJsonValue& node) {
        const ModuleDefinition* inner = edit.project.model().getModule(node["module_id"].toString());
        return inner && contains(edit, *inner, other);
    });
}

NodeBase* newElement(Edit& edit, const QJsonObject& operation, const EditPlace& place)
{
    const QString type = operation["type"].toString().trimmed();
    const ElementSpec* spec = ElementSpecs::find(type);
    if (spec && spec->type == "Module") {
        if (!operation.contains("instance_of")) throw CommandError("A Module needs instance_of, the name of the module.");
        ModuleDefinition* module = edit.project.module(operation["instance_of"].toString());
        if (place.module && contains(edit, *module, *place.module)) throw CommandError(QString("%1 can't be inside itself.").arg(place.module->moduleName()));
        return new ModuleNode(module);
    }
    if (operation.contains("instance_of")) throw CommandError("Only the type Module takes instance_of.");
    if (NodeFactory::isPortNodeType(type) && !place.module) throw CommandError("Port Input and Port Output can only be inside a module.");
    if (!spec && !NodeFactory::instance()->isCustomNodeType(type)) throw CommandError(QString("There is no type \"%1\". The command types lists them.").arg(type));
    return NodeFactory::instance()->createNodeWithDefaults(type, edit.project.model().boardProfile(), &edit.project.model());
}

/** To the right of what it reads, or else below everything. It moves down until nothing is in the way */
QPointF freeSpot(const NodeBase& element)
{
    constexpr qreal Grid = 20, Gap = 20, Column = 100;
    const auto snapped = [](qreal value) { return std::ceil(value / Grid) * Grid; };
    QList<QRectF> others;
    QRectF all, sources;
    for (const NodeBase* each : element.graph()->nodes()) {
        if (each == &element) continue;
        all = all.united(each->sceneBoundingRect());
        if (!each->isNote()) others << each->sceneBoundingRect().adjusted(-Gap, -Gap, Gap, Gap);
    }
    for (const NodePin* pin : element.inputPins()) {
        for (const NodeConnection* wire : pin->connections()) {
            if (const NodeBase* source = wire->startPin() ? wire->startPin()->parentNode() : nullptr) sources = sources.united(source->sceneBoundingRect());
        }
    }
    if (all.isNull()) return {0, 0};
    QRectF spot(QPointF(), element.boundingRect().size());
    if (sources.isNull()) spot.moveTo(snapped(all.left()), snapped(all.bottom() + 2 * Gap));
    else spot.moveTo(snapped(sources.right() + Column), snapped(sources.top()));
    for (bool isFree = false; !isFree;) {
        isFree = true;
        for (const QRectF& other : others) {
            if (!other.intersects(spot)) continue;
            spot.moveTop(snapped(other.bottom() + 1));
            isFree = false;
        }
    }
    return spot.topLeft();
}

/** The mark for the list of events: the edge that it takes, or false */
void markForEvents(NodeBase& element, const QJsonValue& edge)
{
    const QString wanted = edge.toString().trimmed().toLower();
    if (edge.isBool() && !edge.toBool()) return element.setSerEnabled(false);
    if (!QStringList{"rising", "falling", "both"}.contains(wanted)) throw CommandError("list_of_events has to be rising, falling, both, or false.");
    element.setSerEnabled(true);
    element.setSerTrigger(wanted);
}

void markForRecorder(NodeBase& element, const QJsonArray& levels)
{
    int mask = 0;
    for (const QJsonValue& level : levels) {
        if (level.toInt() < 1 || level.toInt() > 3) throw CommandError("event_recorder_levels has to be a list of 1, 2, and 3. An empty one takes the element out.");
        mask |= 1 << (level.toInt() - 1);
    }
    element.setEventRecLevelsMask(uint8_t(mask));
}

/** What add and set have in common */
void giveSettings(Edit& edit, NodeBase& element, const QJsonObject& operation, const EditPlace& place)
{
    ElementSettings::setAll(element, operation["settings"].toObject(), place, edit.project.model().boardProfile());
    if (operation.contains("list_of_events")) markForEvents(element, operation["list_of_events"]);
    if (operation.contains("event_recorder_levels")) markForRecorder(element, operation["event_recorder_levels"].toArray());
    if (operation.contains("name")) ElementSettings::rename(element, operation["name"].toString()); // last, because some settings make a name too
}

/** Without an address, it has got the first free one, which can be after the last one of the board */
void checkPin(const NodeBase& element, const BoardProfile& board)
{
    PinKind kind = PinKind::DigitalInput;
    int index = 0;
    if (!element.isBoardPin() || !BoardProfile::parsePinAddress(element.getProperty("address").toString(), &kind, &index) || index < board.pinCount(kind)) return;
    throw CommandError(QString("The project uses every %1 of %2. Give the address of the one to use again. The command pins lists them.").arg(element.nodeType(), board.name()));
}

void add(Edit& edit, const QJsonObject& operation)
{
    EditPlace place = placeOf(edit, operation);
    if (!place) {
        const QList<NodeGraph*> sheets = edit.project.model().graphs();
        if (sheets.size() != 1) throw CommandError(QString("Say where, with sheet or module. The sheets are %1.").arg(edit.project.model().graphNames().join(", ")));
        place.graph = sheets.first();
    }
    if (operation.contains("x") != operation.contains("y")) throw CommandError("Give both x and y, or neither for a free place.");
    NodeBase* element = newElement(edit, operation, place);
    place.graph->addNode(element);
    edit.added << element;
    giveSettings(edit, *element, operation, place);
    checkPin(*element, edit.project.model().boardProfile());
    edit.project.tidy();

    const QJsonObject inputs = operation["inputs"].toObject(), outputs = operation["outputs"].toObject();
    const QString own = element->nodeId() + ".";
    for (auto it = inputs.begin(); it != inputs.end(); ++it) edit.project.connect(*edit.project.pin(it->toString(), PinType::Output, place), *edit.project.pin(own + it.key(), PinType::Input, place), false);
    for (auto it = outputs.begin(); it != outputs.end(); ++it) {
        for (const QJsonValue& target : it->isArray() ? it->toArray() : QJsonArray{*it})
            edit.project.connect(*edit.project.pin(own + it.key(), PinType::Output, place), *edit.project.pin(target.toString(), PinType::Input, place), operation["replace"].toBool());
    }
    element->setPos(operation.contains("x") ? QPointF(operation["x"].toDouble(), operation["y"].toDouble()) : freeSpot(*element));
}

void set(Edit& edit, const QJsonObject& operation)
{
    if (operation.size() == 2) throw CommandError("There is nothing to set.");
    NodeBase& element = elementOf(edit, operation);
    giveSettings(edit, element, operation, placeOf(edit, element));
}

void move(Edit& edit, const QJsonObject& operation) { elementOf(edit, operation).setPos(operation["x"].toDouble(), operation["y"].toDouble()); }
void remove(Edit& edit, const QJsonObject& operation) { edit.project.remove(elementOf(edit, operation)); }

// --- Wires -----------------------------------------------------------------------------------------------------------

void connect(Edit& edit, const QJsonObject& operation)
{
    const EditPlace place = placeOf(edit, operation);
    edit.project.connect(*edit.project.pin(operation["from"].toString(), PinType::Output, place), *edit.project.pin(operation["to"].toString(), PinType::Input, place), operation["replace"].toBool());
}

void disconnect(Edit& edit, const QJsonObject& operation)
{
    const NodePin* input = edit.project.pin(operation["to"].toString(), PinType::Input, placeOf(edit, operation));
    const QList<NodeConnection*> wires = input->connections();
    if (wires.isEmpty()) throw CommandError(QString("%1 has no wire.").arg(EditedProject::nameOf(*input)));
    qDeleteAll(wires);
}

// --- Sheets, modules, and pins ---------------------------------------------------------------------------------------

/** Throws if another sheet has it */
QString newSheetName(Edit& edit, const QJsonObject& operation, const NodeGraph* itself = nullptr)
{
    const QString name = operation["name"].toString().trimmed();
    for (const NodeGraph* each : edit.project.model().graphs()) {
        if (each != itself && each->name().compare(name, Qt::CaseInsensitive) == 0) throw CommandError(QString("There is a sheet \"%1\" already.").arg(name));
    }
    return name;
}

void addSheet(Edit& edit, const QJsonObject& operation) { edit.project.model().addGraph(new NodeGraph(newSheetName(edit, operation), &edit.project.model())); }

void renameSheet(Edit& edit, const QJsonObject& operation)
{
    NodeGraph* sheet = placeOf(edit, operation).graph;
    const QString before = sheet->name(), name = newSheetName(edit, operation, sheet);
    sheet->setName(name);
    edit.project.model().variables()->renameCircuit(before, name);
}

void removeSheet(Edit& edit, const QJsonObject& operation)
{
    if (edit.project.model().graphs().size() == 1) throw CommandError("A project needs at least one sheet.");
    edit.project.model().removeGraph(placeOf(edit, operation).graph);
}

void addModule(Edit& edit, const QJsonObject& operation)
{
    const QString name = operation["name"].toString().trimmed();
    if (edit.project.model().getModuleByName(name)) throw CommandError(QString("There is a module \"%1\" already.").arg(name));
    auto* module = new ModuleDefinition(QUuid::createUuid().toString(), name, &edit.project.model());
    module->setDescription(operation["description"].toString());
    edit.project.model().addModule(module);
}

void namePin(Edit& edit, const QJsonObject& operation)
{
    ProjectModel& project = edit.project.model();
    BoardProfile board = project.boardProfile();
    const QString address = BoardProfile::normalizeAddressKey(operation["address"].toString()), name = operation["name"].toString().trimmed();
    if (!board.hasPin(address)) throw CommandError(QString("%1 has no pin \"%2\".").arg(board.name(), address));
    QMap<QString, QString> names = project.pinAliases();
    for (auto it = names.begin(); it != names.end(); ++it) {
        if (it.key() != address && it->compare(name, Qt::CaseInsensitive) == 0) throw CommandError(QString("%1 is called %2 already.").arg(it.key(), *it));
    }
    if (name.isEmpty()) names.remove(address);
    else names[address] = name;
    project.setPinAliases(names);
    board.setPinAlias(address, name.isEmpty() ? board.getPinInfo(address).boardAlias : name);
    project.setBoardProfile(board);
    NodeDefaultConfigurator::nameBoardPins(&project, board);
}

// --- Variables -------------------------------------------------------------------------------------------------------

struct VariablePlace
{
    VariableScope scope = VariableScope::Project;
    QString target;
};

VariablePlace variablePlaceOf(const EditPlace& place, bool isParameter)
{
    if (isParameter && !place.module) throw CommandError("Only a module has parameters. Say which one, with module.");
    if (place.module) return {isParameter ? VariableScope::ModuleParameter : VariableScope::Module, place.module->moduleId()};
    if (place) return {VariableScope::Circuit, place.graph->name()};
    return {};
}

/** The one that belongs to this place itself. nullptr if there is none */
VariableDefinition* variableIn(const VariableManager& variables, const QString& name, const EditPlace& place)
{
    for (VariableDefinition* each : variables.getAllVariables()) {
        if (each->name().compare(name, Qt::CaseInsensitive) != 0) continue;
        const bool ofModule = each->scope() == VariableScope::Module || each->scope() == VariableScope::ModuleParameter;
        const QString target = place.module ? place.module->moduleId() : place ? place.graph->name() : QString();
        if (ofModule == bool(place.module) && (each->scope() == VariableScope::Circuit) == (place && !place.module) && (!place || each->scopeTarget().compare(target, Qt::CaseInsensitive) == 0)) return each;
    }
    return nullptr;
}

void setVariable(Edit& edit, const QJsonObject& operation)
{
    const EditPlace place = placeOf(edit, operation);
    VariableManager& variables = *edit.project.model().variables();
    const QString name = operation["name"].toString().trimmed();
    VariableDefinition* variable = variableIn(variables, name, place);
    if (!variable) {
        const VariablePlace where = variablePlaceOf(place, operation["parameter"].toBool());
        if (!operation.contains("value")) throw CommandError(QString("%1 is new, and needs a value.").arg(name));
        if (!VariableEvaluator::isValidIdentifier(name) || !variables.validateVariableName(name)) throw CommandError(QString("\"%1\" can't be the name of a variable. It needs letters, digits, and underscores, and can't start with a digit.").arg(name));
        if (!variables.isVariableNameAvailable(name, where.scope, where.target)) throw CommandError(QString("There is a variable \"%1\" already, in another place that would see this one too.").arg(name));
        variable = new VariableDefinition(QUuid::createUuid().toString(), name, &variables);
        variable->setScope(where.scope);
        variable->setScopeTarget(where.target);
        variable->setIsParameter(where.scope == VariableScope::ModuleParameter);
        variable->setDataType(DataType::Float);
        variable->setDefaultValue(0.0);
        variables.registerVariable(variable);
    } else if (operation.contains("parameter") && operation["parameter"].toBool() != variable->isParameter()) {
        throw CommandError(QString("%1 is there already, and %2 a parameter.").arg(name, variable->isParameter() ? "is" : "isn't"));
    }
    if (operation.contains("value")) variable->setDefaultValue(operation["value"].toVariant());
    if (operation.contains("description")) variable->setDescription(operation["description"].toString());
    variables.evaluateAllVariables();
}

void removeVariable(Edit& edit, const QJsonObject& operation)
{
    const EditPlace place = placeOf(edit, operation);
    VariableManager& variables = *edit.project.model().variables();
    const VariableDefinition* variable = variableIn(variables, operation["name"].toString().trimmed(), place);
    if (!variable) throw CommandError(QString("There is no variable \"%1\" %2.").arg(operation["name"].toString(), place ? "that belongs to " + place.name() : QString("of the whole project. For one of a sheet or a module, name that too")));
    variables.unregisterVariable(variable->variableId());
}

// --- The table -------------------------------------------------------------------------------------------------------

const QList<EditOperation>& table()
{
    static const QList<EditOperation> all{
        {"add", "Adds an element. Without x and y it finds a free place beside its inputs", {"type"}, {"sheet", "module", "name", "settings", "inputs", "outputs", "replace", "instance_of", "list_of_events", "event_recorder_levels", "x", "y"}, add},
        {"set", "Changes settings, the name, or the marks for the recorders", {"element"}, {"sheet", "module", "name", "settings", "list_of_events", "event_recorder_levels"}, set},
        {"move", "Moves an element on its sheet", {"element", "x", "y"}, {"sheet", "module"}, move},
        {"remove", "Removes an element and its wires", {"element"}, {"sheet", "module"}, remove},
        {"connect", "Wires an output to an input on the same sheet. Between sheets, use two tags of one name", {"from", "to"}, {"sheet", "module", "replace"}, connect},
        {"disconnect", "Removes the wire of an input", {"to"}, {"sheet", "module"}, disconnect},
        {"add_sheet", "Adds an empty sheet", {"name"}, {}, addSheet},
        {"rename_sheet", "Renames a sheet", {"sheet", "name"}, {}, renameSheet},
        {"remove_sheet", "Removes a sheet with all that is on it", {"sheet"}, {}, removeSheet},
        {"set_variable", "Changes a variable, or makes it: for the whole project, or for a sheet or module", {"name"}, {"value", "description", "sheet", "module", "parameter"}, setVariable},
        {"remove_variable", "Removes a variable that nothing uses", {"name"}, {"sheet", "module"}, removeVariable},
        {"name_pin", "Names an input or output of the board", {"address", "name"}, {}, namePin},
        {"add_module", "Adds an empty module. Its pins are the elements PortInput and PortOutput inside it", {"name"}, {"description"}, addModule},
    };
    return all;
}

struct Field
{
    QString name;
    QStringList types;
    QString help;
};

const QList<Field>& fields()
{
    static const QList<Field> all{
        {"element", {"string"}, "Name or id of an element, as elements lists it"},
        {"type", {"string"}, "Type of the new element, as types lists it"},
        {"sheet", {"string"}, "Name of the sheet"},
        {"module", {"string"}, "Name of the module, to work inside it"},
        {"name", {"string"}, "The name to give, or that of the variable"},
        {"settings", {"object"}, "Settings by key. A value can be \"@NAME\" for a variable, or null for what a new element has"},
        {"inputs", {"object"}, "By input, the output to wire to it: {\"IN\": \"Element.Q\"}"},
        {"outputs", {"object"}, "By output, the input or list of inputs to wire it to: {\"Q\": \"Element.IN\"}"},
        {"from", {"string"}, "The output, as \"Element.Q\""},
        {"to", {"string"}, "The input, as \"Element.IN\""},
        {"replace", {"boolean"}, "Take the place of a wire that an input already has"},
        {"instance_of", {"string"}, "For the type Module: the name of the module"},
        {"list_of_events", {"string", "boolean"}, "Put its changes into the list of events: rising, falling, both, or false"},
        {"event_recorder_levels", {"array"}, "The levels of the event recorder that record it: 1, 2, 3"},
        {"x", {"number"}, "Place from the left. The grid is 20"},
        {"y", {"number"}, "Place from the top"},
        {"value", {"string", "number"}, "A number, or an equation with other variables, such as \"1.8 * I_LOAD\""},
        {"description", {"string"}, "What it is for"},
        {"parameter", {"boolean"}, "A new variable of a module that each instance can set"},
        {"address", {"string"}, "Address of the pin, such as %DIN0"},
    };
    return all;
}

QString typeOf(const QJsonValue& value)
{
    return value.isString() ? "string" : value.isBool() ? "boolean" : value.isDouble() ? "number" : value.isObject() ? "object" : value.isArray() ? "array" : "null";
}

void check(const EditOperation& kind, const QJsonObject& operation)
{
    for (auto it = operation.begin(); it != operation.end(); ++it) {
        if (it.key() == "do") continue;
        if (!kind.needs.contains(it.key()) && !kind.takes.contains(it.key())) throw CommandError(QString("It doesn't take \"%1\". It takes %2.").arg(it.key(), (kind.needs + kind.takes).join(", ")));
        const auto field = std::find_if(fields().begin(), fields().end(), [&](const Field& each) { return each.name == it.key(); });
        if (!field->types.contains(typeOf(*it))) throw CommandError(QString("\"%1\" has to be of the type %2.").arg(it.key(), field->types.join(" or ")));
    }
    const bool canBeEmpty = kind.name == "name_pin"; // the name of the board, then
    for (const QString& need : kind.needs) {
        if (!operation.contains(need) || (operation[need].isString() && operation[need].toString().trimmed().isEmpty() && !(canBeEmpty && need == "name"))) throw CommandError(QString("\"%1\" is missing.").arg(need));
    }
}

} // namespace

void EditOperations::run(Edit& edit, const QJsonArray& operations)
{
    for (qsizetype i = 0; i < operations.size(); ++i) {
        const QJsonObject operation = operations[i].toObject();
        const QString name = operation["do"].toString();
        try {
            const auto kind = std::find_if(table().begin(), table().end(), [&](const EditOperation& each) { return each.name == name; });
            if (kind == table().end()) {
                QStringList names;
                for (const EditOperation& each : table()) names << each.name;
                throw CommandError(QString("\"do\" has to be one of %1.").arg(names.join(", ")));
            }
            check(*kind, operation);
            if (edit.firstPlace.isEmpty()) edit.firstPlace = placeOf(edit, operation).name();
            kind->run(edit, operation);
            edit.project.tidy();
        } catch (const CommandError& error) {
            throw CommandError(QString("Operation %1%2: %3 Nothing was changed.").arg(i + 1).arg(name.isEmpty() ? QString() : " (" + name + ")", error.text()));
        }
    }
}

QString EditOperations::help()
{
    QString text = "The operations are a list in JSON, in a file or as it is:\n\n"
                   "  [{\"do\": \"add\", \"type\": \"TON\", \"sheet\": \"Main\", \"name\": \"Delay\", \"settings\": {\"preset_ms\": 500}}]\n\n";
    for (const EditOperation& each : table()) {
        QStringList takes;
        for (const QString& field : each.takes) takes << "[" + field + "]";
        text += QString("  %1 %2\n  %3 %4.\n").arg(each.name, -15).arg((each.needs + takes).join(" ")).arg("", -15).arg(each.help);
    }
    text += "\n";
    for (const Field& each : fields()) text += QString("  %1 %2.\n").arg(each.name, -21).arg(each.help);
    return text;
}

QJsonObject EditOperations::schema()
{
    QJsonArray names;
    QStringList lines;
    for (const EditOperation& each : table()) {
        names.append(each.name);
        lines << QString("%1: %2. Needs %3%4.").arg(each.name, each.help, each.needs.join(", "), each.takes.isEmpty() ? QString() : ". Takes " + each.takes.join(", "));
    }
    QJsonObject properties{{"do", QJsonObject{{"type", "string"}, {"enum", names}, {"description", lines.join('\n')}}}};
    for (const Field& each : fields()) {
        QJsonObject type{{"type", each.types.size() == 1 ? QJsonValue(each.types.first()) : QJsonValue(QJsonArray::fromStringList(each.types))}, {"description", each.help}};
        if (each.types.first() == "array") type["items"] = QJsonObject{{"type", "integer"}};
        properties[each.name] = type;
    }
    return {{"type", "object"}, {"properties", properties}, {"required", QJsonArray{"do"}}, {"additionalProperties", false}};
}
