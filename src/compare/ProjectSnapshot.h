#pragma once

#include "../boards/BoardProfile.h"
#include "../circuit/ElementData.h"
#include <QtCore/QHash>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QStringList>

/** The code of a block as the compiler reads it: without comments and white space */
QStringList codeWords(const QString& code);

/** An element as a project keeps it. Its variables are those of its own project, not of the one that is open */
class SnapshotElement : public ElementData
{
public:
    explicit SnapshotElement(const QJsonObject& saved);

    QVariant getProperty(const QString& name, const QVariant& defaultValue = QVariant()) const override;

    /** The name that people gave it, or else what it stands for: the name of its tag or port, its address, its title */
    QString label() const;
    bool isTag() const { return m_nodeType.endsWith("Tag"); }
    bool receives() const { return getProperty("direction").toString().compare("send", Qt::CaseInsensitive) != 0; }
    bool isModule() const { return m_nodeType == "Module"; }
    /** An input or output of the board. Its name is the one that the project or the board gives the pin */
    bool isBoardPin() const;
    void takePinName(const QMap<QString, QString>& pinNames);
    /** A region with its note: nothing for the relay */
    bool isNote() const { return m_nodeType == "REGION"; }

    QString sheet;
    QString instanceOf;        // id of its module
    QPointF position;
    QStringList inputs;
    QHash<QString, QVariant> variableValues; // of the settings that take theirs from a variable
};

/** From an output to an input, by the places of the elements in the list */
struct SnapshotWire
{
    int from = -1;
    QString output;
    int to = -1;
    QString input;
};

struct SnapshotCircuit
{
    QList<SnapshotElement> elements;
    QList<SnapshotWire> wires;

    void add(const QJsonObject& graph, const QString& sheet);
};

struct SnapshotVariable
{
    QString id, name, description;
    QString scope;             // "Project", "Circuit", "Module", or "ModuleParameter"
    QString target;            // the sheet, or the id of the module
    QString expression;        // as it was entered
    QString value;             // what it comes to

    bool inModule() const { return scope.startsWith("Module"); }
    /** Whether its expression has this name in it */
    bool names(const QString& variable) const;
};

struct SnapshotModule
{
    QString id, name, description;
    SnapshotCircuit circuit;
    bool used = false;         // on a sheet, or in a module that is
};

/**
 * A project as it is saved, as plain data to compare. Reading one doesn't open it: the open project, its variables, and
 * the elements of its board stay as they are.
 */
class ProjectSnapshot
{
public:
    /** From what JsonSerializer makes of a project */
    static ProjectSnapshot fromJson(const QJsonObject& saved);
    /** From a project file. If it can't be read, isValid() is false and error says why */
    static ProjectSnapshot fromFile(const QString& path, QString* error = nullptr);

    bool isValid() const { return m_valid; }
    const SnapshotModule* module(const QString& id) const;
    /** The variable that a name means on a sheet or in a module, or nullptr */
    const SnapshotVariable* variable(const QString& name, const QString& sheet, const QString& moduleId) const;

    QString name;
    QString file;              // without its folder
    QDateTime modified;
    QJsonObject info;          // name, scan rate, and so on
    BoardProfile board{QString()};
    QMap<QString, QString> pinNames;
    QMap<QString, int> pinDebounces;
    QJsonObject eventRecorder, ser;
    QStringList sheets;
    SnapshotCircuit circuit;   // of all sheets
    QList<SnapshotModule> modules;
    QList<SnapshotVariable> variables;

private:
    void readBoard(const QJsonObject& saved);
    void readModules(const QJsonArray& saved);
    void readVariables(const QJsonObject& saved);
    void giveVariableValues(SnapshotCircuit& circuit, const QString& moduleId) const;

    bool m_valid = false;
};
