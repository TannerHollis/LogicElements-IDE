#include "stdafx.h"
#include "ProjectSnapshot.h"
#include "../dialogs/HdlLanguage.h"
#include "../elements/ElementSpec.h"
#include "../variables/VariableEvaluator.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QRegularExpression>

static QString tr(const char* text) { return QCoreApplication::translate("ProjectSnapshot", text); }

// --- Elements -------------------------------------------------------------------------------------------------------

QStringList codeWords(const QString& code)
{
    QStringList words;
    for (const Hdl::Token& token : Hdl::tokenize(code)) {
        if (!token.isComment()) words << token.text;
    }
    return words;
}

/** The type as a node has it now, for one that an older project calls otherwise */
static QString typeNow(const QString& type)
{
    const ElementSpec* spec = ElementSpecs::find(type);
    if (!spec) return type;
    return spec->nodeType.isEmpty() ? spec->type : spec->nodeType;
}

SnapshotElement::SnapshotElement(const QJsonObject& saved)
    : ElementData(typeNow(saved["type"].toString()), saved["id"].toString(), saved["title"].toString())
{
    const QJsonObject at = saved["position"].toObject();
    position = QPointF(at["x"].toDouble(), at["y"].toDouble());

    const QJsonObject settings = saved["properties"].toObject();
    for (auto it = settings.begin(); it != settings.end(); ++it) {
        if (it.key().startsWith('_')) continue; // worked out while compiling
        const bool address = it.key() == "address" && it->isString();
        storeProperty(it.key(), address ? QVariant(BoardProfile::normalizeAddressKey(it->toString())) : it->toVariant());
    }
    if (isModule()) {
        instanceOf = saved["module_id"].toString(settings["module_id"].toString());
        m_properties.remove("module_id");
        const QJsonObject parameters = saved["instance_overrides"].toObject();
        for (auto it = parameters.begin(); it != parameters.end(); ++it) storeProperty(it.key(), it->toVariant());
    }
    const QJsonObject bindings = saved["variable_bindings"].toObject();
    for (auto it = bindings.begin(); it != bindings.end(); ++it) m_propertyVariables[it.key()] = it->toString();

    // A setting under the name that it has now
    if (const ElementSpec* spec = ElementSpecs::find(m_nodeType)) {
        for (const SettingSpec& setting : spec->settings) {
            for (const QString& old : setting.oldKeys) {
                if (!m_properties.contains(old)) continue;
                const QVariant value = m_properties.take(old);
                if (!m_properties.contains(setting.key)) m_properties[setting.key] = value;
                if (m_propertyVariables.contains(old)) m_propertyVariables.insert(setting.key, m_propertyVariables.take(old));
            }
        }
    }

    for (const QJsonValue& pin : saved["pins"].toArray()) {
        if (pin["type"].toString() == "input") inputs << pin["name"].toString();
    }
}

QVariant SnapshotElement::getProperty(const QString& name, const QVariant& defaultValue) const
{
    const auto fromVariable = variableValues.constFind(name);
    if (fromVariable != variableValues.constEnd()) return *fromVariable;
    const QVariant raw = getRawProperty(name);
    return raw.isValid() ? raw : defaultValue;
}

bool SnapshotElement::isBoardPin() const
{
    static const QSet<QString> types{"DigitalInput", "DigitalOutput", "AnalogInput", "AnalogOutput"};
    return types.contains(m_nodeType);
}

void SnapshotElement::takePinName(const QMap<QString, QString>& pinNames)
{
    if (!m_properties.contains("address") && m_properties.contains("channel")) {
        m_properties["address"] = BoardProfile::pinAddress(m_nodeType == "AnalogInput" ? PinKind::AnalogInput : PinKind::AnalogOutput, m_properties["channel"].toInt());
    }
    const QString address = m_properties.value("address").toString();
    m_properties["alias"] = pinNames.value(address);
    m_title = label();
}

QString SnapshotElement::label() const
{
    for (const char* key : {"alias", "tag_name", "port_name"}) {
        const QString name = getRawProperty(key).toString().trimmed();
        if (!name.isEmpty()) return name;
    }
    if (isNote()) return getRawProperty("subtitle").toString().trimmed();
    const QString address = getRawProperty("address").toString().trimmed();
    if (!address.isEmpty()) return address;
    return title().trimmed().isEmpty() ? nodeType() : title().trimmed();
}

void SnapshotCircuit::add(const QJsonObject& graph, const QString& sheet)
{
    QHash<QString, int> places;
    QHash<QString, QStringList> outputs;
    for (const QJsonValue& node : graph["nodes"].toArray()) {
        SnapshotElement element(node.toObject());
        element.sheet = sheet;
        places.insert(element.nodeId(), int(elements.size()));
        for (const QJsonValue& pin : node["pins"].toArray()) {
            if (pin["type"].toString() == "output") outputs[element.nodeId()] << pin["name"].toString();
        }
        elements.append(element);
    }
    for (const QJsonValue& value : graph["connections"].toArray()) {
        QString from = value["fromNodeId"].toString(), output = value["fromPinName"].toString();
        QString to = value["toNodeId"].toString(), input = value["toPinName"].toString();
        if (!places.contains(from) || !places.contains(to)) continue;
        // It can be drawn from either end
        const bool backward = !outputs[from].contains(output) && outputs[to].contains(input);
        if (backward) {
            std::swap(from, to);
            std::swap(output, input);
        }
        wires.append({places[from], output, places[to], input});
    }
}

// --- The project ----------------------------------------------------------------------------------------------------

ProjectSnapshot ProjectSnapshot::fromFile(const QString& path, QString* error)
{
    const auto fail = [&](const QString& why) {
        if (error) *error = why;
        return ProjectSnapshot();
    };
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) return fail(tr("The file can't be opened: %1").arg(in.errorString()));
    QJsonParseError parsing;
    const QJsonDocument document = QJsonDocument::fromJson(in.readAll(), &parsing);
    if (!document.isObject()) return fail(tr("This isn't a project file: %1").arg(parsing.errorString()));
    ProjectSnapshot project = fromJson(document.object());
    if (!project.isValid()) return fail(tr("This isn't a project file: it has no sheets."));
    project.file = QFileInfo(path).fileName();
    if (project.name.isEmpty()) project.name = QFileInfo(path).completeBaseName();
    return project;
}

ProjectSnapshot ProjectSnapshot::fromJson(const QJsonObject& saved)
{
    ProjectSnapshot project;
    if (!saved["graphs"].isArray()) return project;
    project.m_valid = true;
    project.info = saved["project"].toObject();
    project.name = project.info["name"].toString().trimmed();
    project.modified = QDateTime::fromString(project.info["modifiedDate"].toString(), Qt::ISODate);
    project.eventRecorder = saved["event_recorder"].toObject();
    project.ser = saved["ser"].toObject();
    project.readBoard(saved);
    for (const QJsonValue& graph : saved["graphs"].toArray()) {
        project.sheets << graph["name"].toString();
        project.circuit.add(graph.toObject(), project.sheets.last());
    }
    project.readModules(saved["modules"].toArray());
    project.readVariables(saved);
    for (SnapshotElement& element : project.circuit.elements) {
        if (element.isBoardPin()) element.takePinName(project.pinNames); // as opening the project does
    }
    project.giveVariableValues(project.circuit, {});
    for (SnapshotModule& module : project.modules) project.giveVariableValues(module.circuit, module.id);
    return project;
}

void ProjectSnapshot::readBoard(const QJsonObject& saved)
{
    if (saved["board_profile"].isObject()) board = BoardProfile::fromJson(saved["board_profile"].toObject());
    if (board.name().trimmed().isEmpty()) {
        const QString target = info["targetDevice"].toString().trimmed();
        if (!BoardProfile::findByName(target, board)) board.setName(target);
    }
    // The names and times of the pins, whether the project gives them or the board
    for (const auto& pins : {board.inputPins(), board.outputPins(), board.analogPins(), board.analogOutputPins()}) {
        for (auto it = pins.begin(); it != pins.end(); ++it) {
            if (!it->alias.isEmpty()) pinNames[it.key()] = it->alias;
        }
    }
    for (auto it = board.inputPins().begin(); it != board.inputPins().end(); ++it) pinDebounces[it.key()] = it->debounceMs;
    const QJsonObject names = saved["pin_aliases"].toObject();
    for (auto it = names.begin(); it != names.end(); ++it) pinNames[BoardProfile::normalizeAddressKey(it.key())] = it->toString();
    const QJsonObject times = saved["pin_debounces"].toObject();
    for (auto it = times.begin(); it != times.end(); ++it) pinDebounces[BoardProfile::normalizeAddressKey(it.key())] = it->toInt();
}

void ProjectSnapshot::readModules(const QJsonArray& saved)
{
    for (const QJsonValue& value : saved) {
        SnapshotModule module;
        module.id = value["moduleId"].toString();
        module.name = value["moduleName"].toString();
        module.description = value["description"].toString();
        module.circuit.add(value["internalGraph"].toObject(), {});
        modules.append(module);
    }
    // Which ones the sheets use, and those inside them
    QList<const SnapshotCircuit*> toVisit{&circuit};
    while (!toVisit.isEmpty()) {
        const SnapshotCircuit* visited = toVisit.takeLast();
        for (const SnapshotElement& element : visited->elements) {
            if (!element.isModule()) continue;
            for (SnapshotModule& module : modules) {
                if (module.id != element.instanceOf || module.used) continue;
                module.used = true;
                toVisit << &module.circuit;
            }
        }
    }
}

const SnapshotModule* ProjectSnapshot::module(const QString& id) const
{
    for (const SnapshotModule& module : modules) {
        if (module.id == id) return &module;
    }
    return nullptr;
}

// --- Variables ------------------------------------------------------------------------------------------------------

bool SnapshotVariable::names(const QString& variable) const
{
    return QRegularExpression("(?<![A-Za-z0-9_])" + QRegularExpression::escape(variable) + "(?![A-Za-z0-9_])", QRegularExpression::CaseInsensitiveOption).match(expression).hasMatch();
}

/** What two variables have in common if one can use the other: project, or the same sheet or module */
static bool canSee(const SnapshotVariable& variable, const QString& sheet, const QString& moduleId)
{
    if (variable.scope == "Circuit") return moduleId.isEmpty() && variable.target.compare(sheet, Qt::CaseInsensitive) == 0;
    if (variable.inModule()) return variable.target.compare(moduleId, Qt::CaseInsensitive) == 0;
    return true;
}

void ProjectSnapshot::readVariables(const QJsonObject& saved)
{
    static const QStringList scopes{"Project", "Circuit", "Module", "ModuleParameter"};
    QSet<QString> known;
    const auto read = [&](const QJsonArray& list, const QString& moduleId, const QString& moduleScope) {
        for (const QJsonValue& value : list) {
            SnapshotVariable variable;
            variable.id = value["variableId"].toString();
            variable.name = value["name"].toString();
            variable.description = value["description"].toString();
            variable.scope = value["scope"].isString() ? value["scope"].toString() : scopes.value(value["scope"].toInt(value["scope_int"].toInt()), "Project");
            if (value["isParameter"].toBool() || value["is_parameter"].toBool()) variable.scope = "ModuleParameter";
            variable.target = value["scopeTarget"].toString(value["scope_target"].toString());
            if (!moduleId.isEmpty()) {
                variable.scope = moduleScope;
                variable.target = moduleId;
            }
            const QVariant entered = value["defaultValue"].toVariant();
            variable.expression = entered.typeId() == QMetaType::Double ? QString::number(entered.toDouble(), 'g', 12) : entered.toString().trimmed();
            // A module lists its own, and the project lists them again
            const QString key = QStringList{variable.scope, variable.target, variable.name}.join('|').toLower();
            if (variable.name.isEmpty() || known.contains(key)) continue;
            known.insert(key);
            variables.append(variable);
        }
    };
    read(saved["variables"].toArray(), {}, {});
    for (const QJsonValue& module : saved["modules"].toArray()) {
        read(module["parameters"].toArray(), module["moduleId"].toString(), "ModuleParameter");
        read(module["variables"].toArray(), module["moduleId"].toString(), "Module");
    }

    // What they come to, each place with the variables that can be seen there
    QMap<QString, QList<int>> places;
    for (int i = 0; i < variables.size(); ++i) places[variables[i].scope == "Circuit" ? "c" + variables[i].target : variables[i].inModule() ? "m" + variables[i].target : QString()] << i;
    for (auto place = places.begin(); place != places.end(); ++place) {
        const QString sheet = place.key().startsWith('c') ? place.key().mid(1) : QString();
        const QString moduleId = place.key().startsWith('m') ? place.key().mid(1) : QString();
        QMap<QString, QString> expressions;
        for (const bool own : {false, true}) { // its own last, so that they win over one of the project with the same name
            for (const SnapshotVariable& variable : variables) {
                const bool wide = variable.scope != "Circuit" && !variable.inModule();
                if (wide != own && canSee(variable, sheet, moduleId)) expressions[variable.name] = variable.expression;
            }
        }
        const auto results = VariableEvaluator::evaluateAll(expressions);
        for (int i : *place) {
            const VariableEvalResult result = results.value(variables[i].name);
            variables[i].value = result.isValid ? QString::number(result.numericValue, 'g', 10) : variables[i].expression;
        }
    }
}

const SnapshotVariable* ProjectSnapshot::variable(const QString& name, const QString& sheet, const QString& moduleId) const
{
    const SnapshotVariable* found = nullptr;
    for (const SnapshotVariable& variable : variables) {
        if (variable.name.compare(name, Qt::CaseInsensitive) != 0 || !canSee(variable, sheet, moduleId)) continue;
        if (!found || found->scope == "Project") found = &variable;
    }
    return found;
}

void ProjectSnapshot::giveVariableValues(SnapshotCircuit& circuit, const QString& moduleId) const
{
    for (SnapshotElement& element : circuit.elements) {
        const QMap<QString, QString> bindings = element.propertyVariableBindings();
        for (auto it = bindings.begin(); it != bindings.end(); ++it) {
            const QString name = it->startsWith('@') || it->startsWith('$') ? it->mid(1) : *it;
            if (const SnapshotVariable* source = variable(name, element.sheet, moduleId)) element.variableValues[it.key()] = source->value;
        }
    }
}
