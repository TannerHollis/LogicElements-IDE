#include "stdafx.h"
#include "ElementSpec.h"
#include "../compiler/ElementExpansion.h"
#include <QtCore/QJsonArray>
#include <QtCore/QPointF>

// Timers, counters, and signal blocks: one description each.

namespace {

ElementSpec ton_()
{
    ElementSpec e;
    e.type = "TON";
    e.name = "On-Delay Timer (TON)";
    e.title = "TON [1000ms]";
    e.category = "Timers & Counters";
    e.standard = "IEC 61131-3";
    e.summary = "Delays turning on output for preset duration PT after input activates";
    e.helpSummary = "Delays output activation until input has remained TRUE for preset time";
    e.formula = "Q goes TRUE after IN has been continuously TRUE for preset_ms milliseconds";
    e.tags = {"timer", "ton", "delay", "time", "clock"};
    e.color = QColor(239, 108, 0);
    e.symbol = ElementSymbol::Clock;
    e.titleOf = [](const ElementData& n) { return QString("TON [%1ms]").arg(n.getProperty("preset_ms").toUInt()); };
    e.titleFrom = {"preset_ms"};
    e.priority = 30;
    e.inputs = {{"IN", DataType::Boolean, "Timer enable input"},
                   {"PT", DataType::Integer, "Optional runtime preset time override (ms)"}};
    e.outputs = {{"Q", DataType::Boolean, "Timer output (TRUE when elapsed time >= preset)"},
                    {"ET", DataType::Integer, "Elapsed time in milliseconds"}};
    {
        SettingSpec s;
        s.key = "preset_ms";
        s.label = "Preset Time (PT)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1000);
        s.low = 0; s.high = 3600000.0; s.decimals = 0;
        s.suffix = " ms";
        s.json = "preset";
        s.oldKeys = {"presetMs", "presetTime"};
        s.send = SettingSpec::Send::Always;
        s.help = "Default preset duration in milliseconds";
        s.docName = "preset_ms";
        e.settings << s;
    }
    e.disasm = "[0000]  TON            TIMER[0]     DIN[0]       1000 -> DOUT[0]";
    return e;
}

ElementSpec tof_()
{
    ElementSpec e;
    e.type = "TOF";
    e.name = "Off-Delay Timer (TOF)";
    e.title = "TOF [1000ms]";
    e.category = "Timers & Counters";
    e.standard = "IEC 61131-3";
    e.summary = "Holds output high for preset duration PT after input deactivates";
    e.helpSummary = "Extends output activation for preset time after input transitions to FALSE";
    e.tags = {"timer", "tof", "offdelay", "time", "clock"};
    e.color = QColor(239, 108, 0);
    e.symbol = ElementSymbol::Clock;
    e.titleOf = [](const ElementData& n) { return QString("TOF [%1ms]").arg(n.getProperty("preset_ms").toUInt()); };
    e.titleFrom = {"preset_ms"};
    e.priority = 31;
    e.inputs = {{"IN", DataType::Boolean, "Timer trigger input"},
                   {"PT", DataType::Integer, "Optional runtime preset time override (ms)"}};
    e.outputs = {{"Q", DataType::Boolean, "Timer output (holds TRUE for preset_ms after IN goes low)"},
                    {"ET", DataType::Integer, "Elapsed time in milliseconds"}};
    {
        SettingSpec s;
        s.key = "preset_ms";
        s.label = "Preset Time (PT)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1000);
        s.low = 0; s.high = 3600000.0; s.decimals = 0;
        s.suffix = " ms";
        s.json = "preset";
        s.oldKeys = {"presetMs", "presetTime"};
        s.send = SettingSpec::Send::Always;
        s.help = "Preset hold duration in milliseconds";
        s.docName = "preset_ms";
        e.settings << s;
    }
    return e;
}

ElementSpec tp_()
{
    ElementSpec e;
    e.type = "TP";
    e.name = "Pulse Timer (TP)";
    e.title = "TP [1000ms]";
    e.category = "Timers & Counters";
    e.standard = "IEC 61131-3";
    e.summary = "Generates fixed duration pulse PT when triggered";
    e.helpSummary = "Emits a fixed-duration pulse of preset_ms when triggered by rising edge";
    e.tags = {"timer", "tp", "pulse", "monostable"};
    e.color = QColor(239, 108, 0);
    e.symbol = ElementSymbol::Clock;
    e.titleOf = [](const ElementData& n) { return QString("TP [%1ms]").arg(n.getProperty("preset_ms").toUInt()); };
    e.titleFrom = {"preset_ms"};
    e.priority = 32;
    e.inputs = {{"IN", DataType::Boolean, "Rising edge trigger input"},
                   {"PT", DataType::Integer, "Optional runtime preset time override (ms)"}};
    e.outputs = {{"Q", DataType::Boolean, "Fixed-width pulse output"},
                    {"ET", DataType::Integer, "Elapsed time in milliseconds"}};
    {
        SettingSpec s;
        s.key = "preset_ms";
        s.label = "Preset Time (PT)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1000);
        s.low = 0; s.high = 3600000.0; s.decimals = 0;
        s.suffix = " ms";
        s.json = "preset";
        s.oldKeys = {"presetMs", "presetTime"};
        s.send = SettingSpec::Send::Always;
        s.help = "Pulse duration in milliseconds";
        s.docName = "preset_ms";
        e.settings << s;
    }
    return e;
}

ElementSpec ctu_()
{
    ElementSpec e;
    e.type = "CTU";
    e.name = "Count Up (CTU)";
    e.title = "CTU [PV: 10]";
    e.category = "Timers & Counters";
    e.standard = "IEC 61131-3";
    e.summary = "Increments accumulator on rising edge of CU up to PV";
    e.helpSummary = "Increments count value on rising edge of CU up to preset limit PV";
    e.tags = {"counter", "ctu", "up", "count"};
    e.color = QColor(239, 108, 0);
    e.symbol = ElementSymbol::Counter;
    e.titleOf = [](const ElementData& n) { return QString("CTU [PV: %1]").arg(n.getProperty("preset").toInt()); };
    e.titleFrom = {"preset"};
    e.priority = 33;
    e.expand = expandCounter;
    e.inputs = {{"CU", DataType::Boolean, "Count-up rising edge trigger"},
                   {"Reset", DataType::Boolean, "Sets the count to 0 when it switches on"},
                   {"PV", DataType::Integer, "Optional preset. When wired, it wins over the one in the inspector"}};
    e.outputs = {{"Q", DataType::Boolean, "Count threshold reached boolean flag"},
                    {"CV", DataType::Integer, "Current accumulated count value"}};
    {
        SettingSpec s;
        s.key = "preset";
        s.label = "Preset Value (PV)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(10);
        s.low = 0; s.high = 65535; s.decimals = 0;
        s.oldKeys = {"presetValue"};
        s.send = SettingSpec::Send::Always;
        s.help = "Preset count threshold";
        e.settings << s;
    }
    return e;
}

ElementSpec ctd_()
{
    ElementSpec e;
    e.type = "CTD";
    e.name = "Count Down (CTD)";
    e.title = "CTD [PV: 10]";
    e.category = "Timers & Counters";
    e.standard = "IEC 61131-3";
    e.summary = "Decrements accumulator on rising edge of CD down from PV";
    e.helpSummary = "Decrements count value on rising edge of CD down to zero";
    e.tags = {"counter", "ctd", "down", "count"};
    e.color = QColor(239, 108, 0);
    e.symbol = ElementSymbol::Counter;
    e.titleOf = [](const ElementData& n) { return QString("CTD [PV: %1]").arg(n.getProperty("preset").toInt()); };
    e.titleFrom = {"preset"};
    e.priority = 34;
    e.expand = expandCounter;
    e.inputs = {{"CD", DataType::Boolean, "Count-down rising edge trigger"},
                   {"Load", DataType::Boolean, "Sets the count to the preset when it switches on"},
                   {"PV", DataType::Integer, "Optional preset. When wired, it wins over the one in the inspector"}};
    e.outputs = {{"Q", DataType::Boolean, "TRUE when count reaches 0"},
                    {"CV", DataType::Integer, "Current count value"}};
    {
        SettingSpec s;
        s.key = "preset";
        s.label = "Preset Value (PV)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(10);
        s.low = 0; s.high = 65535; s.decimals = 0;
        s.oldKeys = {"presetValue"};
        s.send = SettingSpec::Send::Always;
        s.help = "Preset load count value";
        e.settings << s;
    }
    return e;
}

ElementSpec ctud_()
{
    ElementSpec e;
    e.type = "CTUD";
    e.name = "Count Up/Down (CTUD)";
    e.title = "CTUD [PV: 10]";
    e.category = "Timers & Counters";
    e.standard = "IEC 61131-3";
    e.summary = "Bidirectional up/down counter with both CU and CD inputs";
    e.helpName = "Up/Down Counter (CTUD)";
    e.helpSummary = "Bi-directional up/down counter with independent count and reset inputs";
    e.tags = {"counter", "ctud", "updown", "count"};
    e.color = QColor(239, 108, 0);
    e.symbol = ElementSymbol::Counter;
    e.titleOf = [](const ElementData& n) { return QString("CTUD [PV: %1]").arg(n.getProperty("preset").toInt()); };
    e.titleFrom = {"preset"};
    e.priority = 35;
    e.expand = expandCounter;
    e.inputs = {{"CU", DataType::Boolean, "Count-up trigger"},
                   {"CD", DataType::Boolean, "Count-down trigger"},
                   {"Reset", DataType::Boolean, "Sets the count to 0 when it switches on"},
                   {"Load", DataType::Boolean, "Sets the count to the preset when it switches on"},
                   {"PV", DataType::Integer, "Optional preset. When wired, it wins over the one in the inspector"}};
    e.outputs = {{"QU", DataType::Boolean, "High when CV >= PV"},
                    {"QD", DataType::Boolean, "High when CV <= 0"},
                    {"CV", DataType::Integer, "Current count value"}};
    {
        SettingSpec s;
        s.key = "preset";
        s.label = "Preset Value (PV)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(10);
        s.low = 0; s.high = 65535; s.decimals = 0;
        s.oldKeys = {"presetValue"};
        s.send = SettingSpec::Send::Always;
        s.help = "Preset count limit";
        e.settings << s;
    }
    return e;
}

ElementSpec moving_avg_()
{
    ElementSpec e;
    e.type = "MOVING_AVG";
    e.dsp = true;
    e.name = "Moving Average";
    e.title = "Moving Average";
    e.category = "DSP & Filtering";
    e.standard = "DSP";
    e.summary = "N-tap sliding window finite impulse boxcar averaging filter";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Sliding circular window boxcar average filter";
    e.formula = "y[n] = (1 / window_size) * sum(x[n - k]) for k=0..window_size-1";
    e.tags = {"dsp", "filter", "moving_avg", "average", "window", "fir", "smooth"};
    e.color = QColor(0, 150, 136);
    e.priority = 82;
    e.inputs = {{"In", DataType::Float, "Input signal sample"}};
    e.outputs = {{"Out", DataType::Float, "Averaged output signal"}};
    {
        SettingSpec s;
        s.key = "window_size";
        s.label = "Window Length (Taps)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(8);
        s.low = 1; s.high = 32; s.decimals = 0;
        s.send = SettingSpec::Send::Always;
        s.help = "Number of historical samples in the moving average buffer (1..32)";
        e.settings << s;
    }
    return e;
}

ElementSpec rate_limiter_()
{
    ElementSpec e;
    e.type = "RATE_LIMITER";
    e.dsp = true;
    e.name = "Rate Limiter (Slew)";
    e.title = "Rate Limiter";
    e.category = "DSP & Filtering";
    e.standard = "Control";
    e.summary = "Limits maximum rising and falling rate-of-change per scan cycle";
    e.helpName = "Rate Limiter";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Slew rate limiter restricting maximum rising and falling rate of change per scan cycle";
    e.tags = {"dsp", "filter", "rate", "limiter", "slew", "ramp", "softstart"};
    e.color = QColor(0, 150, 136);
    e.priority = 83;
    e.inputs = {{"In", DataType::Float, "Demanded target value"}};
    e.outputs = {{"Out", DataType::Float, "Rate-bounded output trajectory"}};
    {
        SettingSpec s;
        s.key = "rising_rate";
        s.label = "Max Rise Rate (/scan)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(10.0);
        s.low = 0.001; s.high = 100000; s.decimals = 3;
        s.send = SettingSpec::Send::Always;
        s.help = "Maximum positive change permitted per scan cycle";
        s.docDefault = "1.0";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "falling_rate";
        s.label = "Max Fall Rate (/scan)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(10.0);
        s.low = 0.001; s.high = 100000; s.decimals = 3;
        s.send = SettingSpec::Send::Always;
        s.help = "Maximum negative change permitted per scan cycle";
        s.docDefault = "1.0";
        e.settings << s;
    }
    return e;
}

ElementSpec deadband_()
{
    ElementSpec e;
    e.type = "DEADBAND";
    e.dsp = true;
    e.name = "Deadband Filter";
    e.title = "Deadband";
    e.category = "DSP & Filtering";
    e.standard = "Control";
    e.summary = "Suppresses sensor noise and jitter within a configurable threshold band";
    e.helpName = "Deadband";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Static deadband filter zeroing signal within +/- threshold around center";
    e.tags = {"dsp", "filter", "deadband", "threshold", "noise", "hysteresis", "center"};
    e.color = QColor(0, 150, 136);
    e.priority = 84;
    e.inputs = {{"In", DataType::Float, "Input variable"}};
    e.outputs = {{"Out", DataType::Float, "Deadband-filtered variable"}};
    {
        SettingSpec s;
        s.key = "threshold";
        s.label = "Threshold (+/-)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = 0; s.high = 100000; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Half-width of the band around the center in which the output stays at the center";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "center";
        s.label = "Center Baseline";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = -100000; s.high = 100000; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Baseline center point";
        e.settings << s;
    }
    return e;
}

ElementSpec washout_()
{
    ElementSpec e;
    e.type = "WASHOUT";
    e.dsp = true;
    e.name = "Washout Filter";
    e.title = "Washout Filter";
    e.category = "DSP & Filtering";
    e.standard = "DSP / Highpass";
    e.summary = "High-pass derivative filter blocking DC while transmitting fast transients";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "High-pass / DC-blocking washout filter with tunable decay time constant";
    e.details = "Passes transient changes in the input while washing out (attenuating) steady-state DC offsets. Implemented as a discrete single-pole highpass filter: y[n] = alpha * (y[n-1] + x[n] - x[n-1]). Commonly used in power system stabilizers, sensor baseline drift rejection, and dynamic trend extractors.";
    e.formula = "y[n] = alpha * (y[n-1] + x[n] - x[n-1])\nalpha = T_washout / (T_washout + dt)";
    e.tags = {"dsp", "filter", "washout", "highpass", "derivative", "transient"};
    e.color = QColor(0, 150, 136);
    e.priority = 85;
    e.inputs = {{"In", DataType::Float, "Raw input signal sample containing dynamic variations and DC drift"}};
    e.outputs = {{"Out", DataType::Float, "High-pass filtered dynamic signal with DC offset washed out"}};
    {
        SettingSpec s;
        s.key = "alpha";
        s.label = "Washout Alpha";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.95);
        s.low = 0.001; s.high = 1; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Per-scan decay factor: closer to 1 keeps transients longer";
        e.settings << s;
    }
    return e;
}

ElementSpec peak_detector_()
{
    ElementSpec e;
    e.type = "PEAK_DETECTOR";
    e.dsp = true;
    e.name = "Peak Detector (Envelope)";
    e.title = "Peak Detector";
    e.category = "DSP & Filtering";
    e.standard = "DSP";
    e.summary = "Tracks signal peak envelope with instantaneous attack and exponential decay";
    e.helpName = "Peak Detector";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Instantaneous attack peak tracker with exponential decay envelope follower";
    e.details = "Tracks peak signal amplitudes with near-zero attack time and a configurable exponential decay rate. When |x[n]| exceeds current peak, the peak immediately updates to |x[n]|. When |x[n]| is below the peak, the tracked value decays exponentially: peak[n] = peak[n-1] * decay_factor. Supports synchronous reset.";
    e.formula = "if |x[n]| > peak[n-1]: peak[n] = |x[n]|\nelse: peak[n] = peak[n-1] * decay_factor  (0.0 < decay < 1.0)";
    e.tags = {"dsp", "filter", "peak", "envelope", "detector", "decay", "amplitude"};
    e.color = QColor(0, 150, 136);
    e.priority = 86;
    e.inputs = {{"In", DataType::Float, "Input waveform or measurement signal"}};
    e.outputs = {{"Out", DataType::Float, "Current envelope / peak amplitude output"}};
    {
        SettingSpec s;
        s.key = "decay_rate";
        s.label = "Decay Factor (/scan)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.995);
        s.low = 0.0001; s.high = 1; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Per-scan decay multiplier (closer to 1.0 = slower decay / longer hold)";
        e.settings << s;
    }
    return e;
}

ElementSpec rms_()
{
    ElementSpec e;
    e.type = "RMS";
    e.dsp = true;
    e.name = "True RMS Meter";
    e.title = "True RMS Meter";
    e.category = "DSP & Filtering";
    e.standard = "DSP";
    e.summary = "Computes true root-mean-square magnitude over a sliding sample window";
    e.helpName = "True RMS";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Sliding rectangular window true root-mean-square calculation";
    e.formula = "RMS = sqrt( (1 / N) * sum(x[n - k]^2) for k=0..N-1 )";
    e.tags = {"dsp", "filter", "rms", "truerms", "ac", "power", "vibration", "meter"};
    e.color = QColor(0, 150, 136);
    e.priority = 87;
    e.inputs = {{"In", DataType::Float, "Input waveform signal sample"}};
    e.outputs = {{"Out", DataType::Float, "Calculated true RMS amplitude"}};
    {
        SettingSpec s;
        s.key = "window_size";
        s.label = "RMS Window Samples";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(16);
        s.low = 1; s.high = 32; s.decimals = 0;
        s.send = SettingSpec::Send::Always;
        s.help = "Sliding window integration buffer length (1..32 samples)";
        e.settings << s;
    }
    return e;
}

ElementSpec median_filter_()
{
    ElementSpec e;
    e.type = "MEDIAN_FILTER";
    e.dsp = true;
    e.name = "Median Filter";
    e.title = "Median Filter";
    e.category = "DSP & Filtering";
    e.standard = "DSP / Non-linear";
    e.summary = "Non-linear rank-order filter for spike, glitch, and impulse noise rejection";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Sliding-window median rank filter for impulse, spike, and salt-and-pepper noise rejection";
    e.details = "Non-linear digital filter that removes impulsive noise spikes without blurring sharp step transitions. Stores the last N samples in a circular buffer, sorts the window, and outputs the median (middle) element. Window length N can be configured from 3 to 15 (must be odd).";
    e.tags = {"dsp", "filter", "median", "spike", "glitch", "noise", "rank"};
    e.color = QColor(0, 150, 136);
    e.aliases = {"MEDIAN"};
    e.priority = 88;
    e.inputs = {{"In", DataType::Float, "Input signal containing potential spike noise"}};
    e.outputs = {{"Out", DataType::Float, "Filtered output with outliers and spikes eliminated"}};
    {
        SettingSpec s;
        s.key = "window_size";
        s.label = "Window Length (Odd)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(5);
        s.low = 3; s.high = 9; s.decimals = 0;
        s.send = SettingSpec::Send::Always;
        s.step = 2;
        s.fix = [](const QVariant& v) { return QVariant(v.toInt() % 2 == 0 ? v.toInt() + 1 : v.toInt()); };
        s.help = "Filter window length, an odd number from 3 to 9";
        e.settings << s;
    }
    return e;
}

ElementSpec derivative_()
{
    ElementSpec e;
    e.type = "DERIVATIVE";
    e.dsp = true;
    e.name = "Filtered Derivative";
    e.title = "Derivative";
    e.category = "DSP & Filtering";
    e.standard = "DSP / Math";
    e.summary = "Computes smoothed numerical rate of change (dx/dt) with low-pass roll-off";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "First-order numerical derivative with configurable lowpass noise suppression filter";
    e.details = "Calculates the time rate of change dx/dt while suppressing high-frequency quantization noise and spikes. Combines backward finite differencing with a cascaded single-pole lowpass filter: raw_d = (x[n] - x[n-1]) / dt; y[n] = y[n-1] + alpha * (raw_d - y[n-1]).";
    e.formula = "d/dt = (x[n] - x[n-1]) / dt\ny[n] = y[n-1] + alpha * (gain * d/dt - y[n-1])";
    e.tags = {"dsp", "filter", "derivative", "rate", "slope", "dxdt", "velocity"};
    e.color = QColor(0, 150, 136);
    e.priority = 89;
    e.expand = expandAlpha;
    e.inputs = {{"In", DataType::Float, "Input signal for slope / rate of change calculation"}};
    e.outputs = {{"Out", DataType::Float, "Filtered rate of change output (units per second)"}};
    {
        SettingSpec s;
        s.key = "alpha";
        s.label = "Filter Alpha";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.8);
        s.low = 0.001; s.high = 1; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Lowpass smoothing factor (0.01 = heavy filtering, 1.0 = raw differencing)";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "gain";
        s.label = "Derivative Gain (1/dt)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = 0.0001; s.high = 100000; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Scaling multiplier applied to derivative";
        e.settings << s;
    }
    return e;
}

ElementSpec zero_crossing_()
{
    ElementSpec e;
    e.type = "ZERO_CROSSING";
    e.dsp = true;
    e.name = "Zero Crossing Detector";
    e.title = "Zero Crossing";
    e.category = "DSP & Filtering";
    e.standard = "DSP";
    e.summary = "Frequency and period counter detecting bipolar waveform transitions with hysteresis";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Hysteresis-protected bipolar waveform zero-crossing frequency and period calculator";
    e.details = "Calculates waveform frequency in Hertz by counting scan cycles between positive zero crossings with Schmitt-trigger hysteresis noise rejection. Scan cadence is derived dynamically from the runtime. Supports synchronous reset.";
    e.formula = "frequency_hz = scan_rate / samples_since_crossing\nCrossing detected on transition across +/- hysteresis band";
    e.tags = {"dsp", "filter", "zero_crossing", "frequency", "counter", "tachometer", "period", "hz"};
    e.color = QColor(0, 150, 136);
    e.priority = 90;
    e.inputs = {{"In", DataType::Float, "AC input waveform sample"},
                   {"Reset", DataType::Boolean, "Optional synchronous reset: clears measured frequency to 0 on active high"}};
    e.outputs = {{"Freq", DataType::Float, "Calculated fundamental frequency in Hertz"}};
    {
        SettingSpec s;
        s.key = "hysteresis";
        s.label = "Hysteresis (+/-)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.05);
        s.low = 0.0001; s.high = 10000; s.decimals = 4;
        s.send = SettingSpec::Send::Always;
        s.help = "Schmitt-trigger hysteresis noise band around zero to prevent chatter";
        e.settings << s;
    }
    return e;
}

ElementSpec lut_1d_()
{
    ElementSpec e;
    e.type = "LUT_1D";
    e.dsp = true;
    e.name = "1D Lookup Table";
    e.title = "1D Lookup Table";
    e.category = "Data Processing";
    e.standard = "DSP / Linearization";
    e.summary = "Piecewise linear interpolation table for non-linear sensor curves and calibration";
    e.helpName = "1D Lookup Table (LUT)";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Piecewise-linear 1D lookup table for arbitrary transfer function or linearization curves";
    e.details = "Implements a piecewise-linear interpolating lookup table. Define up to 16 breakpoints as (x, y) pairs in the properties. The element linearly interpolates between breakpoints and clamps flat at the first and last values outside the defined range. Commonly used for sensor linearization and calibration.";
    e.tags = {"data", "table", "lut", "interpolation", "linear", "calibration", "curve"};
    e.color = QColor(69, 90, 100);
    e.priority = 91;
    e.inputs = {{"In", DataType::Float, "Input abscissa (x-axis lookup value)"}};
    e.outputs = {{"Out", DataType::Float, "Interpolated ordinate (y-axis result)"}};
    {
        SettingSpec s;
        s.key = "points";
        s.label = "Points (X:Y, ...)";
        s.kind = SettingSpec::Kind::Text;
        s.value = QString("0:0, 100:100");
        s.special = "e.g. 0:0, 50:100, 100:250";
        s.send = SettingSpec::Send::Never; // as num_points, x and y, by save
        s.bindable = false;
        s.help = "Comma-separated breakpoint pairs x:y in ascending x order. They go to the compiler as num_points, x and y";
        e.settings << s;
    }
    e.save = [](const ElementData& node, QJsonObject& el) {
        QJsonArray x, y;
        for (const QPointF& p : ElementSpecs::lutPoints(node.getProperty("points"))) { x.append(p.x()); y.append(p.y()); }
        if (x.isEmpty()) return;
        el["num_points"] = x.size();
        el["x"] = x;
        el["y"] = y;
    };
    return e;
}

ElementSpec totalizer_()
{
    ElementSpec e;
    e.type = "TOTALIZER";
    e.dsp = true;
    e.name = "Rate Totalizer";
    e.title = "Totalizer";
    e.category = "Data Processing";
    e.standard = "DSP";
    e.summary = "High-precision trapezoidal numerical integrator for volume, flow, and energy accumulation";
    e.helpName = "Totalizer / Integrator";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "High-precision trapezoidal numerical integrator with Kahan summation and time base scaling";
    e.details = "Calculates running cumulative total using trapezoidal numerical integration with 48-bit equivalent Kahan compensation for lost low-order mantissa bits. Scaled by configurable time base (seconds, minutes, hours). Supports synchronous reset and upper limit clamp.";
    e.formula = "avg_rate = 0.5 * (in[n] + in[n-1])\ndelta = (avg_rate * (scan_dt / time_base_sec)) * scale_factor\naccumulator += delta   (Kahan compensated, clamped to max_limit if > 0)";
    e.tags = {"data", "totalizer", "integrator", "flow", "energy", "accumulation", "kwh", "gallons"};
    e.color = QColor(69, 90, 100);
    e.priority = 92;
    e.inputs = {{"Rate", DataType::Float, "Rate input signal (units per time base)"},
                   {"Reset", DataType::Boolean, "Resets total accumulator and compensation to zero"}};
    e.outputs = {{"Total", DataType::Float, "Accumulated total integral value"}};
    {
        SettingSpec s;
        s.key = "time_base_sec";
        s.label = "Time Base";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(60.0);
        s.choices = {"Seconds (1s)", "Minutes (60s)", "Hours (3600s)"};
        s.choiceValues = {1.0, 60.0, 3600.0};
        s.oldKeys = {"time_base"};
        s.format = SettingSpec::Format::Double;
        s.bindable = false;
        s.send = SettingSpec::Send::Always;
        s.help = "Time base divisor in seconds (1.0 = seconds, 60.0 = minutes, 3600.0 = hours)";
        s.docType = "Float";
        s.docDefault = "60.0";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "scale_factor";
        s.label = "Scale Multiplier";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(1.0);
        s.low = -100000; s.high = 100000; s.decimals = 4;
        s.oldKeys = {"scale"};
        s.send = SettingSpec::Send::Always;
        s.help = "Output scaling multiplier";
        e.settings << s;
    }
    {
        SettingSpec s;
        s.key = "max_limit";
        s.label = "Max Limit (0=Off)";
        s.kind = SettingSpec::Kind::Number;
        s.value = QVariant(0.0);
        s.low = 0; s.high = 1000000000; s.decimals = 2;
        s.send = SettingSpec::Send::Always;
        s.help = "Upper clamp limit (0.0 = unlimited)";
        e.settings << s;
    }
    return e;
}

ElementSpec min_max_hold_()
{
    ElementSpec e;
    e.type = "MIN_MAX_HOLD";
    e.dsp = true;
    e.name = "Min / Max Peak Hold";
    e.title = "Min/Max Hold";
    e.category = "Data Processing";
    e.standard = "DSP";
    e.summary = "Captures and holds running minimum, maximum, or span across scan cycles with reset";
    e.helpName = "Min/Max Hold";
    e.helpCategory = "Signal Conditioning";
    e.helpSummary = "Captures and holds running minimum, maximum, or span since last reset";
    e.details = "Tracks running minimum and maximum values seen since the last reset. Outputs selectable value (Peak Max, Peak Min, or Peak Span / Range) with synchronous reset.";
    e.formula = "mode 0: out = max_val (Peak Max)\nmode 1: out = min_val (Peak Min)\nmode 2: out = max_val - min_val (Span)";
    e.tags = {"data", "min", "max", "hold", "span", "peak", "envelope", "tracking"};
    e.color = QColor(69, 90, 100);
    e.priority = 93;
    e.inputs = {{"In", DataType::Float, "Input signal to track"},
                   {"Reset", DataType::Boolean, "Resets both min and max registers to current input sample"}};
    e.outputs = {{"Out", DataType::Float, "Selected peak hold value (Max, Min, or Span)"}};
    {
        SettingSpec s;
        s.key = "mode";
        s.label = "Tracking Mode";
        s.kind = SettingSpec::Kind::Word;
        s.value = QVariant(0);
        s.choices = {"Peak Maximum (0)", "Peak Minimum (1)", "Span / Range (2)"};
        s.choiceValues = {0, 1, 2};
        s.format = SettingSpec::Format::Int;
        s.bindable = false;
        s.send = SettingSpec::Send::Always;
        s.help = "Output mode: 0 = Peak Max, 1 = Peak Min, 2 = Peak Span (Max - Min)";
        s.docType = "Integer";
        e.settings << s;
    }
    return e;
}

} // namespace

QVector<QPointF> ElementSpecs::lutPoints(const QVariant& points)
{
    QVector<QPointF> list;
    if (points.typeId() == QMetaType::QString) {
        for (const QString& pair : points.toString().split(',', Qt::SkipEmptyParts)) {
            const QStringList xy = pair.split(':', Qt::SkipEmptyParts);
            if (xy.size() == 2) list.append(QPointF(xy[0].trimmed().toDouble(), xy[1].trimmed().toDouble()));
        }
    } else {
        // Older projects: a list of {x, y} or of [x, y]
        for (const QVariant& item : points.toList()) {
            if (item.typeId() == QMetaType::QVariantMap) list.append(QPointF(item.toMap().value("x").toDouble(), item.toMap().value("y").toDouble()));
            else if (item.toList().size() >= 2) list.append(QPointF(item.toList()[0].toDouble(), item.toList()[1].toDouble()));
        }
    }
    return list;
}

void ElementSpecs::addTimersAndSignals(QVector<ElementSpec>& specs)
{
    specs << ton_() << tof_() << tp_() << ctu_() << ctd_() << ctud_() << moving_avg_() << rate_limiter_() << deadband_() << washout_() << peak_detector_() << rms_() << median_filter_() << derivative_() << zero_crossing_() << lut_1d_() << totalizer_() << min_max_hold_();
}
