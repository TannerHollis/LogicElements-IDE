#include "stdafx.h"
#include "BoardPanel.h"
#include "le_nvram.h"
#include "BudgetProgressBar.h"
#include "../styles/ThemeManager.h"
#include "../utils/FormatBytes.h"
#include <QtCore/QStringList>
#include <QtCore/QLocale>
#include <QtWidgets/QGroupBox>

void BoardPanel::updateUsage(int dinUsed, int doutUsed, int boolRegsUsed, int floatsUsed,
                             int timersUsed, int countersUsed, int bytecodeBytes,
                             bool usesProtection, bool usesSerialBus, int ainUsed,
                             int intRegsUsed, int complexRegsUsed, int ramWorkspaceBytes,
                             bool usesDsp, int dspFiltersUsed, bool usesComplex,
                             int aoutUsed)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    BoardLimits lim = m_profile.limits();

    auto updateMeter = [](BudgetProgressBar* bar, const QString& title, int used, int maxVal) {
        if (!bar) return;
        bar->setMaximum(maxVal > 0 ? maxVal : 1);
        bar->setValue(qMin(used, bar->maximum()));
        bar->setOverBudget(used > maxVal);
        QString text = QString("%1 / %2").arg(used).arg(maxVal);
        bar->setCustomText(text);
        double pct = maxVal > 0 ? ((double)used / (double)maxVal) * 100.0 : 0.0;
        bar->setToolTip(QString("%1: %2 (%3%)").arg(title, text, QString::number(pct, 'f', 1)));
    };

    auto updateByteMeter = [](BudgetProgressBar* bar, const QString& title, int used, int maxVal, const QString& suffix = "") {
        if (!bar) return;
        bar->setMaximum(maxVal > 0 ? maxVal : 1);
        bar->setValue(qMin(used, bar->maximum()));
        bar->setOverBudget(used > maxVal);
        QString usedStr = LogicElements::formatBytes(used);
        QString maxStr = LogicElements::formatBytes(maxVal);
        QString text = suffix.isEmpty() ? QString("%1 / %2").arg(usedStr, maxStr) : QString("%1 / %2 (%3)").arg(usedStr, maxStr, suffix);
        bar->setCustomText(text);
        double pct = maxVal > 0 ? ((double)used / (double)maxVal) * 100.0 : 0.0;
        bar->setToolTip(QString("%1: %2 (%3%)").arg(title, text, QString::number(pct, 'f', 1)));
    };

    int slotSize = lim.slotSizeBytes > 0 ? lim.slotSizeBytes : 1048576;
    if (m_slotBar) {
        updateByteMeter(m_slotBar, "Flash Program", bytecodeBytes, slotSize);
    }
    updateByteMeter(m_workspaceBar, "RAM Workspace", ramWorkspaceBytes, lim.workspaceBytes);
    if (m_workspaceBar) {
        double ramPct = lim.workspaceBytes > 0 ? (((double)ramWorkspaceBytes / (double)lim.workspaceBytes) * 100.0) : 0.0;
        QString ramStatus = (ramWorkspaceBytes > lim.workspaceBytes) ? "OVER BUDGET" : (ramPct >= 85.0 ? "High Usage" : "Optimal");
        m_workspaceBar->setToolTip(QString("Unified RAM Workspace: %1 / %2 (%3%) [%4]\n- 0%-85%: Green (Optimal)\n- 85%-99%: Yellow (Warning)\n- >100%: Red (Blocked)")
                                   .arg(LogicElements::formatBytes(ramWorkspaceBytes))
                                   .arg(LogicElements::formatBytes(lim.workspaceBytes))
                                   .arg(QString::number(ramPct, 'f', 1)).arg(ramStatus));
    }
    updateMeter(m_dinBar, "Digital Inputs", dinUsed, lim.digitalInputs);
    updateMeter(m_doutBar, "Digital Outputs", doutUsed, lim.digitalOutputs);
    updateMeter(m_ainBar, "Analog Inputs", ainUsed, lim.analogInputs);
    updateMeter(m_aoutBar, "Analog Outputs", aoutUsed, lim.analogOutputs);
    showAnalogOutputs(lim.analogOutputs > 0 || aoutUsed > 0);

    if (m_dynamicRegsLabel) {
        m_dynamicRegsLabel->setText(QString("Registers: %1 %B | %2 %F | %3 %N | %4 %C (Allocated in RAM)")
                                    .arg(boolRegsUsed).arg(floatsUsed).arg(intRegsUsed).arg(complexRegsUsed));
    }

    // Keep hidden legacy bars in sync if needed
    updateMeter(m_boolRegsBar, "Bool Registers", boolRegsUsed, lim.boolRegs);
    updateMeter(m_intRegsBar, "Int Registers", intRegsUsed, lim.intRegs);
    updateMeter(m_floatsBar, "Float Registers", floatsUsed, lim.floats);
    updateMeter(m_complexRegsBar, "Complex Registers", complexRegsUsed, lim.complexRegs);

    QStringList errors;
    bool valid = m_profile.validateCircuit(dinUsed, doutUsed, boolRegsUsed, floatsUsed,
                                           timersUsed, countersUsed, bytecodeBytes,
                                           usesProtection, usesSerialBus, errors, ainUsed,
                                           usesDsp, dspFiltersUsed,
                                           complexRegsUsed, intRegsUsed, ramWorkspaceBytes,
                                           usesComplex, 0, 0, 150, aoutUsed);

    if (m_validationStatusLabel) {
        if (valid) {
            m_validationStatusLabel->setText(QString("Circuit within %1 hardware budget").arg(m_profile.name()));
            m_validationStatusLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px;").arg(theme.textSecondary.name()));
        } else {
            m_validationStatusLabel->setText(QString("Hardware Limit Exceeded:\n- %1").arg(errors.join("\n- ")));
            m_validationStatusLabel->setStyleSheet("color: #f44336; font-weight: bold; font-size: 11px;");
        }
    }
}

static QString formatTimingDuration(quint32 us)
{
    if (us >= 1000) {
        double ms = static_cast<double>(us) / 1000.0;
        if (ms >= 10.0) {
            return QString("%1 ms").arg(ms, 0, 'f', 1);
        } else {
            return QString("%1 ms").arg(ms, 0, 'f', 2);
        }
    }
    return QString("%1 µs").arg(us);
}

void BoardPanel::updateTimingReport(quint32 scanPeriodUs, quint32 worstCaseUs, quint32 marginUs,
                                    quint32 abstractCycles, quint16 marginPct, quint16 safetyMarginPct, bool feasible)
{
    const auto& theme = ThemeManager::instance()->currentTheme();

    if (m_timingPeriodLabel) {
        if (scanPeriodUs > 0) {
            double hz = 1000000.0 / static_cast<double>(scanPeriodUs);
            QString hzStr = (hz >= 10000.0)
                ? QString("%1 kHz").arg(hz / 1000.0, 0, 'f', 1)
                : QString("%1 Hz").arg(qRound(hz));
            m_timingPeriodLabel->setText(QString("%1 (%2)").arg(hzStr, formatTimingDuration(scanPeriodUs)));
            m_timingPeriodLabel->setToolTip(QString("Target loop rate: %1\nScan cycle window: %2 (%3 µs)")
                                            .arg(hzStr, formatTimingDuration(scanPeriodUs)).arg(scanPeriodUs));
        } else {
            m_timingPeriodLabel->setText("Continuous (Free-running)");
            m_timingPeriodLabel->setToolTip("Continuous execution without fixed interval timing");
        }
    }
    if (m_timingWorstLabel) {
        m_timingWorstLabel->setText(QString("%1 (%2 steps)").arg(formatTimingDuration(worstCaseUs)).arg(abstractCycles));
        m_timingWorstLabel->setToolTip(QString("Scan duration: %1 (%2 µs)\nLogic instruction steps: %3")
                                       .arg(formatTimingDuration(worstCaseUs)).arg(worstCaseUs).arg(abstractCycles));
    }
    if (m_timingMarginLabel) {
        if (scanPeriodUs == 0) {
            m_timingMarginLabel->setText("Continuous");
            m_timingMarginLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
            m_timingMarginLabel->setToolTip("Microcontroller executes continuously at maximum speed");
        } else if (feasible) {
            m_timingMarginLabel->setText(QString("%1% free (%2 spare)").arg(marginPct).arg(formatTimingDuration(marginUs)));
            m_timingMarginLabel->setStyleSheet(QString("color: %1; font-size: 11px; font-family: Consolas, monospace;").arg(theme.textPrimary.name()));
            m_timingMarginLabel->setToolTip(QString("Headroom: %1% free (%2 idle time remaining)\nConfigured safety factor: %3%")
                                            .arg(marginPct).arg(formatTimingDuration(marginUs)).arg(safetyMarginPct));
        } else {
            quint32 overrunUs = (worstCaseUs > scanPeriodUs) ? (worstCaseUs - scanPeriodUs) : (scanPeriodUs > marginUs ? (scanPeriodUs - marginUs) : 0);
            if (overrunUs > 0) {
                m_timingMarginLabel->setText(QString("Overrun by %1").arg(formatTimingDuration(overrunUs)));
            } else {
                m_timingMarginLabel->setText("Overrun");
            }
            m_timingMarginLabel->setStyleSheet("color: #f44336; font-size: 11px; font-family: Consolas, monospace; font-weight: bold;");
            m_timingMarginLabel->setToolTip(QString("Scan duration exceeds target period by %1\nConfigured safety factor: %2%")
                                            .arg(formatTimingDuration(overrunUs)).arg(safetyMarginPct));
        }
    }
    if (m_timingFeasibleBadge) {
        if (scanPeriodUs == 0) {
            m_timingFeasibleBadge->setText("CONTINUOUS");
            m_timingFeasibleBadge->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;")
                                                 .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));
            m_timingFeasibleBadge->setToolTip("Loop runs continuously at maximum processor speed");
        } else if (feasible) {
            m_timingFeasibleBadge->setText("TIMING OK");
            m_timingFeasibleBadge->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;")
                                                 .arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.primaryAccent.name()));
            m_timingFeasibleBadge->setToolTip("Execution completes safely within the configured scan period");
        } else {
            m_timingFeasibleBadge->setText("TIMING OVERRUN");
            m_timingFeasibleBadge->setStyleSheet("background-color: #b71c1c; color: #ffcdd2; padding: 2px 6px; border-radius: 3px; font-size: 10px; font-weight: bold;");
            m_timingFeasibleBadge->setToolTip("Execution time exceeds the configured scan period");
        }
    }
}

void BoardPanel::updateSecurityStatus(bool isSigned, bool isChunkedContainer)
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    if (m_containerBadge) {
        m_containerBadge->setText(isChunkedContainer ? "LEB2 CHUNKED" : "LEB1 FLAT");
        m_containerBadge->setAlignment(Qt::AlignCenter);
        m_containerBadge->setStyleSheet(QString(
            "background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 2px 4px; font-size: 10px; font-weight: bold;"
        ).arg(theme.surfaceVariantBg.name(), theme.textPrimary.name(), theme.borderColor.name()));
        m_containerBadge->setToolTip(isChunkedContainer
            ? "v13 Extensible Chunked Container format with FourCC headers"
            : "Legacy v12 flat binary format");
    }
    if (m_securityBadge) {
        m_securityBadge->setText(isSigned ? "SIGNED [ED25519]" : "UNSIGNED");
        m_securityBadge->setAlignment(Qt::AlignCenter);
        if (isSigned) {
            m_securityBadge->setStyleSheet(
                "background-color: #1b5e20; color: #a5d6a7; border: 1px solid #4caf50; border-radius: 3px; padding: 2px 4px; font-size: 10px; font-weight: bold;"
            );
            m_securityBadge->setToolTip("Cryptographically verified container signed with Ed25519 digital signature.");
        } else {
            m_securityBadge->setStyleSheet(QString(
                "background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 2px 4px; font-size: 10px;"
            ).arg(theme.surfaceBg.name(), theme.textSecondary.name(), theme.borderColor.name()));
            m_securityBadge->setToolTip("Container has no cryptographic digital signature attached.");
        }
    }
}

void BoardPanel::updateMultiRateCadence(bool enabled, int baseHz, int medDiv, int slowDiv)
{
    if (!m_multiRateDomainsLabel) return;
    if (!enabled) {
        m_multiRateDomainsLabel->setText("Single Rate (Base)");
        m_multiRateDomainsLabel->setToolTip("All logic blocks execute in a single base cadence domain.");
        return;
    }
    if (medDiv <= 0) medDiv = 1;
    if (slowDiv <= 0) slowDiv = 1;

    if (baseHz > 0) {
        double medHz = static_cast<double>(baseHz) / medDiv;
        double slowHz = static_cast<double>(baseHz) / slowDiv;
        m_multiRateDomainsLabel->setText(QString("Fast: %1 Hz | Med: %2 Hz | Slow: %3 Hz")
            .arg(baseHz).arg(medHz, 0, 'f', 1).arg(slowHz, 0, 'f', 1));
        m_multiRateDomainsLabel->setToolTip(QString("Multi-Rate Cadence:\n- Fast: %1 Hz (1x)\n- Med: %2 Hz (/%3)\n- Slow: %4 Hz (/%5)")
            .arg(baseHz).arg(medHz, 0, 'f', 1).arg(medDiv).arg(slowHz, 0, 'f', 1).arg(slowDiv));
    } else {
        m_multiRateDomainsLabel->setText(QString("Fast: 1x | Med: 1/%1 | Slow: 1/%2").arg(medDiv).arg(slowDiv));
        m_multiRateDomainsLabel->setToolTip(QString("Multi-Rate Cadence (free-running base rate):\n- Fast: 1x\n- Med: 1/%1\n- Slow: 1/%2").arg(medDiv).arg(slowDiv));
    }
}

quint32 BoardPanel::keptRoomBytes(const BoardLimits& lim)
{
    le_nvram_plan_t plan;
    return le_nvram_plan(static_cast<uint32_t>(lim.nvramTotalBytes), static_cast<uint32_t>(lim.nvramBlockSize), 1u, 0u, 0u, nullptr, 0u, &plan)
        ? plan.room : 0u;
}

void BoardPanel::updateKeptValues(const CompileStats& s)
{
    if (!m_nvramBar) return;
    if (!s.valid) { /* not compiled: the room, and nothing in it yet */
        const int room = static_cast<int>(keptRoomBytes(m_profile.limits()));
        m_nvramBar->setMaximum(room > 0 ? room : 1);
        m_nvramBar->setValue(0);
        m_nvramBar->setOverBudget(false);
        m_nvramBar->setCustomText(QString("0 B / %1").arg(LogicElements::formatBytes(room)));
        m_nvramBar->setToolTip("Compile to see what the board keeps through a restart.");
        return;
    }
    const int room = s.keptRoomBytes;
    const int want = s.keptValuesBytes + s.keptChangesBytes + s.keptRecordsBytes;
    m_nvramBar->setMaximum(room > 0 ? room : 1);
    m_nvramBar->setValue(qMin(want, m_nvramBar->maximum()));
    m_nvramBar->setOverBudget(s.keptValuesBytes > 0 && !s.keepsValues);

    QStringList lost;
    if (s.keptChangesBytes > 0 && !s.keepsChanges) lost << "list of changes";
    if (s.keptRecordsBytes > 0 && !s.keepsRecords) lost << "records";
    QString text = want == 0 ? QString("Nothing to keep")
                             : QString("%1 / %2").arg(LogicElements::formatBytes(want), LogicElements::formatBytes(room));
    if (s.keptValuesBytes > 0 && !s.keepsValues) text += " (values don't fit)";
    else if (!lost.isEmpty()) text += QString(" (%1 not kept)").arg(lost.join(", "));
    m_nvramBar->setCustomText(text);

    auto line = [](const QString& what, int bytes, bool kept) {
        if (bytes == 0) return QString("- %1: none").arg(what);
        return QString("- %1: %2, %3").arg(what, LogicElements::formatBytes(bytes), kept ? "kept" : "not kept: no room left");
    };
    m_nvramBar->setToolTip(QString("Kept through a restart, in %1 of storage for saves:\n%2\n%3\n%4\n"
                                   "Retained values come first, then the list of changes, then the records.\n"
                                   "Each takes room for its save; the values and the list take it twice, for a save at a power failure.")
                               .arg(LogicElements::formatBytes(room))
                               .arg(line("Retained values", s.keptValuesBytes, s.keepsValues))
                               .arg(line("List of changes", s.keptChangesBytes, s.keepsChanges))
                               .arg(line("Records", s.keptRecordsBytes, s.keepsRecords)));
}

void BoardPanel::clearResults()
{
    setProfile(m_profile); // empty meters
    if (m_timingPeriodLabel) m_timingPeriodLabel->setText("Continuous (unconfigured)");
    if (m_timingWorstLabel) m_timingWorstLabel->setText("--");
    if (m_timingMarginLabel) m_timingMarginLabel->setText("--");
    if (m_timingFeasibleBadge) m_timingFeasibleBadge->setText("UNCONFIGURED");
    m_stats = {};
    m_statsOutdated = false;
    renderStatisticsState();
}

void BoardPanel::showStatistics(const CompileStats& stats, bool outdated)
{
    m_stats = stats;
    m_statsOutdated = outdated;
    updateUsage(stats.din, stats.dout, stats.boolRegs, stats.floatRegs, stats.timers, stats.counters, stats.programBytes,
                stats.usesProtection, stats.usesSerialBus, stats.ain, stats.intRegs, stats.complexRegs, stats.workspaceBytes,
                stats.usesDsp, stats.dspFilters, stats.usesComplex, stats.aout);
    updateKeptValues(stats);
    if (stats.hasTiming) {
        updateTimingReport(stats.scanPeriodUs, stats.worstCaseUs, stats.marginUs, stats.abstractCycles,
                           stats.marginPct, stats.safetyMarginPct, stats.feasible);
    } else {
        if (m_timingPeriodLabel) m_timingPeriodLabel->setText("--");
        if (m_timingWorstLabel) m_timingWorstLabel->setText("--");
        if (m_timingMarginLabel) m_timingMarginLabel->setText("--");
        if (m_timingFeasibleBadge) m_timingFeasibleBadge->setText("NOT COMPILED");
    }
    renderStatisticsState();
}

void BoardPanel::setStatisticsOutdated(bool outdated)
{
    if (outdated == m_statsOutdated) return;
    m_statsOutdated = outdated;
    renderStatisticsState();
}

void BoardPanel::showEstimate()
{
    m_stats = {};
    m_statsOutdated = false;
    updateKeptValues(m_stats);
    renderStatisticsState();
}

static QString when(const QDateTime& time)
{
    if (!time.isValid()) return QString();
    const QString clock = QLocale().toString(time.time(), QLocale::ShortFormat);
    return time.date() == QDate::currentDate() ? clock : QLocale().toString(time.date(), QLocale::ShortFormat) + " " + clock;
}

void BoardPanel::renderStatisticsState()
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    const QString star = m_statsOutdated ? " *" : "";
    if (m_meterGroup) m_meterGroup->setTitle("Hardware Budget && Capacities" + star);
    if (m_timingGroup) m_timingGroup->setTitle("Execution && Cycle Timing" + star);
    if (!m_statsLabel) return;

    QString text;
    QString tip;
    if (!m_stats.valid) {
        text = "Estimate from the sheets. Compile (F7) for the exact numbers.";
        tip = "The meters add up the elements on the sheets as you draw. A compile counts what the program really needs.";
    } else {
        if (m_stats.succeeded) {
            text = QString("Compiled %1: %2 instructions, CRC 0x%3")
                       .arg(when(m_stats.compiledAt)).arg(m_stats.instructions)
                       .arg(QString("%1").arg(m_stats.crc32, 8, 16, QChar('0')).toUpper());
        } else {
            text = QString("The compile at %1 failed. These are the numbers that it got.").arg(when(m_stats.compiledAt));
        }
        tip = QString("For %1. Saved with the project.").arg(m_stats.boardName);
        if (m_statsOutdated) {
            text = "* The circuit has changed since. " + text + ". Compile again (F7).";
            tip += "\n* The elements, their settings, the wires, the modules, the scan rate, or the board have changed since this compile.";
        }
    }
    m_statsLabel->setText(text);
    m_statsLabel->setToolTip(tip);
    m_statsLabel->setStyleSheet(QString("font-size: 10px; color: %1;%2")
                                    .arg(m_statsOutdated ? QString("#c98a14") : theme.textSecondary.name(),
                                         m_statsOutdated ? QString(" font-weight: bold;") : QString()));

    if (m_timingSourceLabel) {
        QString source;
        if (m_stats.valid && m_stats.hasTiming) {
            source = m_stats.measured ? QString("Measured on the board %1.").arg(when(m_stats.measuredAt))
                                      : QString("Worked out by the compiler, with the safety margin of %1%.").arg(m_stats.safetyMarginPct);
            if (m_statsOutdated) source = "* " + source;
        }
        m_timingSourceLabel->setText(source);
        m_timingSourceLabel->setVisible(!source.isEmpty());
        m_timingSourceLabel->setStyleSheet(QString("font-size: 10px; color: %1;").arg(m_statsOutdated ? QString("#c98a14") : theme.textSecondary.name()));
    }
}
