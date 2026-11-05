#include "stdafx.h"
#include "CodeBlockEditorDialog.h"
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
                                                int* outBinarySize)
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
    if (VariableManager::instance()) {
        for (VariableDefinition* vd : VariableManager::instance()->getVisibleVariables(activeCircuit, activeModule)) {
            if (vd && !vd->name().isEmpty()) {
                QVariant val = VariableManager::instance()->resolveVariableValue(vd->name(), activeCircuit, activeModule);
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
                drv["address"] = QString("%%I%1").arg(drvIdx);
            } else if (typeStr.contains("int")) {
                drv["type"] = "INTREGISTER";
                drv["initialValue"] = 0;
            } else if (typeStr.contains("complex")) {
                drv["type"] = "COMPLEXREGISTER";
                drv["initialValue"] = 0.0;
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

    QByteArray jsonBytes = QJsonDocument(doc).toJson(QJsonDocument::Compact);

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

void CodeBlockEditorDialog::onValidateCode()
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    QString src = code().trimmed();
    if (src.isEmpty()) {
        m_statusLabel->setText(tr("Code editor is empty."));
        m_statusLabel->setStyleSheet(QString(
            "color: #E57373; background-color: %1; border: 1px solid %2; padding: 6px 10px; border-radius: 4px;"
        ).arg(t.surfaceBg.name(), t.borderColor.name()));
        return;
    }

    QString statusText;
    bool hasWarnings = false;
    int instructionCount = 0;
    int binarySize = 0;

    bool ok = validateCodeSnippet(src, inputs(), outputs(), m_activeCircuit, m_activeModule,
                                  &statusText, &hasWarnings, &instructionCount, &binarySize);

    m_statusLabel->setText(statusText);
    if (ok) {
        if (hasWarnings) {
            m_statusLabel->setStyleSheet(QString(
                "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px; font-weight: bold;"
            ).arg(t.isDark ? "#ffb900" : "#d97706", t.surfaceBg.name(), t.borderColor.name()));
        } else {
            m_statusLabel->setStyleSheet(QString(
                "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px; font-weight: bold;"
            ).arg(t.isDark ? "#81C784" : "#2E7D32", t.surfaceBg.name(), t.borderColor.name()));
        }
    } else {
        m_statusLabel->setStyleSheet(QString(
            "color: %1; background-color: %2; border: 1px solid %3; padding: 6px 10px; border-radius: 4px;"
        ).arg(t.isDark ? "#f44336" : "#d32f2f", t.surfaceBg.name(), t.borderColor.name()));
    }
}
