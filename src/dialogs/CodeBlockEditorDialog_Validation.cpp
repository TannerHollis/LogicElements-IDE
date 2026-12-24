#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
#include "../compiler/CompilerNames.h"
#include "../styles/ThemeManager.h"
#include "../variables/VariableManager.h"
#include "../variables/VariableDefinition.h"
#include "le_compiler.h"
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QByteArray>
#include <QtCore/QVariantMap>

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
    QString src = code.trimmed();
    if (src.isEmpty()) {
        if (outStatusText) *outStatusText = "Code editor is empty.";
        if (outHasWarnings) *outHasWarnings = false;
        if (outInstructionCount) *outInstructionCount = 0;
        if (outBinarySize) *outBinarySize = 0;
        return false;
    }

    QJsonObject cbEl;
    cbEl["name"] = "HDL_VALIDATE";
    cbEl["type"] = "HDL_BLOCK";
    cbEl["code"] = src;

    QJsonArray inArr;
    for (const auto& item : inputs) {
        QVariantMap m = item.toMap();
        QJsonObject o;
        o["name"] = m.value("name").toString();
        o["type"] = m.value("type").toString();
        inArr.append(o);
    }
    cbEl["inputs"] = inArr;

    QJsonArray outArr;
    for (const auto& item : outputs) {
        QVariantMap m = item.toMap();
        QJsonObject o;
        o["name"] = m.value("name").toString();
        o["type"] = m.value("type").toString();
        outArr.append(o);
    }
    cbEl["outputs"] = outArr;

    // Attach in-scope variables to validation document and element
    QJsonObject docVars;
    int varCount = 0;
    if (variables) {
        for (VariableDefinition* vd : variables->getVisibleVariables(activeCircuit, activeModule)) {
            if (vd && !vd->name().isEmpty()) {
                QVariant val = variables->resolveVariableValue(vd->name(), activeCircuit, activeModule);
                if (vd->dataType() == DataType::Boolean || val.typeId() == QMetaType::Bool) {
                    docVars[vd->name()] = val.toBool() ? 1 : 0;
                } else if (val.typeId() == QMetaType::Double || val.typeId() == QMetaType::Float) {
                    docVars[vd->name()] = val.toDouble();
                } else if (val.typeId() == QMetaType::Int || val.typeId() == QMetaType::LongLong) {
                    docVars[vd->name()] = val.toInt();
                } else {
                    bool ok = false;
                    double d = val.toString().toDouble(&ok);
                    if (ok && !val.toString().contains('.')) docVars[vd->name()] = static_cast<int>(d);
                    else if (ok) docVars[vd->name()] = d;
                    else docVars[vd->name()] = val.toString();
                }
                varCount++;
            }
        }
    }
    cbEl["variables"] = docVars;

    QJsonObject doc;
    doc["name"] = "ValidationTest";
    QJsonArray elems;
    elems.append(cbEl);
    QJsonArray nets;

    // Provide virtual drivers for declared input pins so standalone validation
    // does not generate false-positive 0-input or unconnected warnings.
    int drvIdx = 0;
    for (const auto& item : inputs) {
        QVariantMap m = item.toMap();
        QString inName = m.value("name").toString().trimmed();
        QString inType = m.value("type").toString().trimmed().toLower();
        if (inName.isEmpty()) continue;

        int arrLen = 0;
        int bpos = inType.indexOf('[');
        if (bpos != -1) {
            int ep = inType.indexOf(']', bpos);
            if (ep != -1) {
                arrLen = inType.mid(bpos + 1, ep - bpos - 1).trimmed().toInt();
            }
        }

        auto addDriver = [&](const QString& portName, const QString& typeStr) {
            QString drvName = QString("_vd_%1").arg(drvIdx++);
            QJsonObject drv;
            drv["name"] = drvName;
            if (typeStr.contains("bool")) {
                drv["type"] = "DIGITALINPUT";
                drv["address"] = QString("%DIN%1").arg(drvIdx);
            } else if (typeStr.contains("int")) {
                drv["type"] = "INTREGISTER";
                drv["value"] = 0;
            } else if (typeStr.contains("complex")) {
                drv["type"] = "COMPLEXREGISTER";
                drv["value"] = 0.0;
            } else {
                drv["type"] = "ANALOGINPUT";
                drv["channel"] = drvIdx;
            }
            elems.append(drv);

            QJsonObject net;
            QJsonObject outObj;
            outObj["name"] = drvName;
            outObj["port"] = "out";
            net["output"] = outObj;

            QJsonArray inList;
            QJsonObject inTarget;
            inTarget["name"] = "HDL_VALIDATE";
            inTarget["port"] = portName;
            inList.append(inTarget);
            net["inputs"] = inList;

            nets.append(net);
        };

        if (arrLen > 0) {
            for (int k = 0; k < arrLen; ++k) {
                addDriver(QString("%1_%2").arg(inName).arg(k), inType);
            }
        } else {
            addDriver(inName, inType);
        }
    }

    doc["elements"] = elems;
    doc["nets"] = nets;
    if (!docVars.isEmpty()) {
        doc["variables"] = docVars;
    }

    QByteArray jsonBytes = withCompilerNames(QJsonDocument(doc).toJson(QJsonDocument::Compact));

    le_compiler_options_t opts = le_compiler_options_init(LE_OPT_NONE);
    opts.eliminate_dead_code = 0;
    le_compile_result_t res;
    int rc = le_compile_json_ex(jsonBytes.constData(), nullptr, &opts, &res);

    bool success = (rc == 0 && res.success == 1);
    if (outInstructionCount) *outInstructionCount = success ? res.instruction_count : 0;
    if (outBinarySize) *outBinarySize = success ? static_cast<int>(res.binary_size) : 0;

    if (success) {
        QString varNote = (varCount > 0) ? QString(" [%1 scoped variable%2 bound]").arg(varCount).arg(varCount == 1 ? "" : "s") : QString();
        QString warnStr = (res.warnings && res.warnings[0] != '\0') ? QString::fromUtf8(res.warnings).trimmed() : QString();
        if (outHasWarnings) *outHasWarnings = !warnStr.isEmpty();

        if (outStatusText) {
            if (!warnStr.isEmpty()) {
                *outStatusText = QString("Syntax valid with warnings: Lowers to %1 hardware instructions (%2 bytes binary)%3.\n%4")
                    .arg(res.instruction_count).arg(res.binary_size).arg(varNote).arg(warnStr);
            } else {
                *outStatusText = QString("Syntax valid: Lowers to %1 hardware instructions (%2 bytes binary)%3.")
                    .arg(res.instruction_count).arg(res.binary_size).arg(varNote);
            }
        }
    } else {
        if (outHasWarnings) *outHasWarnings = false;
        QString err = (res.error_message && res.error_message[0] != '\0')
            ? QString::fromUtf8(res.error_message)
            : "Unknown compilation error";
        if (outStatusText) {
            *outStatusText = QString("[ERROR] Compilation error: %1").arg(err);
        }
    }

    le_compile_result_free(&res);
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
