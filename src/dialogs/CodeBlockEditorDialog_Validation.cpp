#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
#include "../compiler/CompilerNames.h"
#include "../compiler/ElementWriting.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "../compiler/CompilerLibrary.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QByteArray>
#include <QtCore/QVariantMap>

namespace {

const char* const kBlockName = "HDL_VALIDATE";

QJsonArray portsJson(const QVariantList& ports)
{
    QJsonArray written;
    for (const QVariant& port : ports) {
        const QVariantMap map = port.toMap();
        written.append(QJsonObject{{"name", map.value("name").toString()}, {"type", map.value("type").toString()}});
    }
    return written;
}

/** The variables that the code can use on this sheet or in this module, with their values */
QJsonObject variablesInScope(const VariableManager* project, const QString& activeCircuit, const QString& activeModule)
{
    QJsonObject values;
    if (!project) return values;
    for (const VariableDefinition* vd : project->getVisibleVariables(activeCircuit, activeModule)) {
        if (!vd || vd->name().isEmpty()) continue;
        const QJsonValue value = compilerValue(project->resolveVariableValue(vd->name(), activeCircuit, activeModule), vd->dataType());
        if (!value.isUndefined()) values[vd->name()] = value;
    }
    return values;
}

/** The names of the pins that a port has: one, or one for each element of an array */
QStringList pinsOf(const QString& name, const QString& type)
{
    const int open = type.indexOf('[');
    const int close = open < 0 ? -1 : type.indexOf(']', open);
    const int length = close < 0 ? 0 : type.mid(open + 1, close - open - 1).trimmed().toInt();
    if (length <= 0) return {name};
    QStringList pins;
    for (int i = 0; i < length; ++i) pins.append(QString("%1_%2").arg(name).arg(i));
    return pins;
}

/** A pin or register that gives an input of this type a value */
QJsonObject driverFor(const QString& type, int number)
{
    if (type.contains("bool")) return {{"type", "DIGITALINPUT"}, {"address", QString("%DIN%1").arg(number)}};
    if (type.contains("int")) return {{"type", "INTREGISTER"}, {"value", 0}};
    if (type.contains("complex")) return {{"type", "COMPLEXREGISTER"}, {"value", 0.0}};
    return {{"type", "ANALOGINPUT"}, {"channel", number}};
}

/** Wires something to each input of the block. Otherwise the compiler would warn that they aren't connected. */
void driveInputs(const QVariantList& inputs, QJsonArray& elements, QJsonArray& nets)
{
    int count = 0;
    for (const QVariant& input : inputs) {
        const QVariantMap map = input.toMap();
        const QString name = map.value("name").toString().trimmed();
        const QString type = map.value("type").toString().trimmed().toLower();
        if (name.isEmpty()) continue;
        for (const QString& pin : pinsOf(name, type)) {
            const QString driverName = QString("_vd_%1").arg(count++);
            QJsonObject driver = driverFor(type, count);
            driver["name"] = driverName;
            elements.append(driver);
            nets.append(QJsonObject{{"output", QJsonObject{{"name", driverName}, {"port", "out"}}},
                                    {"inputs", QJsonArray{QJsonObject{{"name", kBlockName}, {"port", pin}}}}});
        }
    }
}

/** A circuit with only the block in it */
QByteArray circuitWith(const QString& code, const QVariantList& inputs, const QVariantList& outputs, const QJsonObject& variables)
{
    QJsonArray elements{QJsonObject{{"name", kBlockName}, {"type", "HDL_BLOCK"}, {"code", code},
                                    {"inputs", portsJson(inputs)}, {"outputs", portsJson(outputs)}, {"variables", variables}}};
    QJsonArray nets;
    driveInputs(inputs, elements, nets);

    QJsonObject circuit{{"name", "ValidationTest"}, {"elements", elements}, {"nets", nets}};
    if (!variables.isEmpty()) circuit["variables"] = variables;
    return withCompilerNames(QJsonDocument(circuit).toJson(QJsonDocument::Compact));
}

/** What the user reads about a block that compiles */
QString successText(const le_compile_result_t& res, const QString& warnings, qsizetype variables)
{
    const QString note = variables > 0 ? QString(" [%1 scoped variable%2 bound]").arg(variables).arg(variables == 1 ? "" : "s") : QString();
    return QString(warnings.isEmpty() ? "Syntax valid: Lowers to %1 hardware instructions (%2 bytes binary)%3."
                                      : "Syntax valid with warnings: Lowers to %1 hardware instructions (%2 bytes binary)%3.\n")
        .arg(res.instruction_count).arg(res.binary_size).arg(note) + warnings;
}

} // namespace

bool CodeBlockEditorDialog::validateCodeSnippet(const QString& code,
                                                const QVariantList& inputs,
                                                const QVariantList& outputs,
                                                const QString& activeCircuit,
                                                const QString& activeModule,
                                                QString* outStatusText,
                                                bool* outHasWarnings,
                                                int* outInstructionCount,
                                                int* outBinarySize,
                                                const VariableManager* variables)
{
    // The caller can leave out what it doesn't need
    const auto report = [&](const QString& status, bool hasWarnings, int instructions, int bytes) {
        if (outStatusText) *outStatusText = status;
        if (outHasWarnings) *outHasWarnings = hasWarnings;
        if (outInstructionCount) *outInstructionCount = instructions;
        if (outBinarySize) *outBinarySize = bytes;
    };

    const QString src = code.trimmed();
    if (src.isEmpty()) {
        report("Code editor is empty.", false, 0, 0);
        return false;
    }

    const QJsonObject values = variablesInScope(variables, activeCircuit, activeModule);
    const QByteArray circuit = circuitWith(src, inputs, outputs, values);
    le_compiler_options_t opts = le_compiler_options_init(LE_OPT_NONE);
    opts.eliminate_dead_code = 0;
    std::shared_ptr<const CompilerLibrary> compiler;
    try {
        compiler = CompilerLibrary::current();
    } catch (const CompilerProblem& problem) {
        report("[ERROR] " + problem.text(), false, 0, 0);
        return false;
    }
    CompilerLibrary::Output output;
    const le_compile_result_t& res = output.result;
    const int rc = compiler->compile(circuit.constData(), nullptr, opts, output);

    const bool success = rc == 0 && res.success == 1;
    if (success) {
        const QString warnings = QString::fromUtf8(res.warnings).trimmed();
        report(successText(res, warnings, values.size()), !warnings.isEmpty(), res.instruction_count, static_cast<int>(res.binary_size));
    } else {
        const QString error = QString::fromUtf8(res.error_message);
        report(QString("[ERROR] Compilation error: %1").arg(error.isEmpty() ? "Unknown compilation error" : error), false, 0, 0);
    }
    compiler->freeResult(&output.result);
    return success;
}

void CodeBlockEditorDialog::showStatus(const QString& text, const char* role)
{
    m_statusLabel->setText(text);
    setRole(m_statusLabel, role);
}

void CodeBlockEditorDialog::onValidateCode()
{
    if (code().trimmed().isEmpty()) {
        m_checkTimer.stop();
        m_codeEditor->setProblems({});
        showStatus(tr("Code editor is empty."), "problem");
        return;
    }
    checkCode();
}

void CodeBlockEditorDialog::checkWhileTyping()
{
    if (code().trimmed().isEmpty()) {
        m_codeEditor->setProblems({});
        showStatus(tr("Write some code. Press Ctrl+Space to see what you can use."), "muted");
        return;
    }
    // The compiler unrolls loops, and the editor waits for it. That must not take longer than the pause between two keys.
    if (const double count = Hdl::expandedStatements(code()); count > 4096) {
        m_codeEditor->setProblems({});
        showStatus(tr("The loops unroll to about %L1 statements, so this code is checked only when you press F7.").arg(count, 0, 'f', 0), "muted");
        return;
    }
    checkCode();
}

void CodeBlockEditorDialog::checkCode()
{
    m_checkTimer.stop();
    const QString text = code();
    QString status;
    bool hasWarnings = false;
    const bool ok = validateCodeSnippet(text, inputs(), outputs(), m_activeCircuit, m_activeModule, &status, &hasWarnings, nullptr, nullptr, m_variables);

    status.remove(QLatin1String("Code block 'HDL_VALIDATE': ")); // the name that validateCodeSnippet() gives the block

    QVector<Hdl::Problem> problems;
    const QStringList lines = status.split('\n', Qt::SkipEmptyParts);
    for (qsizetype i = ok ? 1 : 0; i < lines.size(); ++i) { // the first line of a success isn't a problem
        QString message = lines[i].trimmed();
        for (const char* label : {"[ERROR]", "[WARNING]", "[NOTICE]", "Compilation error:"}) {
            if (message.startsWith(QLatin1String(label))) message = message.mid(qstrlen(label)).trimmed();
        }
        problems << Hdl::locate(text, message, !ok);
    }
    m_codeEditor->setProblems(problems);
    showStatus(status, !ok ? "problem" : hasWarnings ? "warning" : "success");
}

void CodeBlockEditorDialog::onFormatCode()
{
    QString error;
    if (!m_codeEditor->formatCode(&error)) showStatus(tr("Nothing was formatted. %1").arg(error), "warning");
    m_codeEditor->setFocus();
}
