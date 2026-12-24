// The elements: their descriptions, their settings, and what they do on the real runtime
#include "stdafx.h"
#include "../boards/BoardProfile.h"
#include "../circuit/CanvasCircuit.h"
#include "../compiler/CircuitCompiler.h"
#include "../compiler/ElementWriting.h"
#include "../elements/ElementSpec.h"
#include "../elements/FilterDesign.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/DspPlotWidget.h"
#include "../panels/PropertiesPanel.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "ElementBench.h"
#include "TestSupport.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace LogicElements {

/** Analog Inputs & Dynamic Pin Typing & Scaling */
TEST(AnalogInputsAndScaling)
{
    // 1. AnalogInputNode defaults in Raw mode
    AnalogInputNode ain;
    TEST_ASSERT(ain.channel() == 0, "Default channel is 0");
    TEST_ASSERT(ain.mode() == "raw", "Default mode is raw");
    TEST_ASSERT(!ain.outputPins().isEmpty(), "AnalogInputNode has output pin");
    TEST_ASSERT(ain.outputPins().first()->dataType() == DataType::Integer, "Default raw mode pin type is Integer");
    TEST_ASSERT(ain.title() == "Analog In 0", "Default raw mode title is 'Analog In 0'");

    // 2. Custom channel and alias
    ain.setChannel(3);
    ain.setAlias("PRESSURE");
    TEST_ASSERT(ain.channel() == 3, "Channel updated to 3");
    TEST_ASSERT(ain.alias() == "PRESSURE", "Alias updated to PRESSURE");
    TEST_ASSERT(ain.title() == "PRESSURE", "Title is alias 'PRESSURE' when alias set");

    // 3. Dynamic switch to Float mode
    ain.setMode("float");
    ain.setRawMin(0.0);
    ain.setRawMax(4095.0);
    ain.setScaleMin(0.0);
    ain.setScaleMax(100.0);
    ain.setUnits("PSI");
    ain.setClamp(true);

    TEST_ASSERT(ain.mode() == "float", "Mode switched to float");
    TEST_ASSERT(ain.outputPins().first()->dataType() == DataType::Float, "Pin type dynamically changed to Float");
    TEST_ASSERT(ain.title() == "PRESSURE", "Title remains alias in float mode (scaling in tooltip)");
    TEST_ASSERT(ain.rawMin() == 0.0, "Raw min is 0.0");
    TEST_ASSERT(ain.rawMax() == 4095.0, "Raw max is 4095.0");
    TEST_ASSERT(ain.scaleMin() == 0.0, "Scale min is 0.0");
    TEST_ASSERT(ain.scaleMax() == 100.0, "Scale max is 100.0");
    TEST_ASSERT(ain.units() == "PSI", "Units is PSI");
    TEST_ASSERT(ain.clamp() == true, "Clamping is enabled");

    // 4. Circuit Compilation: Raw mode
    {
        NodeGraph graphRaw("AinRawGraph");
        AnalogInputNode* ainRaw = new AnalogInputNode();
        ainRaw->setChannel(1);
        ainRaw->setMode("raw");
        ainRaw->setTitle("AIN_RAW");
        ainRaw->setNodeId("NODE_AIN_RAW");
        graphRaw.addNode(ainRaw);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;
        CompileResult resRaw = compiler.compile(&graphRaw, nucleo);
        TEST_ASSERT(resRaw.success == true, "Raw AIN graph compilation succeeded");
        TEST_ASSERT(resRaw.ainCount == 1, "Raw AIN counted in result");
        TEST_ASSERT(resRaw.instructionCount == 0, "Raw AIN alone emits 0 instructions");
    }

    // 5. Circuit Compilation: Float mode with scaling into an AddNode
    {
        NodeGraph graphFloat("AinFloatGraph");
        AnalogInputNode* ainFlt = new AnalogInputNode();
        ainFlt->setChannel(0);
        ainFlt->setMode("float");
        ainFlt->setRawMin(0.0);
        ainFlt->setRawMax(4095.0);
        ainFlt->setScaleMin(0.0);
        ainFlt->setScaleMax(50.0);
        ainFlt->setUnits("Bar");
        ainFlt->setTitle("PRESS_AIN");
        ainFlt->setNodeId("NODE_AIN_FLT");

        NodeBase* addGate = specNode("ADD");
        addGate->setTitle("ADD_GATE");
        addGate->setNodeId("NODE_ADD_0");

        graphFloat.addNode(ainFlt);
        graphFloat.addNode(addGate);

        NodePin* ainOutPin = ainFlt->getPinByName("Val", PinType::Output);
        NodePin* addInAPin = addGate->getPinByName("A", PinType::Input);
        TEST_ASSERT(ainOutPin != nullptr && addInAPin != nullptr, "Pins for AIN -> ADD found");

        NodeConnection* conn = new NodeConnection(ainOutPin, addInAPin);
        graphFloat.addConnection(conn);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;
        CompileResult resFloat = compiler.compile(&graphFloat, nucleo, 0);

        TEST_ASSERT(resFloat.success == true, "Float AIN graph compilation succeeded");
        TEST_ASSERT(resFloat.ainCount == 1, "Float AIN counted in result");
        TEST_ASSERT(resFloat.instructionCount == 2, "Emitted 2 instructions (SCALE_F + ADD_F)");

        QString disasm = CircuitCompiler::disassemble(resFloat.binaryData);
        TEST_ASSERT(disasm.contains("SCALE_F"), "Disassembly contains SCALE_F");
        TEST_ASSERT(disasm.contains("%AIN[0]"), "Disassembly contains %AIN[0]");
        TEST_ASSERT(disasm.contains("SCL[0]"), "Disassembly contains SCL[0]");
        TEST_ASSERT(disasm.contains("ADD_F"), "Disassembly contains ADD_F");

        // With -O2, dead code elimination removes the unconnected ADD gate
        CompileResult resFloatO2 = compiler.compile(&graphFloat, nucleo, 2);
        TEST_ASSERT(resFloatO2.success == true, "Float AIN -O2 compilation succeeded");
        TEST_ASSERT(resFloatO2.eliminatedInstructions >= 1, "Dead code elimination removed unused ADD_F gate under -O2");
    }

    // 6. Validation against board limit: Pico only has 3 analog inputs (0..2).
    {
        NodeGraph graphPicoExceed("PicoExceedGraph");
        for (int i = 0; i < 4; ++i) {
            AnalogInputNode* n = new AnalogInputNode();
            n->setChannel(i);
            n->setTitle(QString("AIN_%1").arg(i));
            n->setNodeId(QString("NODE_AIN_%1").arg(i));
            graphPicoExceed.addNode(n);
        }
        BoardProfile pico = BoardProfile::builtinProfiles()["RP2040-Pico"];
        CircuitCompiler compiler;
        CompileResult resPico = compiler.compile(&graphPicoExceed, pico);
        TEST_ASSERT(resPico.success == false, "Pico compilation fails when exceeding 3 analog inputs");
        TEST_ASSERT(resPico.errorMessage.contains("Analog Inputs exceed limit"), "Error mentions analog input limit");
    }
}

/** Digital Signal Processing (DSP) Filter Nodes and Compilation */
TEST(DspFilterNodesAndCompilation)
{
    // 1. Verify instantiation, pin configurations, and property defaults for all 8 DSP nodes
    {
        std::unique_ptr<NodeBase> lpfOwner(specNode("LPF"));
        NodeBase& lpf = *lpfOwner;
        TEST_ASSERT(lpf.nodeType() == "LPF", "LpfNode nodeType is LPF");
        TEST_ASSERT(lpf.inputPins().size() == 1, "LpfNode has 1 input pin");
        TEST_ASSERT(lpf.outputPins().size() == 1, "LpfNode has 1 output pin");
        TEST_ASSERT(lpf.inputPins()[0]->dataType() == DataType::Float, "LpfNode input pin is DataType::Float");
        TEST_ASSERT(lpf.outputPins()[0]->dataType() == DataType::Float, "LpfNode output pin is DataType::Float");
        TEST_ASSERT(lpf.getProperty("alpha").toDouble() == 0.2, "LpfNode default alpha is 0.2");
        lpf.setProperty("alpha", 0.35);
        TEST_ASSERT(lpf.getProperty("alpha").toDouble() == 0.35, "LpfNode alpha updated to 0.35");

        std::unique_ptr<NodeBase> biquadOwner(specNode("BIQUAD"));
        NodeBase& biquad = *biquadOwner;
        TEST_ASSERT(biquad.nodeType() == "BIQUAD", "BiquadNode nodeType is BIQUAD");
        TEST_ASSERT(biquad.inputPins().size() == 1, "BiquadNode has 1 input pin");
        TEST_ASSERT(biquad.outputPins().size() == 1, "BiquadNode has 1 output pin");
        TEST_ASSERT(biquad.inputPins()[0]->dataType() == DataType::Float, "BiquadNode input pin is DataType::Float");
        TEST_ASSERT(biquad.outputPins()[0]->dataType() == DataType::Float, "BiquadNode output pin is DataType::Float");
        TEST_ASSERT(biquad.getProperty("filter_type").toString() == "Lowpass", "BiquadNode default filterType is Lowpass");
        TEST_ASSERT(biquad.getProperty("b0").toDouble() == 0.25, "BiquadNode default b0 is 0.25");
        TEST_ASSERT(biquad.getProperty("b1").toDouble() == 0.5, "BiquadNode default b1 is 0.5");
        TEST_ASSERT(biquad.getProperty("b2").toDouble() == 0.25, "BiquadNode default b2 is 0.25");
        biquad.setProperty("filter_type", "Highpass");
        biquad.setProperty("b0", 0.3);
        TEST_ASSERT(biquad.getProperty("filter_type").toString() == "Highpass", "BiquadNode filterType updated to Highpass");
        TEST_ASSERT(biquad.getProperty("b0").toDouble() == 0.3, "BiquadNode b0 updated to 0.3");

        std::unique_ptr<NodeBase> firOwner(specNode("FIR_FILTER"));
        NodeBase& fir = *firOwner;
        TEST_ASSERT(fir.nodeType() == "FIR_FILTER", "FirFilterNode nodeType is FIR_FILTER");
        TEST_ASSERT(fir.inputPins().size() == 1, "FirFilterNode has 1 input pin");
        TEST_ASSERT(fir.outputPins().size() == 1, "FirFilterNode has 1 output pin");
        TEST_ASSERT(fir.inputPins()[0]->dataType() == DataType::Float, "FirFilterNode input pin is DataType::Float");
        TEST_ASSERT(fir.outputPins()[0]->dataType() == DataType::Float, "FirFilterNode output pin is DataType::Float");
        TEST_ASSERT(FilterDesign::firTaps(fir) == 16, "FirFilterNode default taps is 16");
        TEST_ASSERT(fir.getProperty("filter_type").toString() == "Lowpass", "FirFilterNode default filterType is Lowpass");
        TEST_ASSERT(fir.getProperty("window_type").toString() == "Hamming", "FirFilterNode default windowType is Hamming");
        TEST_ASSERT(FilterDesign::firCoefficients(fir).size() == 16, "FirFilterNode has 16 parsed coefficients");

        // Test windowed-sinc synthesis
        FilterDesign::setFirTaps(fir, 32);
        fir.setProperty("cutoff_hz", 150.0);
        fir.setProperty("window_type", "Blackman");
        FilterDesign::designFir(fir, 1000.0);
        TEST_ASSERT(FilterDesign::firTaps(fir) == 32, "FirFilterNode taps updated to 32");
        TEST_ASSERT(FilterDesign::firCoefficients(fir).size() == 32, "FirFilterNode generated 32 synthesized coefficients");

        // Test DC gain normalization for Lowpass (sum of coefficients ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â°ÃƒÆ’Ã¢â‚¬Â¹ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â  1.0)
        double dcSum = 0.0;
        for (double c : FilterDesign::firCoefficients(fir)) dcSum += c;
        TEST_ASSERT(std::abs(dcSum - 1.0) < 0.01, "Lowpass FIR coefficients sum to 1.0 (unity DC gain)");

        // Test Highpass synthesis
        fir.setProperty("filter_type", "Highpass");
        fir.setProperty("cutoff_hz", 200.0);
        FilterDesign::designFir(fir, 1000.0);
        double nyqSum = 0.0;
        QVector<double> hpCoeffs = FilterDesign::firCoefficients(fir);
        for (int i = 0; i < hpCoeffs.size(); ++i) nyqSum += hpCoeffs[i] * ((i % 2 == 0) ? 1.0 : -1.0);
        TEST_ASSERT(std::abs(nyqSum - 1.0) < 0.02, "Highpass FIR coefficients normalize to unity gain at Nyquist");

        // Test Moving Average FIR mode
        fir.setProperty("filter_type", "Moving Average");
        FilterDesign::setFirTaps(fir, 10);
        FilterDesign::designFir(fir, 1000.0);
        TEST_ASSERT(FilterDesign::firCoefficients(fir).size() == 10, "Moving Average FIR has 10 taps");
        TEST_ASSERT(std::abs(FilterDesign::firCoefficients(fir)[0] - 0.1) < 0.001, "Moving Average tap weight is 1/N = 0.1");

        // Test DspPlotWidget calculations
        LogicElements::DspPlotWidget plot;
        plot.setFirData(FilterDesign::firCoefficients(fir), 1000.0, 150.0);
        plot.setShowStemPlot(true);
        TEST_ASSERT(plot.showStemPlot() == true, "DspPlotWidget showStemPlot toggled to true");
        plot.setShowStemPlot(false);
        TEST_ASSERT(plot.showStemPlot() == false, "DspPlotWidget showStemPlot toggled to false");

        plot.setBiquadData(0.25, 0.5, 0.25, 0.0, 0.0, 1000.0, 100.0);
        plot.setDeadbandData(2.5, 0.0);
        plot.setRateLimiterData(5.0, 5.0);
        plot.setPidStepResponse(2.0, 0.5, 0.1, 0.01, -100.0, 100.0);
        plot.setLpfStepResponse(0.2, 1000.0);
        plot.setWashoutStepResponse(0.9, 1000.0);
        plot.clearPlot();

        TEST_ASSERT(NodeFactory::instance()->isValidNodeType("FIR_FILTER"), "FIR_FILTER is a registered node type");
        TEST_ASSERT(NodeFactory::instance()->getNodeMetadata("FIR_FILTER").category == "DSP & Filtering", "FIR_FILTER category is DSP & Filtering");

        std::unique_ptr<NodeBase> mavgOwner(specNode("MOVING_AVG"));
        NodeBase& mavg = *mavgOwner;
        TEST_ASSERT(mavg.nodeType() == "MOVING_AVG", "MovingAvgNode nodeType is MOVING_AVG");
        TEST_ASSERT(mavg.inputPins().size() == 1, "MovingAvgNode has 1 input pin");
        TEST_ASSERT(mavg.outputPins().size() == 1, "MovingAvgNode has 1 output pin");
        TEST_ASSERT(mavg.getProperty("window_size").toInt() == 8, "MovingAvgNode default window size is 8");
        mavg.setProperty("window_size", 16);
        TEST_ASSERT(mavg.getProperty("window_size").toInt() == 16, "MovingAvgNode window size updated to 16");

        std::unique_ptr<NodeBase> rlimOwner(specNode("RATE_LIMITER"));
        NodeBase& rlim = *rlimOwner;
        TEST_ASSERT(rlim.nodeType() == "RATE_LIMITER", "RateLimiterNode nodeType is RATE_LIMITER");
        TEST_ASSERT(rlim.inputPins().size() == 1, "RateLimiterNode has 1 input pin");
        TEST_ASSERT(rlim.outputPins().size() == 1, "RateLimiterNode has 1 output pin");
        TEST_ASSERT(rlim.getProperty("rising_rate").toDouble() == 10.0, "RateLimiterNode default risingRate is 10.0");
        TEST_ASSERT(rlim.getProperty("falling_rate").toDouble() == 10.0, "RateLimiterNode default fallingRate is 10.0");
        rlim.setProperty("rising_rate", 50.0);
        rlim.setProperty("falling_rate", 25.0);
        TEST_ASSERT(rlim.getProperty("rising_rate").toDouble() == 50.0, "RateLimiterNode risingRate updated to 50.0");
        TEST_ASSERT(rlim.getProperty("falling_rate").toDouble() == 25.0, "RateLimiterNode fallingRate updated to 25.0");

        std::unique_ptr<NodeBase> dbandOwner(specNode("DEADBAND"));
        NodeBase& dband = *dbandOwner;
        TEST_ASSERT(dband.nodeType() == "DEADBAND", "DeadbandNode nodeType is DEADBAND");
        TEST_ASSERT(dband.inputPins().size() == 1, "DeadbandNode has 1 input pin");
        TEST_ASSERT(dband.outputPins().size() == 1, "DeadbandNode has 1 output pin");
        TEST_ASSERT(dband.getProperty("threshold").toDouble() == 1.0, "DeadbandNode default threshold is 1.0");
        TEST_ASSERT(dband.getProperty("center").toDouble() == 0.0, "DeadbandNode default center is 0.0");
        dband.setProperty("threshold", 1.5);
        dband.setProperty("center", 2.0);
        TEST_ASSERT(dband.getProperty("threshold").toDouble() == 1.5, "DeadbandNode threshold updated to 1.5");
        TEST_ASSERT(dband.getProperty("center").toDouble() == 2.0, "DeadbandNode center updated to 2.0");

        std::unique_ptr<NodeBase> washOwner(specNode("WASHOUT"));
        NodeBase& wash = *washOwner;
        TEST_ASSERT(wash.nodeType() == "WASHOUT", "WashoutNode nodeType is WASHOUT");
        TEST_ASSERT(wash.inputPins().size() == 1, "WashoutNode has 1 input pin");
        TEST_ASSERT(wash.outputPins().size() == 1, "WashoutNode has 1 output pin");
        TEST_ASSERT(wash.getProperty("alpha").toDouble() == 0.95, "WashoutNode default alpha is 0.95");
        wash.setProperty("alpha", 0.90);
        TEST_ASSERT(wash.getProperty("alpha").toDouble() == 0.90, "WashoutNode alpha updated to 0.90");

        std::unique_ptr<NodeBase> peakOwner(specNode("PEAK_DETECTOR"));
        NodeBase& peak = *peakOwner;
        TEST_ASSERT(peak.nodeType() == "PEAK_DETECTOR", "PeakDetectorNode nodeType is PEAK_DETECTOR");
        TEST_ASSERT(peak.inputPins().size() == 1, "PeakDetectorNode has 1 input pin");
        TEST_ASSERT(peak.outputPins().size() == 1, "PeakDetectorNode has 1 output pin");
        TEST_ASSERT(peak.inputPins()[0]->dataType() == DataType::Float, "PeakDetectorNode In pin is Float");
        TEST_ASSERT(peak.getProperty("decay_rate").toDouble() == 0.995, "PeakDetectorNode default decayRate is 0.995");
        peak.setProperty("decay_rate", 0.99);
        TEST_ASSERT(peak.getProperty("decay_rate").toDouble() == 0.99, "PeakDetectorNode decayRate updated to 0.99");

        std::unique_ptr<NodeBase> rmsOwner(specNode("RMS"));
        NodeBase& rms = *rmsOwner;
        TEST_ASSERT(rms.nodeType() == "RMS", "RmsNode nodeType is RMS");
        TEST_ASSERT(rms.inputPins().size() == 1, "RmsNode has 1 input pin");
        TEST_ASSERT(rms.outputPins().size() == 1, "RmsNode has 1 output pin");
        TEST_ASSERT(rms.getProperty("window_size").toInt() == 16, "RmsNode default windowSize is 16");
        rms.setProperty("window_size", 32);
        TEST_ASSERT(rms.getProperty("window_size").toInt() == 32, "RmsNode windowSize updated to 32");
    }

    // 2. Verify NodeFactory palette registration and creation for DSP nodes
    {
        QStringList dspTypes = { "LPF", "BIQUAD", "FIR_FILTER", "PID", "MOVING_AVG", "RATE_LIMITER", "DEADBAND", "WASHOUT", "PEAK_DETECTOR", "RMS" };
        for (const QString& typeId : dspTypes) {
            TEST_ASSERT(NodeFactory::instance()->getAvailableNodeTypes().contains(typeId),
                        QString("NodeFactory contains DSP node type: %1").arg(typeId).toLocal8Bit().constData());
            NodeMetadata meta = NodeFactory::instance()->getNodeMetadata(typeId);
            TEST_ASSERT(meta.category == "DSP & Filtering",
                        QString("Node %1 category is 'DSP & Filtering'").arg(typeId).toLocal8Bit().constData());
            NodeBase* created = NodeFactory::instance()->createNode(typeId);
            TEST_ASSERT(created != nullptr,
                        QString("NodeFactory::createNode successfully created %1").arg(typeId).toLocal8Bit().constData());
            delete created;
        }
    }

    // 3. PropertiesPanel dispatch test for DSP nodes
    {
        PropertiesPanel panel;
        std::unique_ptr<NodeBase> lpfOwner(specNode("LPF"));
        NodeBase& lpf = *lpfOwner;
        panel.setNode(&lpf);
        TEST_ASSERT(panel.currentNode() == &lpf, "LpfNode bound to properties panel");

        std::unique_ptr<NodeBase> biquadOwner(specNode("BIQUAD"));
        NodeBase& biquad = *biquadOwner;
        panel.setNode(&biquad);
        TEST_ASSERT(panel.currentNode() == &biquad, "BiquadNode bound to properties panel");

        std::unique_ptr<NodeBase> firNodeOwner(specNode("FIR_FILTER"));
        NodeBase& firNode = *firNodeOwner;
        panel.setNode(&firNode);
        TEST_ASSERT(panel.currentNode() == &firNode, "FirFilterNode bound to properties panel");

        std::unique_ptr<NodeBase> mavgOwner(specNode("MOVING_AVG"));
        NodeBase& mavg = *mavgOwner;
        panel.setNode(&mavg);
        TEST_ASSERT(panel.currentNode() == &mavg, "MovingAvgNode bound to properties panel");

        std::unique_ptr<NodeBase> rlimOwner(specNode("RATE_LIMITER"));
        NodeBase& rlim = *rlimOwner;
        panel.setNode(&rlim);
        TEST_ASSERT(panel.currentNode() == &rlim, "RateLimiterNode bound to properties panel");

        std::unique_ptr<NodeBase> dbandOwner(specNode("DEADBAND"));
        NodeBase& dband = *dbandOwner;
        panel.setNode(&dband);
        TEST_ASSERT(panel.currentNode() == &dband, "DeadbandNode bound to properties panel");

        std::unique_ptr<NodeBase> washOwner(specNode("WASHOUT"));
        NodeBase& wash = *washOwner;
        panel.setNode(&wash);
        TEST_ASSERT(panel.currentNode() == &wash, "WashoutNode bound to properties panel");

        std::unique_ptr<NodeBase> peakOwner(specNode("PEAK_DETECTOR"));
        NodeBase& peak = *peakOwner;
        panel.setNode(&peak);
        TEST_ASSERT(panel.currentNode() == &peak, "PeakDetectorNode bound to properties panel");

        std::unique_ptr<NodeBase> rmsOwner(specNode("RMS"));
        NodeBase& rms = *rmsOwner;
        panel.setNode(&rms);
        TEST_ASSERT(panel.currentNode() == &rms, "RmsNode bound to properties panel");
    }

    // 4. Circuit graph construction, JSON serialization, and compilation to bytecode
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("DspCircuitGraph", &proj);
        proj.addGraph(g);

        AnalogInputNode* ain = new AnalogInputNode();
        ain->setMode("float");
        ain->setChannel(0);
        ain->setNodeId("%AIN0");
        g->addNode(ain);

        NodeBase* lpf = specNode("LPF");
        lpf->setProperty("alpha", 0.2);
        lpf->setNodeId("LPF0");
        g->addNode(lpf);

        NodeBase* rate = specNode("RATE_LIMITER");
        rate->setProperty("rising_rate", 50.0);
        rate->setProperty("falling_rate", 50.0);
        rate->setNodeId("RATE0");
        g->addNode(rate);

        FloatRegisterNode* freg = new FloatRegisterNode();
        freg->setAddress("%F0");
        freg->setNodeId("FREG0");
        g->addNode(freg);

        NodeBase* firNode = specNode("FIR_FILTER");
        firNode->setNodeId("FIR0");
        FilterDesign::setFirTaps(*firNode, 16);
        FilterDesign::designFir(*firNode, 1000.0);
        g->addNode(firNode);

        g->addConnection(new NodeConnection(ain->outputPins().first(), lpf->inputPins().first()));
        g->addConnection(new NodeConnection(lpf->outputPins().first(), rate->inputPins().first()));
        g->addConnection(new NodeConnection(rate->outputPins().first(), freg->inputPins().first()));

        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(g->nodes(), g->connections()), stm32);
        TEST_ASSERT(jsonStr.contains("\"LPF\""), "Serialized circuit JSON contains LPF node");
        TEST_ASSERT(jsonStr.contains("\"RATE_LIMITER\""), "Serialized circuit JSON contains RATE_LIMITER node");
        TEST_ASSERT(jsonStr.contains("\"HDL_BLOCK\""), "The FIR filter goes out as an HDL block");

        CircuitCompiler comp;
        CompileResult res = comp.compile(&proj, stm32);
        TEST_ASSERT(res.success == true, QString("CircuitCompiler::compile succeeded for circuit containing DSP nodes: %1").arg(res.errorMessage));
        TEST_ASSERT(res.disassemblyText.contains("LPF_1P"), "Disassembly contains LPF_1P instruction");
        TEST_ASSERT(res.disassemblyText.contains("RATE_LIMITER"), "Disassembly contains RATE_LIMITER instruction");
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary bytecode is non-empty");

        // 5. Enforce board features and limits
        BoardProfile noDspProfile = stm32;
        BoardFeatures noDspFeat = noDspProfile.features();
        noDspFeat.dsp = false;
        noDspProfile.setFeatures(noDspFeat);
        CompileResult resNoDsp = comp.compile(&proj, noDspProfile);
        TEST_ASSERT(resNoDsp.success == false, "Compilation fails when target board has dsp = false");
        TEST_ASSERT(resNoDsp.errorMessage.contains("DSP", Qt::CaseInsensitive), "Error message indicates DSP feature is disabled on board");

        BoardProfile lowDspProfile = stm32;
        BoardLimits lowDspLim = lowDspProfile.limits();
        lowDspLim.workspaceBytes = 4; // Circuit has 2 DSP blocks requiring state workspace > 4 bytes
        lowDspProfile.setLimits(lowDspLim);
        CompileResult resLowDsp = comp.compile(&proj, lowDspProfile);
        TEST_ASSERT(resLowDsp.success == false, "Compilation fails when circuit DSP state exceeds board workspace limit");
    }
}

/** Data Processing & Advanced DSP Nodes (Median, Derivative, Zero-Crossing, LUT 1D, Totalizer, Min/Max Hold) */
TEST(DataProcessingAndAdvancedDspNodes)
{
    // 1. Factory registration verification
    QStringList availTypes = NodeFactory::instance()->getAvailableNodeTypes();
    TEST_ASSERT(availTypes.contains("MEDIAN_FILTER"), "NodeFactory contains MEDIAN_FILTER");
    TEST_ASSERT(availTypes.contains("DERIVATIVE"), "NodeFactory contains DERIVATIVE");
    TEST_ASSERT(availTypes.contains("ZERO_CROSSING"), "NodeFactory contains ZERO_CROSSING");
    TEST_ASSERT(availTypes.contains("LUT_1D"), "NodeFactory contains LUT_1D");
    TEST_ASSERT(availTypes.contains("TOTALIZER"), "NodeFactory contains TOTALIZER");
    TEST_ASSERT(availTypes.contains("MIN_MAX_HOLD"), "NodeFactory contains MIN_MAX_HOLD");

    // Categories
    QStringList dspTypes = NodeFactory::instance()->getNodeTypesByCategory("DSP & Filtering");
    TEST_ASSERT(dspTypes.contains("MEDIAN_FILTER"), "MEDIAN_FILTER categorized under 'DSP & Filtering'");
    TEST_ASSERT(dspTypes.contains("DERIVATIVE"), "DERIVATIVE categorized under 'DSP & Filtering'");
    TEST_ASSERT(dspTypes.contains("ZERO_CROSSING"), "ZERO_CROSSING categorized under 'DSP & Filtering'");

    QStringList dpTypes = NodeFactory::instance()->getNodeTypesByCategory("Data Processing");
    TEST_ASSERT(dpTypes.contains("LUT_1D"), "LUT_1D categorized under 'Data Processing'");
    TEST_ASSERT(dpTypes.contains("TOTALIZER"), "TOTALIZER categorized under 'Data Processing'");
    TEST_ASSERT(dpTypes.contains("MIN_MAX_HOLD"), "MIN_MAX_HOLD categorized under 'Data Processing'");

    // 2. Node instantiation and properties verification
    {
        std::unique_ptr<NodeBase> medOwner(specNode("MEDIAN_FILTER"));
        NodeBase& med = *medOwner;
        TEST_ASSERT(med.getProperty("window_size").toInt() == 5, "MedianFilterNode default window size is 5");
        med.setProperty("window_size", 7);
        TEST_ASSERT(med.getProperty("window_size").toInt() == 7, "MedianFilterNode setWindowSize updates property");

        std::unique_ptr<NodeBase> derivOwner(specNode("DERIVATIVE"));
        NodeBase& deriv = *derivOwner;
        TEST_ASSERT(qFuzzyCompare(deriv.getProperty("alpha").toDouble(), 0.8), "DerivativeNode default alpha is 0.8");
        TEST_ASSERT(qFuzzyCompare(deriv.getProperty("gain").toDouble(), 1.0), "DerivativeNode default gain is 1.0");
        deriv.setProperty("alpha", 0.5);
        deriv.setProperty("gain", 100.0);
        TEST_ASSERT(qFuzzyCompare(deriv.getProperty("alpha").toDouble(), 0.5), "DerivativeNode setAlpha updates value");
        TEST_ASSERT(qFuzzyCompare(deriv.getProperty("gain").toDouble(), 100.0), "DerivativeNode setGain updates value");

        std::unique_ptr<NodeBase> zcOwner(specNode("ZERO_CROSSING"));
        NodeBase& zc = *zcOwner;
        TEST_ASSERT(qFuzzyCompare(zc.getProperty("hysteresis").toDouble(), 0.05), "ZeroCrossingNode default hysteresis is 0.05");
        zc.setProperty("hysteresis", 1.2);
        TEST_ASSERT(qFuzzyCompare(zc.getProperty("hysteresis").toDouble(), 1.2), "ZeroCrossingNode setHysteresis updates value");

        std::unique_ptr<NodeBase> lutOwner(specNode("LUT_1D"));
        NodeBase& lut = *lutOwner;
        TEST_ASSERT(lut.getProperty("points").toString().contains("0:0"), "Lut1DNode default points contains 0:0");
        lut.setProperty("points", "0:0, 50:100, 100:250");
        TEST_ASSERT(lut.getProperty("points").toString() == "0:0, 50:100, 100:250", "Lut1DNode setPoints updates string");

        std::unique_ptr<NodeBase> totOwner(specNode("TOTALIZER"));
        NodeBase& tot = *totOwner;
        TEST_ASSERT(qFuzzyCompare(tot.getProperty("time_base_sec").toDouble(), 60.0), "TotalizerNode default time base is 60.0 (Minutes)");
        TEST_ASSERT(qFuzzyCompare(tot.getProperty("scale_factor").toDouble(), 1.0), "TotalizerNode default scale is 1.0");
        TEST_ASSERT(qFuzzyCompare(tot.getProperty("max_limit").toDouble(), 0.0), "TotalizerNode default max limit is 0.0");
        tot.setProperty("time_base_sec", 3600.0);
        tot.setProperty("scale_factor", 0.001);
        tot.setProperty("max_limit", 10000.0);
        TEST_ASSERT(qFuzzyCompare(tot.getProperty("time_base_sec").toDouble(), 3600.0), "TotalizerNode setTimeBase updates value");
        TEST_ASSERT(qFuzzyCompare(tot.getProperty("scale_factor").toDouble(), 0.001), "TotalizerNode setScale updates value");
        TEST_ASSERT(qFuzzyCompare(tot.getProperty("max_limit").toDouble(), 10000.0), "TotalizerNode setMaxLimit updates value");

        std::unique_ptr<NodeBase> mmOwner(specNode("MIN_MAX_HOLD"));
        NodeBase& mm = *mmOwner;
        TEST_ASSERT(mm.getProperty("mode").toInt() == 0, "MinMaxHoldNode default mode is 0 (Max)");
        mm.setProperty("mode", 2);
        TEST_ASSERT(mm.getProperty("mode").toInt() == 2, "MinMaxHoldNode setMode updates value to 2 (Span)");
    }

    // 3. PropertiesPanel Inspection Test
    {
        PropertiesPanel panel;
        std::unique_ptr<NodeBase> medOwner(specNode("MEDIAN_FILTER"));
        NodeBase& med = *medOwner;
        panel.setNode(&med);
        TEST_ASSERT(panel.propertiesTable() != nullptr, "PropertiesPanel populated for MedianFilterNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for MedianFilterNode");

        std::unique_ptr<NodeBase> derivOwner(specNode("DERIVATIVE"));
        NodeBase& deriv = *derivOwner;
        panel.setNode(&deriv);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 3, "PropertiesPanel has rows for DerivativeNode");

        std::unique_ptr<NodeBase> zcOwner(specNode("ZERO_CROSSING"));
        NodeBase& zc = *zcOwner;
        panel.setNode(&zc);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for ZeroCrossingNode");

        std::unique_ptr<NodeBase> lutOwner(specNode("LUT_1D"));
        NodeBase& lut = *lutOwner;
        panel.setNode(&lut);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for Lut1DNode");

        std::unique_ptr<NodeBase> totOwner(specNode("TOTALIZER"));
        NodeBase& tot = *totOwner;
        panel.setNode(&tot);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "PropertiesPanel has rows for TotalizerNode");

        std::unique_ptr<NodeBase> mmOwner(specNode("MIN_MAX_HOLD"));
        NodeBase& mm = *mmOwner;
        panel.setNode(&mm);
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel has rows for MinMaxHoldNode");
    }

    // 4. Circuit Compilation & Disassembly Test with CircuitCompiler
    {
        ProjectModel proj;
        NodeGraph* g = new NodeGraph("DataProcessingGraph", &proj);
        proj.addGraph(g);

        AnalogInputNode* ain = new AnalogInputNode();
        ain->setChannel(0);
        ain->setMode("float");
        ain->setTitle("FLOW_SENSOR");
        ain->setNodeId("AIN_0");
        g->addNode(ain);

        NodeBase* med = specNode("MEDIAN_FILTER");
        med->setProperty("window_size", 5);
        med->setTitle("FLOW_MED");
        med->setNodeId("MED_0");
        g->addNode(med);

        NodeBase* deriv = specNode("DERIVATIVE");
        deriv->setProperty("alpha", 0.8);
        deriv->setProperty("gain", 10.0);
        deriv->setTitle("FLOW_ROC");
        deriv->setNodeId("DERIV_0");
        g->addNode(deriv);

        NodeBase* zc = specNode("ZERO_CROSSING");
        zc->setProperty("hysteresis", 0.5);
        zc->setTitle("TURBINE_HZ");
        zc->setNodeId("ZC_0");
        g->addNode(zc);

        NodeBase* lut = specNode("LUT_1D");
        lut->setProperty("points", "0:0, 100:10");
        lut->setTitle("FLOW_CAL");
        lut->setNodeId("LUT_0");
        g->addNode(lut);

        NodeBase* tot = specNode("TOTALIZER");
        tot->setProperty("time_base_sec", 60.0);
        tot->setTitle("FLOW_TOTAL");
        tot->setNodeId("TOT_0");
        g->addNode(tot);

        NodeBase* mm = specNode("MIN_MAX_HOLD");
        mm->setProperty("mode", 0);
        mm->setTitle("PEAK_FLOW");
        mm->setNodeId("MM_0");
        g->addNode(mm);

        FloatRegisterNode* r1 = new FloatRegisterNode();
        r1->setTitle("REG_TOTAL");
        r1->setNodeId("FREG_0");
        g->addNode(r1);

        g->addConnection(new NodeConnection(ain->outputPins().first(), med->inputPins().first()));
        g->addConnection(new NodeConnection(med->outputPins().first(), tot->inputPins().first()));
        g->addConnection(new NodeConnection(tot->outputPins().first(), r1->inputPins().first()));

        BoardProfile stm32 = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(g->nodes(), g->connections()), stm32);
        TEST_ASSERT(jsonStr.contains("\"MEDIAN_FILTER\""), "JSON serialization contains MEDIAN_FILTER");
        TEST_ASSERT(jsonStr.contains("\"TOTALIZER\""), "JSON serialization contains TOTALIZER");
        TEST_ASSERT(jsonStr.contains("\"time_base_sec\""), "JSON serialization contains canonical time_base_sec for TOTALIZER");
        TEST_ASSERT(jsonStr.contains("\"scale_factor\""), "JSON serialization contains canonical scale_factor for TOTALIZER");
        TEST_ASSERT(jsonStr.contains("\"LUT_1D\""), "JSON serialization contains LUT_1D");
        TEST_ASSERT(jsonStr.contains("\"num_points\""), "JSON serialization contains canonical num_points for LUT_1D");
        TEST_ASSERT(jsonStr.contains("\"x\""), "JSON serialization contains canonical x array for LUT_1D");
        TEST_ASSERT(jsonStr.contains("\"y\""), "JSON serialization contains canonical y array for LUT_1D");

        CircuitCompiler comp;
        CompileResult res = comp.compile(&proj, stm32);
        TEST_ASSERT(res.success == true, "CircuitCompiler succeeds on Data Processing & DSP circuit");
        TEST_ASSERT(res.disassemblyText.contains("MEDIAN"), "Disassembly contains MEDIAN instruction");
        TEST_ASSERT(res.disassemblyText.contains("TOTALIZER"), "Disassembly contains TOTALIZER instruction");
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated bytecode binary is non-empty");
    }
}

/** Complex Data Types, Phasors, Protection Elements & Circuit Compilation */
TEST(ComplexElementsProtectionAndMath)
{
    // 1. DataType::Complex string conversion and pin coloring
    TEST_ASSERT(dataTypeToString(DataType::Complex) == "Complex", "DataType::Complex string representation is 'Complex'");
    {
        NodePin cPin("TestPin", PinType::Output, DataType::Complex);
        TEST_ASSERT(cPin.dataType() == DataType::Complex, "NodePin data type is Complex");
        TEST_ASSERT(cPin.color() == ThemeManager::instance()->currentTheme().pinComplex, "NodePin with DataType::Complex renders theme.pinComplex");
    }

    // 2. ComplexRegisterNode (%C)
    {
        ComplexRegisterNode cReg;
        TEST_ASSERT(cReg.nodeType() == "ComplexRegister", "ComplexRegisterNode type is ComplexRegister");
        TEST_ASSERT(cReg.address() == "%C0", "ComplexRegisterNode default address is %C0");
        TEST_ASSERT(cReg.inputPins().size() == 1, "ComplexRegisterNode has 1 input pin");
        TEST_ASSERT(cReg.outputPins().size() == 1, "ComplexRegisterNode has 1 output pin");
        TEST_ASSERT(cReg.inputPins()[0]->dataType() == DataType::Complex, "ComplexRegisterNode input pin is Complex");
        TEST_ASSERT(cReg.outputPins()[0]->dataType() == DataType::Complex, "ComplexRegisterNode output pin is Complex");
        TEST_ASSERT(cReg.inputPins()[0]->name() == "In", "ComplexRegisterNode input pin name is 'In'");
        TEST_ASSERT(cReg.outputPins()[0]->name() == "Out", "ComplexRegisterNode output pin name is 'Out'");

        cReg.setAlias("VCALC");
        TEST_ASSERT(cReg.alias() == "VCALC", "ComplexRegisterNode alias set to VCALC");
        TEST_ASSERT(cReg.title() == "VCALC", "ComplexRegisterNode title updates to alias");
    }

    // 3. Complex Arithmetic Operators (CADD, CSUB, CMUL, CDIV)
    {
        std::unique_ptr<NodeBase> caddOwner(specNode("CADD"));
        NodeBase& cadd = *caddOwner;
        TEST_ASSERT(cadd.nodeType() == "CADD", "CAddNode type is CADD");
        TEST_ASSERT(cadd.inputPins().size() == 2, "CAddNode has 2 input pins");
        TEST_ASSERT(cadd.outputPins().size() == 1, "CAddNode has 1 output pin");
        TEST_ASSERT(cadd.inputPins()[0]->dataType() == DataType::Complex, "CAddNode input A is Complex");
        TEST_ASSERT(cadd.inputPins()[1]->dataType() == DataType::Complex, "CAddNode input B is Complex");
        TEST_ASSERT(cadd.outputPins()[0]->dataType() == DataType::Complex, "CAddNode output is Complex");

        std::unique_ptr<NodeBase> csubOwner(specNode("CSUB"));
        NodeBase& csub = *csubOwner;
        TEST_ASSERT(csub.nodeType() == "CSUB", "CSubNode type is CSUB");
        TEST_ASSERT(csub.inputPins().size() == 2 && csub.outputPins().size() == 1, "CSubNode has 2 inputs and 1 output");
        TEST_ASSERT(csub.inputPins()[0]->dataType() == DataType::Complex, "CSubNode inputs are Complex");

        std::unique_ptr<NodeBase> cmulOwner(specNode("CMUL"));
        NodeBase& cmul = *cmulOwner;
        TEST_ASSERT(cmul.nodeType() == "CMUL", "CMulNode type is CMUL");
        TEST_ASSERT(cmul.inputPins().size() == 2 && cmul.outputPins().size() == 1, "CMulNode has 2 inputs and 1 output");

        std::unique_ptr<NodeBase> cdivOwner(specNode("CDIV"));
        NodeBase& cdiv = *cdivOwner;
        TEST_ASSERT(cdiv.nodeType() == "CDIV", "CDivNode type is CDIV");
        TEST_ASSERT(cdiv.inputPins().size() == 2 && cdiv.outputPins().size() == 1, "CDivNode has 2 inputs and 1 output");
    }

    // 4. Phasor & Complex Conversions
    {
        std::unique_ptr<NodeBase> c2pOwner(specNode("COMPLEX2POLAR"));
        NodeBase& c2p = *c2pOwner;
        TEST_ASSERT(c2p.nodeType() == "COMPLEX2POLAR", "Complex2PolarNode type is COMPLEX2POLAR");
        TEST_ASSERT(c2p.inputPins().size() == 1, "Complex2PolarNode has 1 input");
        TEST_ASSERT(c2p.inputPins()[0]->dataType() == DataType::Complex, "Complex2PolarNode input is Complex");
        TEST_ASSERT(c2p.outputPins().size() == 2, "Complex2PolarNode has 2 outputs");
        TEST_ASSERT(c2p.outputPins()[0]->name() == "Mag" && c2p.outputPins()[0]->dataType() == DataType::Float, "Complex2PolarNode out 0 is Mag (Float)");
        TEST_ASSERT(c2p.outputPins()[1]->name() == "Ang" && c2p.outputPins()[1]->dataType() == DataType::Float, "Complex2PolarNode out 1 is Ang (Float)");

        std::unique_ptr<NodeBase> c2rOwner(specNode("COMPLEX2RECT"));
        NodeBase& c2r = *c2rOwner;
        TEST_ASSERT(c2r.nodeType() == "COMPLEX2RECT", "Complex2RectNode type is COMPLEX2RECT");
        TEST_ASSERT(c2r.outputPins().size() == 2, "Complex2RectNode has 2 outputs");
        TEST_ASSERT(c2r.outputPins()[0]->name() == "Real" && c2r.outputPins()[1]->name() == "Imag", "Complex2RectNode outputs are Real and Imag");

        std::unique_ptr<NodeBase> r2cOwner(specNode("RECT2COMPLEX"));
        NodeBase& r2c = *r2cOwner;
        TEST_ASSERT(r2c.nodeType() == "RECT2COMPLEX", "Rect2ComplexNode type is RECT2COMPLEX");
        TEST_ASSERT(r2c.inputPins().size() == 2 && r2c.outputPins().size() == 1, "Rect2ComplexNode has 2 inputs and 1 output");
        TEST_ASSERT(r2c.inputPins()[0]->dataType() == DataType::Float && r2c.outputPins()[0]->dataType() == DataType::Complex, "Rect2Complex converts 2 Floats to Complex");

        std::unique_ptr<NodeBase> p2cOwner(specNode("POLAR2COMPLEX"));
        NodeBase& p2c = *p2cOwner;
        TEST_ASSERT(p2c.nodeType() == "POLAR2COMPLEX", "Polar2ComplexNode type is POLAR2COMPLEX");
        TEST_ASSERT(p2c.inputPins().size() == 2 && p2c.outputPins().size() == 1, "Polar2ComplexNode has 2 inputs and 1 output");
        TEST_ASSERT(p2c.inputPins()[0]->name() == "Mag" && p2c.inputPins()[1]->name() == "Ang", "Polar2Complex input pins are Mag and Ang");

        std::unique_ptr<NodeBase> r2pOwner(specNode("RECT2POLAR"));
        NodeBase& r2p = *r2pOwner;
        TEST_ASSERT(r2p.nodeType() == "RECT2POLAR", "Rect2PolarNode type is RECT2POLAR");
        TEST_ASSERT(r2p.inputPins().size() == 2 && r2p.outputPins().size() == 2, "Rect2PolarNode has 2 inputs and 2 outputs");

        std::unique_ptr<NodeBase> p2rOwner(specNode("POLAR2RECT"));
        NodeBase& p2r = *p2rOwner;
        TEST_ASSERT(p2r.nodeType() == "POLAR2RECT", "Polar2RectNode type is POLAR2RECT");
        TEST_ASSERT(p2r.inputPins().size() == 2 && p2r.outputPins().size() == 2, "Polar2RectNode has 2 inputs and 2 outputs");

        std::unique_ptr<NodeBase> psOwner(specNode("PHASOR_SHIFT"));
        NodeBase& ps = *psOwner;
        TEST_ASSERT(ps.nodeType() == "PHASOR_SHIFT", "PhasorShiftNode type is PHASOR_SHIFT");
        TEST_ASSERT(ps.inputPins().size() == 3 && ps.outputPins().size() == 2, "PhasorShiftNode has 3 inputs and 2 outputs");
    }

    // 5. Protection Elements: Phasor1PNode, Phasor3PNode, FreqEstNode, OvercurrentNode, Diff87Node, Dist21Node, SymCompNode, PhaseCompNode
    {
        std::unique_ptr<NodeBase> p1pOwner(specNode("PHASOR_1P"));
        NodeBase& p1p = *p1pOwner;
        TEST_ASSERT(p1p.nodeType() == "PHASOR_1P", "Phasor1PNode type is PHASOR_1P");
        TEST_ASSERT(p1p.inputPins().size() == 3, "Phasor1PNode has 3 inputs (Sample, Sync, Freq)");
        TEST_ASSERT(p1p.outputPins().size() == 1, "Phasor1PNode has 1 output (Phasor)");
        TEST_ASSERT(p1p.inputPins()[0]->name() == "Sample" && p1p.inputPins()[0]->dataType() == DataType::Float, "Sample input is Float");
        TEST_ASSERT(p1p.inputPins()[1]->name() == "Sync" && p1p.inputPins()[1]->dataType() == DataType::Complex, "Sync input is Complex");
        TEST_ASSERT(p1p.inputPins()[2]->name() == "Freq" && p1p.inputPins()[2]->dataType() == DataType::Float, "Freq input is Float");
        TEST_ASSERT(p1p.outputPins()[0]->dataType() == DataType::Complex, "Phasor output is Complex");
        TEST_ASSERT(p1p.getProperty("samples_per_cycle").toInt() == 16, "Phasor1PNode default samples_per_cycle is 16");
        p1p.setProperty("samples_per_cycle", 32);
        TEST_ASSERT(p1p.getProperty("samples_per_cycle").toInt() == 32, "Phasor1PNode samples_per_cycle updated to 32");
        TEST_ASSERT(p1p.getProperty("self_sync").toBool() == false, "Phasor1PNode default self_sync is false");
        p1p.setProperty("self_sync", true);
        TEST_ASSERT(p1p.getProperty("self_sync").toBool() == true, "Phasor1PNode self_sync updated to true");

        std::unique_ptr<NodeBase> p3pOwner(specNode("PHASOR_3P"));
        NodeBase& p3p = *p3pOwner;
        TEST_ASSERT(p3p.nodeType() == "PHASOR_3P", "Phasor3PNode type is PHASOR_3P");
        TEST_ASSERT(p3p.inputPins().size() == 5, "Phasor3PNode has 5 inputs (Sa, Sb, Sc, Sync, Freq)");
        TEST_ASSERT(p3p.outputPins().size() == 3, "Phasor3PNode has 3 outputs (Pa, Pb, Pc)");
        TEST_ASSERT(p3p.inputPins()[0]->name() == "Sa" && p3p.inputPins()[0]->dataType() == DataType::Float, "Sa input is Float");
        TEST_ASSERT(p3p.inputPins()[1]->name() == "Sb" && p3p.inputPins()[1]->dataType() == DataType::Float, "Sb input is Float");
        TEST_ASSERT(p3p.inputPins()[2]->name() == "Sc" && p3p.inputPins()[2]->dataType() == DataType::Float, "Sc input is Float");
        TEST_ASSERT(p3p.inputPins()[3]->name() == "Sync" && p3p.inputPins()[3]->dataType() == DataType::Complex, "Sync input is Complex");
        TEST_ASSERT(p3p.inputPins()[4]->name() == "Freq" && p3p.inputPins()[4]->dataType() == DataType::Float, "Freq input is Float");
        TEST_ASSERT(p3p.outputPins()[0]->name() == "Pa" && p3p.outputPins()[0]->dataType() == DataType::Complex, "Pa output is Complex");
        TEST_ASSERT(p3p.outputPins()[1]->name() == "Pb" && p3p.outputPins()[1]->dataType() == DataType::Complex, "Pb output is Complex");
        TEST_ASSERT(p3p.outputPins()[2]->name() == "Pc" && p3p.outputPins()[2]->dataType() == DataType::Complex, "Pc output is Complex");
        TEST_ASSERT(p3p.getProperty("samples_per_cycle").toInt() == 16, "Phasor3PNode default samples_per_cycle is 16");
        p3p.setProperty("samples_per_cycle", 24);
        TEST_ASSERT(p3p.getProperty("samples_per_cycle").toInt() == 24, "Phasor3PNode samples_per_cycle updated to 24");
        TEST_ASSERT(p3p.getProperty("self_sync").toBool() == false, "Phasor3PNode default self_sync is false");
        p3p.setProperty("self_sync", true);
        TEST_ASSERT(p3p.getProperty("self_sync").toBool() == true, "Phasor3PNode self_sync updated to true");

        std::unique_ptr<NodeBase> festOwner(specNode("FREQ_EST"));
        NodeBase& fest = *festOwner;
        TEST_ASSERT(fest.nodeType() == "FREQ_EST", "FreqEstNode type is FREQ_EST");
        TEST_ASSERT(fest.inputPins().size() == 1, "FreqEstNode has 1 input (Sample)");
        TEST_ASSERT(fest.inputPins()[0]->name() == "Sample" && fest.inputPins()[0]->dataType() == DataType::Float, "FreqEst input is Float");
        TEST_ASSERT(fest.outputPins().size() == 2, "FreqEstNode has 2 outputs (Freq, Lock)");
        TEST_ASSERT(fest.outputPins()[0]->name() == "Freq" && fest.outputPins()[0]->dataType() == DataType::Float, "Freq output is Float");
        TEST_ASSERT(fest.outputPins()[1]->name() == "Lock" && fest.outputPins()[1]->dataType() == DataType::Boolean, "Lock output is Boolean");
        TEST_ASSERT(fest.getProperty("nominal_freq_hz").toDouble() == 60.0, "FreqEstNode default nominal is 60 Hz");
        fest.setProperty("nominal_freq_hz", 50.0);
        TEST_ASSERT(fest.getProperty("nominal_freq_hz").toDouble() == 50.0, "FreqEstNode nominal updated to 50 Hz");
        TEST_ASSERT(fest.getProperty("hysteresis").toDouble() == 0.05, "FreqEstNode default hysteresis is 0.05");
        fest.setProperty("hysteresis", 0.08);
        TEST_ASSERT(fest.getProperty("hysteresis").toDouble() == 0.08, "FreqEstNode hysteresis updated to 0.08");
        fest.setProperty("min_freq_hz", 45.0);
        fest.setProperty("max_freq_hz", 65.0);
        fest.setProperty("filter_alpha", 0.2);
        TEST_ASSERT(fest.getProperty("min_freq_hz").toDouble() == 45.0 && fest.getProperty("max_freq_hz").toDouble() == 65.0 && fest.getProperty("filter_alpha").toDouble() == 0.2, "FreqEstNode limits and alpha updated");

        std::unique_ptr<NodeBase> ovc51Owner(specNode("OVERCURRENT_51"));
        NodeBase& ovc51 = *ovc51Owner;
        TEST_ASSERT(ovc51.nodeType() == "OVERCURRENT_51", "OvercurrentNode type is OVERCURRENT_51");
        TEST_ASSERT(ovc51.inputPins().size() == 2, "OvercurrentNode has 2 inputs (Current, Enable)");
        TEST_ASSERT(ovc51.inputPins()[0]->name() == "Current" && ovc51.inputPins()[0]->dataType() == DataType::Complex, "Current input is Complex");
        TEST_ASSERT(ovc51.inputPins()[1]->name() == "Enable" && ovc51.inputPins()[1]->dataType() == DataType::Boolean, "Enable input is Boolean");
        TEST_ASSERT(ovc51.outputPins().size() == 2 && ovc51.outputPins()[0]->name() == "Trip" && ovc51.outputPins()[1]->name() == "Pickup" && ovc51.outputPins()[0]->dataType() == DataType::Boolean, "Trip output is Boolean, and Pickup comes after it");
        ovc51.setProperty("pickup", 6.25);
        ovc51.setProperty("time_dial", 0.5);
        ovc51.setProperty("curve_type", "IEEE Extremely Inverse");
        ovc51.setProperty("param_a", 28.2);
        ovc51.setProperty("param_b", 0.1217);
        ovc51.setProperty("param_p", 2.0);
        ovc51.setProperty("reset_time_s", 0.1);
        TEST_ASSERT(ovc51.getProperty("pickup").toDouble() == 6.25, "Overcurrent pickup is 6.25 A");
        TEST_ASSERT(ovc51.getProperty("time_dial").toDouble() == 0.5, "Overcurrent time dial is 0.5");
        TEST_ASSERT(ovc51.getProperty("curve_type").toString() == "IEEE Extremely Inverse", "Overcurrent curve is IEEE Extremely Inverse");
        TEST_ASSERT(ovc51.getProperty("param_a").toDouble() == 28.2 && ovc51.getProperty("param_b").toDouble() == 0.1217 && ovc51.getProperty("param_p").toDouble() == 2.0, "Overcurrent curve parameters updated");
        TEST_ASSERT(ovc51.getProperty("reset_time_s").toDouble() == 0.1, "Overcurrent reset time is 0.1 s");

        std::unique_ptr<NodeBase> d87Owner(specNode("DIFF_87"));
        NodeBase& d87 = *d87Owner;
        TEST_ASSERT(d87.nodeType() == "DIFF_87", "Diff87Node type is DIFF_87");
        TEST_ASSERT(d87.getProperty("input_count").toInt() == 2, "Diff87Node default inputCount is 2");
        TEST_ASSERT(d87.inputPins().size() == 2, "Diff87Node has 2 input pins");
        TEST_ASSERT(d87.inputPins()[0]->name() == "A" && d87.inputPins()[1]->name() == "B", "Diff87 input pins are A and B");
        TEST_ASSERT(d87.inputPins()[0]->dataType() == DataType::Complex, "Diff87 inputs are Complex");
        TEST_ASSERT(d87.outputPins().size() == 1 && d87.outputPins()[0]->name() == "Trip", "Diff87 output is Trip");
        TEST_ASSERT(d87.outputPins()[0]->dataType() == DataType::Boolean, "Diff87 output is Boolean");

        // Dynamic pin resizing
        d87.setProperty("input_count", 5);
        TEST_ASSERT(d87.getProperty("input_count").toInt() == 5, "Diff87Node input count updated to 5");
        TEST_ASSERT(d87.inputPins().size() == 5, "Diff87Node dynamically expanded to 5 input pins");
        TEST_ASSERT(d87.inputPins()[4]->name() == "E", "5th input pin is named E");
        TEST_ASSERT(d87.inputPins()[4]->dataType() == DataType::Complex, "5th input pin is Complex");

        // Dual-slope parameters
        d87.setProperty("o87p", 0.35);
        d87.setProperty("slp1", 0.30);
        d87.setProperty("irs1", 2.0);
        d87.setProperty("slp2", 0.70);
        TEST_ASSERT(d87.getProperty("o87p").toDouble() == 0.35 && d87.getProperty("o87p").toDouble() == 0.35, "Diff87 o87p / pickup getter matches");
        TEST_ASSERT(d87.getProperty("slp1").toDouble() == 0.30 && d87.getProperty("slp1").toDouble() == 0.30, "Diff87 slp1 / slope1 getter matches");
        TEST_ASSERT(d87.getProperty("irs1").toDouble() == 2.0, "Diff87 irs1 knee current matches");
        TEST_ASSERT(d87.getProperty("slp2").toDouble() == 0.70 && d87.getProperty("slp2").toDouble() == 0.70, "Diff87 slp2 / slope2 getter matches");

        std::unique_ptr<NodeBase> d21Owner(specNode("DIST_21"));
        NodeBase& d21 = *d21Owner;
        TEST_ASSERT(d21.nodeType() == "DIST_21", "Dist21Node type is DIST_21");
        TEST_ASSERT(d21.inputPins().size() == 3, "Dist21Node has 3 input pins (V, I, Offset_On)");
        TEST_ASSERT(d21.inputPins()[0]->name() == "V" && d21.inputPins()[0]->dataType() == DataType::Complex, "Dist21 V is Complex");
        TEST_ASSERT(d21.inputPins()[1]->name() == "I" && d21.inputPins()[1]->dataType() == DataType::Complex, "Dist21 I is Complex");
        TEST_ASSERT(d21.inputPins()[2]->name() == "Offset_On" && d21.inputPins()[2]->dataType() == DataType::Boolean, "Dist21 Offset_On is Boolean");
        TEST_ASSERT(d21.outputPins().size() == 1 && d21.outputPins()[0]->name() == "Trip", "Dist21 output is Trip");

        d21.setProperty("reach", 15.5);
        d21.setProperty("line_angle", 80.0);
        d21.setProperty("offset", 2.0);
        d21.setProperty("offset_angle", 85.0);
        d21.setProperty("prefault_v_threshold", 0.65);
        d21.setProperty("prefault_duration_ms", 120);
        TEST_ASSERT(d21.getProperty("reach").toDouble() == 15.5, "Dist21 reach matches");
        TEST_ASSERT(d21.getProperty("line_angle").toDouble() == 80.0 && d21.getProperty("line_angle").toDouble() == 80.0, "Dist21 lineAngle / angle matches");
        TEST_ASSERT(d21.getProperty("offset").toDouble() == 2.0, "Dist21 offset matches");
        TEST_ASSERT(d21.getProperty("offset_angle").toDouble() == 85.0, "Dist21 offsetAngle matches");
        TEST_ASSERT(d21.getProperty("prefault_v_threshold").toDouble() == 0.65, "Dist21 prefaultVThreshold matches");
        TEST_ASSERT(d21.getProperty("prefault_duration_ms").toInt() == 120 && d21.getProperty("prefault_duration_ms").toInt() == 120, "Dist21 prefaultDurationMs / delayMs matches");

        std::unique_ptr<NodeBase> symCompOwner(specNode("SYM_COMP"));
        NodeBase& symComp = *symCompOwner;
        TEST_ASSERT(symComp.nodeType() == "SYM_COMP", "SymCompNode type is SYM_COMP");
        TEST_ASSERT(symComp.inputPins().size() == 3, "SymCompNode has 3 inputs (Ia, Ib, Ic)");
        TEST_ASSERT(symComp.outputPins().size() == 3, "SymCompNode has 3 outputs (I1, I2, I0)");
        TEST_ASSERT(symComp.inputPins()[0]->dataType() == DataType::Complex, "SymComp inputs are Complex");
        TEST_ASSERT(symComp.outputPins()[0]->dataType() == DataType::Complex, "SymComp outputs are Complex");

        std::unique_ptr<NodeBase> pcompOwner(specNode("PHASE_COMP"));
        NodeBase& pcomp = *pcompOwner;
        TEST_ASSERT(pcomp.nodeType() == "PHASE_COMP", "PhaseCompNode type is PHASE_COMP");
        TEST_ASSERT(pcomp.inputPins().size() == 3, "PhaseCompNode has 3 inputs (A, B, C)");
        TEST_ASSERT(pcomp.outputPins().size() == 3, "PhaseCompNode has 3 outputs (A, B, C)");
        TEST_ASSERT(pcomp.getProperty("compensation").toInt() == 6, "PhaseCompNode default compensation is 6");
        pcomp.setProperty("compensation", 11);
        TEST_ASSERT(pcomp.getProperty("compensation").toInt() == 11, "PhaseCompNode compensation updated to 11");
    }

    // 6. PropertiesPanel Integration with Protection & Complex Elements
    {
        PropertiesPanel panel;
        std::unique_ptr<NodeBase> d87Owner(specNode("DIFF_87"));
        NodeBase& d87 = *d87Owner;
        panel.setNode(&d87);
        TEST_ASSERT(panel.currentNode() == &d87, "PropertiesPanel selected Diff87Node");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 5, "PropertiesPanel populated dual-slope properties for Diff87Node");

        std::unique_ptr<NodeBase> d21Owner(specNode("DIST_21"));
        NodeBase& d21 = *d21Owner;
        panel.setNode(&d21);
        TEST_ASSERT(panel.currentNode() == &d21, "PropertiesPanel selected Dist21Node");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 6, "PropertiesPanel populated mho distance properties for Dist21Node");

        ComplexRegisterNode cReg;
        panel.setNode(&cReg);
        TEST_ASSERT(panel.currentNode() == &cReg, "PropertiesPanel selected ComplexRegisterNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel populated address and alias for ComplexRegisterNode");

        std::unique_ptr<NodeBase> pcompOwner(specNode("PHASE_COMP"));
        NodeBase& pcomp = *pcompOwner;
        panel.setNode(&pcomp);
        TEST_ASSERT(panel.currentNode() == &pcomp, "PropertiesPanel selected PhaseCompNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 1, "PropertiesPanel populated compensation for PhaseCompNode");

        std::unique_ptr<NodeBase> p1pNodeOwner(specNode("PHASOR_1P"));
        NodeBase& p1pNode = *p1pNodeOwner;
        panel.setNode(&p1pNode);
        TEST_ASSERT(panel.currentNode() == &p1pNode, "PropertiesPanel selected Phasor1PNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel populated Phasor1P properties (samples, self_sync)");

        std::unique_ptr<NodeBase> p3pNodeOwner(specNode("PHASOR_3P"));
        NodeBase& p3pNode = *p3pNodeOwner;
        panel.setNode(&p3pNode);
        TEST_ASSERT(panel.currentNode() == &p3pNode, "PropertiesPanel selected Phasor3PNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 2, "PropertiesPanel populated Phasor3P properties (samples, self_sync)");

        std::unique_ptr<NodeBase> festNodeOwner(specNode("FREQ_EST"));
        NodeBase& festNode = *festNodeOwner;
        panel.setNode(&festNode);
        TEST_ASSERT(panel.currentNode() == &festNode, "PropertiesPanel selected FreqEstNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 5, "PropertiesPanel populated FreqEst properties");

        std::unique_ptr<NodeBase> ovcNodeOwner(specNode("OVERCURRENT_51"));
        NodeBase& ovcNode = *ovcNodeOwner;
        panel.setNode(&ovcNode);
        TEST_ASSERT(panel.currentNode() == &ovcNode, "PropertiesPanel selected OvercurrentNode");
        TEST_ASSERT(panel.propertiesTable()->rowCount() >= 4, "PropertiesPanel populated Overcurrent properties");
    }

    // 7. Full End-to-End Circuit Compilation with Complex & Protection Nodes
    {
        NodeGraph graph("Protection & Complex Math Circuit");
        BoardProfile nucleo = BoardProfile::createDefaultSTM32();

        // Node 1: AnalogInput -> Phasor 1
        AnalogInputNode* ain0 = new AnalogInputNode();
        ain0->setChannel(0);
        ain0->setMode("float");
        graph.addNode(ain0);

        // Node 2: AnalogInput -> Phasor 2
        AnalogInputNode* ain1 = new AnalogInputNode();
        ain1->setChannel(1);
        ain1->setMode("float");
        graph.addNode(ain1);

        // Node 3: Phasor1P 1
        NodeBase* ph1 = specNode("PHASOR_1P");
        ph1->setProperty("samples_per_cycle", 16);
        graph.addNode(ph1);

        // Node 4: Phasor1P 2
        NodeBase* ph2 = specNode("PHASOR_1P");
        ph2->setProperty("samples_per_cycle", 16);
        graph.addNode(ph2);

        // Node 5: Diff87
        NodeBase* diff = specNode("DIFF_87");
        diff->setProperty("input_count", 2);
        diff->setProperty("o87p", 0.30);
        diff->setProperty("slp1", 0.25);
        diff->setProperty("irs1", 1.50);
        diff->setProperty("slp2", 0.60);
        graph.addNode(diff);

        // Node 6: DigitalOutput for Trip
        DigitalOutputNode* dout0 = new DigitalOutputNode();
        dout0->setAddress("%DOUT0");
        dout0->setAlias("87_TRIP");
        graph.addNode(dout0);

        // Node 7: CAddNode (Complex addition of ph1 and ph2)
        NodeBase* cadd = specNode("CADD");
        graph.addNode(cadd);

        // Node 8: ComplexRegisterNode (%C0) storing sum
        ComplexRegisterNode* creg = new ComplexRegisterNode();
        creg->setAddress("%C0");
        creg->setAlias("I_SUM");
        graph.addNode(creg);

        // Connections:
        // ain0 Out -> ph1 Sample
        graph.addConnection(new NodeConnection(ain0->outputPins()[0], ph1->getPinByName("Sample", PinType::Input)));
        // ain1 Out -> ph2 Sample
        graph.addConnection(new NodeConnection(ain1->outputPins()[0], ph2->getPinByName("Sample", PinType::Input)));
        // ph1 Phasor -> diff A
        graph.addConnection(new NodeConnection(ph1->outputPins()[0], diff->getPinByName("A", PinType::Input)));
        // ph2 Phasor -> diff B
        graph.addConnection(new NodeConnection(ph2->outputPins()[0], diff->getPinByName("B", PinType::Input)));
        // diff Trip -> dout0 In
        graph.addConnection(new NodeConnection(diff->outputPins()[0], dout0->inputPins()[0]));

        // ph1 Phasor -> cadd A
        graph.addConnection(new NodeConnection(ph1->outputPins()[0], cadd->inputPins()[0]));
        // ph2 Phasor -> cadd B
        graph.addConnection(new NodeConnection(ph2->outputPins()[0], cadd->inputPins()[1]));
        // cadd Out -> creg In
        graph.addConnection(new NodeConnection(cadd->outputPins()[0], creg->inputPins()[0]));

        // Compile
        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&graph, nucleo);
        TEST_ASSERT(res.success == true, QString("End-to-end protection circuit compiles successfully: %1").arg(res.errorMessage));
        TEST_ASSERT(!res.binaryData.isEmpty(), "Generated binary data is non-empty");

        // Verify compiler JSON schema contains canonical element keys
        QString jsonStr = CircuitCompiler::graphToJson(circuitOf(graph.nodes(), graph.connections()), nucleo);
        QJsonDocument jsonDoc = QJsonDocument::fromJson(jsonStr.toUtf8());
        QJsonObject json = jsonDoc.object();
        QJsonArray elements = json["elements"].toArray();
        bool foundDiff87 = false;
        bool foundPhasor1P = false;
        bool foundCAdd = false;
        bool foundCReg = false;

        for (const QJsonValue& val : elements) {
            QJsonObject el = val.toObject();
            QString t = el["type"].toString();
            if (t == "DIFF_87") {
                foundDiff87 = true;
                TEST_ASSERT(el.contains("input_count") && el["input_count"].toInt() == 2, "DIFF_87 JSON has input_count");
                TEST_ASSERT(el.contains("o87p") && qFuzzyCompare(el["o87p"].toDouble(), 0.30), "DIFF_87 JSON has o87p");
                TEST_ASSERT(el.contains("slp1") && qFuzzyCompare(el["slp1"].toDouble(), 0.25), "DIFF_87 JSON has slp1");
                TEST_ASSERT(el.contains("irs1") && qFuzzyCompare(el["irs1"].toDouble(), 1.50), "DIFF_87 JSON has irs1");
                TEST_ASSERT(el.contains("slp2") && qFuzzyCompare(el["slp2"].toDouble(), 0.60), "DIFF_87 JSON has slp2");
            } else if (t == "PHASOR_1P") {
                foundPhasor1P = true;
                TEST_ASSERT(!el.contains("samples_per_cycle"), "PHASOR_1P JSON leaves out samples_per_cycle, which the runtime works out");
            } else if (t == "CADD") {
                foundCAdd = true;
            } else if (t == "COMPLEXREGISTER") {
                foundCReg = true;
                TEST_ASSERT(!el.contains("address"), "COMPLEXREGISTER JSON has no address, because the compiler chooses its place");
            }
        }
        TEST_ASSERT(foundDiff87, "Circuit JSON elements contains DIFF_87");
        TEST_ASSERT(foundPhasor1P, "Circuit JSON elements contains PHASOR_1P");
        TEST_ASSERT(foundCAdd, "Circuit JSON elements contains CADD");
        TEST_ASSERT(foundCReg, "Circuit JSON elements contains COMPLEXREGISTER");
    }
}

// The compiler rejects names that it doesn't know, so each element has to send only the ones that it has.
TEST(EveryElementCompiles)
{
    const BoardProfile profile = BoardProfile::createDefaultSimulator();
    CircuitCompiler compiler;
    const QStringList notAlone = {"QuadratureEncoder", "PWM_Generator", "CODE_BLOCK", "HDL_BLOCK", "Module", "PortInput", "PortOutput", "REGION", "Tag", "BoolTag", "IntTag", "FloatTag", "ComplexTag"};
    for (const QString& type : NodeFactory::instance()->getAvailableNodeTypes()) {
        if (notAlone.contains(type) || profile.hasCustomNode(type)) continue;
        ProjectModel model;
        auto* graph = new NodeGraph("Main", &model);
        model.addGraph(graph);
        NodeBase* node = NodeFactory::instance()->createNodeWithDefaults(type, profile, &model);
        if (!node) continue;
        graph->addNode(node);
        auto registerFor = [&](DataType data) -> NodeBase* {
            NodeBase* reg = data == DataType::Float ? static_cast<NodeBase*>(new FloatRegisterNode()) :
                            data == DataType::Integer ? static_cast<NodeBase*>(new IntRegisterNode()) :
                            data == DataType::Complex ? static_cast<NodeBase*>(new ComplexRegisterNode()) : new BoolRegisterNode();
            graph->addNode(reg);
            return reg;
        };
        for (NodePin* pin : node->inputPins()) graph->addConnection(new NodeConnection(registerFor(pin->dataType())->outputPins().first(), pin));
        for (NodePin* pin : node->outputPins()) graph->addConnection(new NodeConnection(pin, registerFor(pin->dataType())->inputPins().first()));
        // What the compiler can't do has to end in a message, not in a program that ignores it
        static const QMap<QString, QString> missing = {
            {"I2C", "I2C blocks can't"}, {"SPI", "SPI blocks can't"}, {"EVENT_REC_TRIG", "ACTIVE pin"}};
        const CompileResult result = compiler.compile(&model, profile);
        if (missing.contains(type)) {
            TEST_ASSERT(!result.success && result.errorMessage.contains(missing[type]), QString("%1 reports what is missing").arg(type));
        } else {
            TEST_ASSERT(result.success, QString("%1 compiles: %2").arg(type, result.errorMessage));
        }
    }
}

/** Clamp, Scale, FIR, and counters with all pins do what they say, on the real runtime */
TEST(ExpandedElementsRun)
{
    auto near = [](double a, double b) { return std::abs(a - b) <= 1e-3 * qMax(1.0, std::abs(b)); };
    {
        auto* clamp = specNode("CLAMP");
        clamp->setProperty("min_val", -5.0);
        clamp->setProperty("max_val", 20.0);
        ElementBench bench(clamp, {"IN"});
        bool good = bench.ok;
        for (double x : {-50.0, -5.0, 0.0, 7.0, 20.0, 900.0}) {
            bench.set("IN", x);
            bench.scan();
            good = good && near(bench.out("OUT"), qBound(-5.0, x, 20.0));
        }
        TEST_ASSERT(good, "Clamp keeps to the limits from the inspector");
    }
    {
        auto* clamp = specNode("CLAMP");
        clamp->setProperty("min_val", 0.0);
        clamp->setProperty("max_val", 20.0);
        ElementBench bench(clamp, {"IN", "MAX"});
        bench.set("IN", 500.0);
        bench.set("MAX", 300.0);
        bench.scan();
        TEST_ASSERT(bench.ok && near(bench.out("OUT"), 300.0), "A wired limit wins over the one in the inspector");
    }
    for (bool limited : {true, false}) {
        auto* scale = specNode("SCALE");
        scale->setProperty("in_min", 100.0);
        scale->setProperty("in_max", 500.0);
        scale->setProperty("out_min", 50.0);
        scale->setProperty("out_max", -10.0); // falling
        scale->setProperty("clamp", limited);
        ElementBench bench(scale, {"IN"});
        bool good = bench.ok;
        for (double x : {0.0, 100.0, 230.0, 500.0, 800.0}) {
            double expected = 50.0 + (x - 100.0) / 400.0 * -60.0;
            if (limited) expected = qBound(-10.0, expected, 50.0);
            bench.set("IN", x);
            bench.scan();
            good = good && near(bench.out("OUT"), expected);
        }
        TEST_ASSERT(good, limited ? "Scale follows its line and stops at the ends" : "Without Clamp, Scale goes on past the ends");
    }
    {
        auto* scale = specNode("SCALE");
        scale->setProperty("out_min", 7.0);
        ElementBench bench(scale, {"IN", "INMIN", "INMAX"});
        bench.set("IN", 60.0);
        bench.set("INMIN", 10.0);
        bench.set("INMAX", 110.0);
        bench.scan();
        TEST_ASSERT(bench.ok && near(bench.out("OUT"), 7.0 + 0.5 * 993.0), "Scale uses wired ranges");
        bench.set("INMAX", 10.0);
        bench.scan();
        TEST_ASSERT(near(bench.out("OUT"), 7.0), "An empty range gives the lower end, not an error");
    }
    for (int taps : {2, 16, 128}) {
        auto* fir = specNode("FIR_FILTER");
        FilterDesign::setFirTaps(*fir, taps);
        FilterDesign::designFir(*fir, 1000.0);
        const QVector<double> weights = FilterDesign::firCoefficients(*fir);
        ElementBench bench(fir, {"IN"});
        QVector<double> history(weights.size(), 0.0);
        bool good = bench.ok && weights.size() == taps;
        for (int i = 0; i < 80 && good; ++i) {
            const double x = (i * 37) % 101 + (i > 40 ? 300 : 0);
            history.prepend(x);
            history.removeLast();
            double expected = 0.0;
            for (int k = 0; k < weights.size(); ++k) expected += weights[k] * history[k];
            bench.set("IN", x);
            bench.scan();
            good = std::abs(bench.out("OUT") - expected) < 0.01;
        }
        TEST_ASSERT(good, QString("FIR filter with %1 taps gives the weighted sum of the last samples").arg(taps));
    }

    // Counters: the version with PV wired has to do the same as the built-in one
    const quint32 pattern = 0x6D3A95E7;
    auto bit = [&](int i, int salt) { return ((pattern >> ((i * 7 + salt * 5) % 32)) & 1) != 0; };
    for (const QString& type : {"CTU", "CTD", "CTUD"}) {
        auto make = [&]() -> NodeBase* {
            if (type == "CTU") { auto* n = specNode("CTU"); n->setProperty("preset", 4); return n; }
            if (type == "CTD") { auto* n = specNode("CTD"); n->setProperty("preset", 4); return n; }
            auto* n = specNode("CTUD");
            n->setProperty("preset", 4);
            return n;
        };
        QStringList pins = type == "CTU" ? QStringList{"CU", "RESET"} : type == "CTD" ? QStringList{"CD", "LOAD"} : QStringList{"CU", "CD"};
        const QStringList outputs = type == "CTUD" ? QStringList{"QU", "QD", "CV"} : QStringList{"Q", "CV"};
        QList<QMap<QString, double>> runs[2];
        bool compiled = true;
        for (int variant = 0; variant < 2; ++variant) {
            ElementBench bench(make(), variant ? pins + QStringList{"PV"} : pins);
            compiled = compiled && bench.ok;
            if (variant) bench.set("PV", 4);
            for (int i = 0; i < 120 && bench.ok; ++i) {
                bench.set(pins[0], bit(i, 0));
                bench.set(pins[1], type == "CTUD" ? bit(i, 1) && i % 3 == 0 : i % 29 == 28);
                bench.scan();
                QMap<QString, double> now;
                for (const QString& pin : outputs) now[pin] = bench.out(pin);
                runs[variant].append(now);
            }
        }
        TEST_ASSERT(compiled && runs[0].size() == 120 && runs[0] == runs[1], QString("%1 with a wired PV counts like the built-in one").arg(type));
    }
    {
        ElementBench bench(specNode("CTUD"), {"CU", "RESET", "LOAD", "PV"});
        auto pulse = [&](const QString& pin) { bench.set(pin, 1); bench.scan(); bench.set(pin, 0); bench.scan(); };
        bench.set("PV", 3);
        for (int i = 0; i < 2; ++i) pulse("CU");
        TEST_ASSERT(bench.ok && bench.out("CV") == 2 && bench.out("QU") == 0, "CTUD counts up");
        pulse("CU");
        TEST_ASSERT(bench.out("CV") == 3 && bench.out("QU") == 1, "CTUD reaches a wired preset");
        bench.set("PV", 9);
        bench.scan();
        TEST_ASSERT(bench.out("QU") == 0, "Raising PV takes effect at once");
        pulse("LOAD");
        TEST_ASSERT(bench.out("CV") == 9 && bench.out("QU") == 1, "Load sets the preset");
        pulse("RESET");
        TEST_ASSERT(bench.out("CV") == 0 && bench.out("QD") == 1, "Reset sets zero");
    }

    // The inspector doesn't offer settings without an effect
    auto labels = [](NodeBase* node) {
        PropertiesPanel panel;
        panel.setBoardProfile(BoardProfile::createDefaultSimulator());
        panel.setNode(node);
        panel.updateProperties();
        QStringList rows;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
            for (int c = 0; c < panel.propertiesTable()->columnCount(); ++c) {
                if (auto* item = panel.propertiesTable()->item(r, c)) rows << item->text();
                if (auto* label = qobject_cast<QLabel*>(panel.propertiesTable()->cellWidget(r, c))) rows << label->text();
            }
        return rows.join("|");
    };
    DigitalOutputNode digital;
    AnalogOutputNode analog;
    std::unique_ptr<NodeBase> relayOwner(specNode("OVERCURRENT_51"));
    NodeBase& relay = *relayOwner;
    I2CNode i2c;
    SpiNode spi;
    TEST_ASSERT(labels(&digital).contains("Safe State") && labels(&analog).contains("Safe Value"), "Outputs offer a safe state and a safe value");
    TEST_ASSERT(!labels(&relay).contains("Reset Time") && labels(&relay).contains("Pickup"), "Overcurrent has no reset time");
    TEST_ASSERT(labels(&i2c).contains("Not supported yet") && labels(&spi).contains("Not supported yet"), "I2C and SPI say that they aren't supported");
}

/** Every setting in the inspector changes what the element does */
TEST(InspectorSettingsMatter)
{
    // These depend on something that this sheet doesn't have, such as a fault, or another value of the constant
    const QStringList elsewhere{"Constant/Data Type", "DIST_21/Offset Angle", "DIST_21/Prefault V Thresh", "DIST_21/Prefault Duration", "FREQ_EST/Max Freq",
                                "BoolTag/Data Type", "IntTag/Data Type", "Tag/Data Type", "AnalogInput/Input", "DigitalInput/Input"};
    int elements = 0, settings = 0;
    for (const QString& type : NodeFactory::instance()->getAvailableNodeTypes()) {
        if (NodeFactory::instance()->isCustomNodeType(type)) continue; // the inspector says that their values aren't sent
        if (type == "DIRECTIONAL_67" || type == "RECLOSE_79" || type == "BREAKER_FAILURE_50BF" || type == "DISTANCE_21") continue; // see testDirectionAndReclosing and testDistanceZone: they need a fault and a breaker
        auto run = [&](int change, QString& label, int pins, int size) {
            NodeBase* node = NodeFactory::instance()->createNode(type);
            PropertiesPanel panel;
            panel.setBoardProfile(BoardProfile::createDefaultSimulator());
            panel.setNode(node);
            panel.updateProperties();
            int count = 0;
            for (int r = 0; r < panel.propertiesTable()->rowCount() && label.isEmpty(); ++r) {
                for (QWidget* w : rowEditors(panel.propertiesTable()->cellWidget(r, 1))) {
                    if (count++ != change) continue;
                    label = panel.propertiesTable()->item(r, 0) ? panel.propertiesTable()->item(r, 0)->text() : "?";
                    if (auto* s = qobject_cast<QSpinBox*>(w)) s->setValue(size == 0 ? s->value() + 3 : size == 1 ? s->value() * 10 + 50 : s->value() / 50);
                    else if (auto* d = qobject_cast<QDoubleSpinBox*>(w)) d->setValue(size == 0 ? d->value() * 1.5 + 0.1 : size == 1 ? d->value() * 10 + 50 : d->value() * 0.3 + 0.01);
                    else if (auto* c = qobject_cast<QComboBox*>(w)) c->setCurrentIndex((c->currentIndex() + 1 + size) % qMax(1, c->count()));
                    else if (auto* b = qobject_cast<QCheckBox*>(w)) b->toggle();
                    break;
                }
            }
            panel.clearNode();
            QStringList wired;
            for (NodePin* pin : node->inputPins()) wired << pin->name().toUpper();
            if (pins > 0) wired = wired.mid(0, pins);
            ElementBench bench(node, wired, 333.3);
            return bench.ok ? bench.behavior() : "ERR " + bench.program().errorMessage;
        };
        QString none = "-";
        QStringList before;
        for (int pins = 0; pins < 4; ++pins) before << run(-1, none, pins, 0);
        if (before[0].isEmpty() || before[0].startsWith("ERR")) continue; // outputs, ports, and elements that don't run alone
        ++elements;
        for (int i = 0; i < 40; ++i) {
            bool differs = false;
            QString label, error;
            for (int t = 0; t < 12 && !differs; ++t) {
                label.clear();
                const QString after = run(i, label, t % 4, t / 4);
                if (label.isEmpty()) break;
                if (after.startsWith("ERR")) error = after;
                else differs = after != before[t % 4];
            }
            if (label.isEmpty()) break;
            // Retentive shows only after a restart: testRetentiveReachesCompiler checks it
            if (label == "SER Monitored" || label == "Event Recorder Levels" || label == "Retentive" || elsewhere.contains(type + "/" + label)) continue;
            ++settings;
            TEST_ASSERT(differs, QString("%1: '%2' has an effect %3").arg(type, label, error));
        }
    }
    TEST_ASSERT(elements > 50 && settings > 80, QString("Tried %1 settings of %2 elements").arg(settings).arg(elements));
}

/** Descriptions of Elements */
TEST(ElementSpecs)
{
    QStringList wrong;
    for (const ElementSpec& spec : ElementSpecs::all()) {
        // The palette, the node, and the help come from the description
        const NodeMetadata meta = NodeFactory::instance()->getNodeMetadata(spec.type);
        if (meta.displayName != spec.name || meta.category != spec.category || meta.description != spec.summary) wrong << spec.type + ": palette";
        std::unique_ptr<NodeBase> node(NodeFactory::instance()->createNode(spec.type));
        if (spec.make) { // a class of its own: the description gives the help, of the pins it makes
            const ElementDocInfo doc = HelpManager::getElementInfo(spec.type);
            if (!node || doc.summary != spec.summary || doc.parameters.size() != spec.settings.size() || doc.inputs.size() != spec.inputs.size() || doc.outputs.size() != spec.outputs.size())
                wrong << spec.type + ": help";
            auto same = [](const QList<NodePin*>& made, const QVector<PinSpec>& described) {
                if (made.size() != described.size()) return true; // pins that depend on settings, such as a tag's
                for (int i = 0; i < made.size(); ++i) if (made[i]->name() != described[i].name || made[i]->dataType() != described[i].type) return false;
                return true;
            };
            if (node && (!same(node->inputPins(), spec.inputs) || !same(node->outputPins(), spec.outputs))) wrong << spec.type + ": pins";
            for (const SettingSpec& s : spec.settings) // a property with nothing in it, or not shown on the node, is set when edited
                if (node && !node->getProperty(s.key).isValid() && s.docDefault != "\"\"" && s.key != "initialValue" && s.key != "retentive") wrong << spec.type + "." + s.key + ": not a property";
            continue;
        }
        QVector<PinSpec> inputs = spec.inputs, outputs = spec.outputs;
        if (node && spec.pinsOf) spec.pinsOf(*node, inputs, outputs); // pins that depend on the settings
        if (!node || node->inputPins().size() != inputs.size() || node->outputPins().size() != outputs.size() || node->title() != spec.title) {
            wrong << spec.type + ": node";
            continue;
        }
        const ElementDocInfo doc = HelpManager::getElementInfo(spec.type);
        auto withHelp = [](const QVector<PinSpec>& pins) { return std::count_if(pins.begin(), pins.end(), [](const PinSpec& p) { return !p.help.isEmpty(); }); };
        const QString summary = spec.helpSummary.isEmpty() ? spec.summary : spec.helpSummary;
        if (doc.inputs.size() != withHelp(spec.inputs) || doc.outputs.size() != withHelp(spec.outputs) || doc.summary != summary) wrong << spec.type + ": help";
        QStringList labels;
        for (const SettingSpec& s : spec.settings) {
            const QVariant value = node->getProperty(s.key);
            if (s.stored && s.value.isValid() && value != s.value && !spec.made) wrong << spec.type + "." + s.key + ": default"; // made may change it
            if (!s.stored && value.isValid()) wrong << spec.type + "." + s.key + ": stored";
            if (s.kind == SettingSpec::Kind::Word && !(s.choiceValues.isEmpty() ? s.choices.contains(s.value.toString()) : s.choiceValues.contains(s.value)))
                wrong << spec.type + "." + s.key + ": default isn't a choice";
            if (s.kind == SettingSpec::Kind::Number && s.value.isValid() && (s.value.toDouble() < s.low || s.value.toDouble() > s.high)) wrong << spec.type + "." + s.key + ": default out of range";
            if (!s.value.isValid() && !s.optional) wrong << spec.type + "." + s.key + ": no default, and not optional";
            if (!s.label.isEmpty() && !s.shown && labels.contains(s.label)) wrong << spec.type + "." + s.key + ": label twice"; // no label: an editor of its own
            labels << s.label;
        }
        // Each setting has its help, by its own name or in a row for several
        for (const QString& key : spec.keys()) {
            const QString json = spec.setting(key)->json; // the help may name it as the compiler does
            bool found = false;
            for (const ParamDocInfo& p : doc.parameters) found = found || p.name == key || (!json.isEmpty() && p.name == json) || p.name.startsWith(key.section('_', 0, -2) + "_1 to");
            if (!found) wrong << spec.type + "." + key + ": no help";
        }
        if (ElementSpecs::usesComplex(spec.type) != spec.usesComplex() || ElementSpecs::usesProtection(spec.type) != spec.usesProtection()) wrong << spec.type + ": board features";
    }
    TEST_ASSERT(wrong.isEmpty(), "Each description makes its palette entry, node, rows, and help: " + wrong.join("; "));
    TEST_ASSERT(ElementSpecs::find("distance_21") && ElementSpecs::find("le_dist_21") == ElementSpecs::find("DIST_21") && !ElementSpecs::find("NO_SUCH_ELEMENT"),
                "Descriptions are found by type or another name of it, whatever the case");
    TEST_ASSERT(ElementSpecs::usesProtection("PHASOR_3P") && ElementSpecs::usesComplex("OVERCURRENT_51") && !ElementSpecs::usesComplex("RECLOSE_79") && !ElementSpecs::usesProtection("TON"),
                "Protection elements, and elements with complex pins, need those on the board");
    TEST_ASSERT(ElementSpecs::usesComplex("RECT2POLAR") && ElementSpecs::usesComplex("PHASOR_SHIFT") && !ElementSpecs::usesProtection("PID"),
                "The conversions need complex numbers though their pins are real, and the PID needs no protection, as in the runtime");
    TEST_ASSERT(ElementSpecs::usesComplex("ComplexRegister"), "Elements without a description still count for the board");
    TEST_ASSERT(ElementSpecs::usesDsp("LPF") && ElementSpecs::usesDsp("BIQUAD") && ElementSpecs::usesDsp("PID") && ElementSpecs::usesDsp("median") && !ElementSpecs::usesDsp("FIR_FILTER") && !ElementSpecs::usesDsp("TON"),
                "The elements the runtime has only with DSP need it on the board; FIR_FILTER, made of plain math, doesn't");

    // How each element is drawn, compiled and kept comes from its description or its class, not from its name
    for (const ElementSpec& spec : ElementSpecs::all()) {
        TEST_ASSERT((spec.symbol.shape == ElementSymbol::Text) == !spec.symbol.text.isEmpty(), spec.type + ": a text symbol has its text, a shape none");
    }
    TEST_ASSERT(ElementSpecs::find("SUBTRACT")->symbol.text == QString::fromUtf8("\u2212") && ElementSpecs::find("DIVIDE")->symbol.text == QString::fromUtf8("\u00f7"),
                "A node of SUB or DIV, whose type is SUBTRACT or DIVIDE, has the symbol of its description");
    TEST_ASSERT(ElementSpecs::find("NAND")->symbol.shape == ElementSymbol::Nand && ElementSpecs::find("TON")->symbol.shape == ElementSymbol::Clock &&
                ElementSpecs::find("PID")->symbol.shape == ElementSymbol::None, "Gates, timers and others have their shapes; most have none");
    int expanding = 0;
    for (const ElementSpec& spec : ElementSpecs::all()) expanding += spec.expand ? 1 : 0;
    TEST_ASSERT(expanding == 14, QString("14 elements are rewritten for the compiler, %1 now").arg(expanding));
    TEST_ASSERT(!ElementSpecs::find("I2C")->unsupported.isEmpty() && ElementSpecs::find("TON")->unsupported.isEmpty(), "The buses say why they don't compile yet");

    const BoardProfile simulator = BoardProfile::createDefaultSimulator();
    auto compiled = [&](NodeBase& node) {
        QJsonObject json;
        const Circuit circuit = circuitOf({&node}, {});
        CircuitWriting writing(simulator);
        writeElement(circuit.elements.first(), json, writing);
        return QPair<QJsonObject, QString>(json, writing.addresses.value(&circuit.elements.first()));
    };
    IntRegisterNode count;
    count.setInitialValue(7);
    count.setAddress("3");
    TEST_ASSERT(compiled(count).first["value"].toInt() == 7 && count.getProperty("initialValue").toInt() == 7,
                "The initial value of an int register, as its accessor sets it, goes to the compiler");
    TEST_ASSERT(compiled(count).second == "%N3", "A register address of only a number gets its letter");
    BoolRegisterNode flag;
    flag.setAddress("4");
    TEST_ASSERT(compiled(flag).second == "%B4" && !compiled(flag).first.contains("retentive"), "Bool registers too, and they're kept only when asked");
    FloatRegisterNode level;
    TEST_ASSERT(!compiled(level).first.contains("value") && level.initialValue() == 0.0, "A float register without an initial value leaves it to the compiler");

    std::unique_ptr<NodeBase> latch(specNode("Latch"));
    PropertiesPanel panel;
    panel.setNode(latch.get());
    panel.updateProperties();
    int retentiveRows = 0;
    for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
        retentiveRows += panel.propertiesTable()->item(r, 0) && panel.propertiesTable()->item(r, 0)->text() == "Retentive" ? 1 : 0;
    panel.clearNode();
    TEST_ASSERT(retentiveRows == 1, QString("The latch has one Retentive row, from its description; %1 now").arg(retentiveRows));
}

/** Curves, hysteresis, filters, and inverted gates do the right thing, on the real runtime */
TEST(InspectorSettingsAreRight)
{
    auto near = [](double a, double b, double tolerance = 1e-3) { return std::abs(a - b) <= tolerance * qMax(1.0, std::abs(b)); };
    struct Curve { const char* name; double a, b, p; };
    for (const Curve& curve : {Curve{"IEC Standard Inverse", 0.14, 0.0, 0.02}, Curve{"IEC Very Inverse", 13.5, 0.0, 1.0}, Curve{"IEC Extremely Inverse", 80.0, 0.0, 2.0},
                               Curve{"IEEE Moderately Inverse", 0.0515, 0.1140, 0.02}, Curve{"IEEE Very Inverse", 19.61, 0.491, 2.0},
                               Curve{"IEEE Extremely Inverse", 28.2, 0.1217, 2.0}, Curve{"IEEE Short-Time Inverse", 0.00342, 0.00262, 0.02},
                               Curve{"IEEE Long-Time Inverse", 26.13, 0.349, 2.0}, Curve{"IEC Short-Time Inverse", 0.05, 0.0, 0.04},
                               Curve{"US Moderately Inverse", 0.0104, 0.0226, 0.02}, Curve{"US Inverse", 5.95, 0.18, 2.0}, Curve{"US Very Inverse", 3.88, 0.0963, 2.0},
                               Curve{"US Extremely Inverse", 5.67, 0.0352, 2.0}, Curve{"US Short-Time Inverse", 0.00342, 0.00262, 0.02}, Curve{"IEC Long-Time Inverse", 120.0, 0.0, 1.0},
                               Curve{"Definite Time", 0.0, 1.0, 1.0}, Curve{"Custom", 4.0, 0.5, 1.0}}) {
        auto* relay = specNode("OVERCURRENT_51");
        relay->setProperty("curve_type", curve.name);
        if (QString(curve.name) == "Custom") {
            relay->setProperty("param_a", curve.a);
            relay->setProperty("param_b", curve.b);
            relay->setProperty("param_p", curve.p);
        }
        ElementBench bench(relay, {relay->inputPins().first()->name().toUpper()});
        const QString trip = relay->outputPins().first()->name().toUpper();
        bench.set(relay->inputPins().first()->name().toUpper(), 5.0);
        int ms = 0;
        while (ms < 30000 && bench.out(trip) == 0.0) { bench.scan(); ++ms; }
        const double expected = 1000.0 * (curve.a / (std::pow(std::hypot(5.0, 3.0), curve.p) - 1.0) + curve.b);
        double a = 0.0, b = 0.0, p = 0.0;
        TEST_ASSERT(!DspPlotWidget::overcurrentCurve(curve.name, a, b, p) || (a == curve.a && b == curve.b && p == curve.p), QString("The plot of %1 uses the same numbers").arg(curve.name));
        TEST_ASSERT(std::abs(ms - expected) <= 3.0 + expected * 0.005, QString("%1 trips after %2 ms at 5.8 times pickup, expected %3 ms").arg(curve.name).arg(ms).arg(expected, 0, 'f', 0));
    }
    auto states = [](const char* type, const QList<double>& values) {
        NodeBase* cmp = NodeFactory::instance()->createNode(type);
        cmp->setProperty("hysteresis", 5.0);
        ElementBench bench(cmp, {"A", "B"});
        bench.set("B", 50.0);
        QString result;
        for (double a : values) {
            bench.set("A", a);
            bench.scan();
            result += bench.out("OUT") != 0.0 ? '1' : '0';
        }
        return result;
    };
    const QList<double> path{40, 50, 51, 47, 45, 44, 50, 53, 57};
    TEST_ASSERT(states("CMP_GT", path) == "001100011", "> with hysteresis: " + states("CMP_GT", path));
    TEST_ASSERT(states("CMP_GE", path) == "011110111", ">= with hysteresis: " + states("CMP_GE", path));
    TEST_ASSERT(states("CMP_LT", path) == "111111110", "< with hysteresis: " + states("CMP_LT", path));
    TEST_ASSERT(states("CMP_LE", path) == "111111110", "<= with hysteresis: " + states("CMP_LE", path));
    TEST_ASSERT(states("CMP_EQ", path) == "011110110", "== with hysteresis: " + states("CMP_EQ", path));
    TEST_ASSERT(states("CMP_NE", path) == "100001001", "!= with hysteresis: " + states("CMP_NE", path));
    for (const char* type : {"XOR", "NOT"}) {
        NodeBase* gate = NodeFactory::instance()->createNode(type);
        gate->setProperty("invertOut", true);
        ElementBench bench(gate, {gate->inputPins().first()->name().toUpper()});
        const QString in = gate->inputPins().first()->name().toUpper(), out = gate->outputPins().first()->name().toUpper();
        bench.scan();
        const double low = bench.out(out);
        bench.set(in, 1.0);
        bench.scan();
        const bool same = QString(type) == "NOT";
        TEST_ASSERT(low == (same ? 0.0 : 1.0) && bench.out(out) == (same ? 1.0 : 0.0), QString("An inverted %1 is inverted").arg(type));
    }
    {
        auto* lpf = specNode("LPF");
        lpf->setProperty("alpha", 0.25);
        ElementBench bench(lpf, {"IN"});
        bench.scan();
        bench.set("IN", 100.0);
        bench.scan();
        bench.scan();
        TEST_ASSERT(near(bench.out("OUT"), 43.75), QString("Low-pass filter moves by alpha: %1").arg(bench.out("OUT")));
        auto* slope = specNode("DERIVATIVE");
        slope->setProperty("alpha", 0.5);
        ElementBench rate(slope, {"IN"});
        rate.scan();
        rate.set("IN", 2.0);
        rate.scan();
        const double first = rate.out("OUT");
        rate.scan();
        TEST_ASSERT(first > 0.0 && near(rate.out("OUT"), first / 2.0), QString("Derivative rises, then fades by alpha: %1, %2").arg(first).arg(rate.out("OUT")));
    }
    {
        auto settled = [](const QString& type) {
            auto* filter = specNode("BIQUAD");
            filter->setProperty("filter_type", type);
            FilterDesign::designBiquad(*filter, 1000.0);
            ElementBench bench(filter, {"IN"});
            bench.set("IN", 80.0);
            for (int i = 0; i < 500; ++i) bench.scan();
            return bench.out("OUT");
        };
        TEST_ASSERT(near(settled("Lowpass"), 80.0, 1e-2) && std::abs(settled("Highpass")) < 0.1, "A low-pass biquad passes a steady signal, and a high-pass one blocks it");

        std::unique_ptr<NodeBase> firOwner(specNode("FIR_FILTER"));
        NodeBase& fir = *firOwner;
        PropertiesPanel panel;
        panel.setNode(&fir);
        panel.updateProperties();
        auto combo = [&](const QString& label) {
            for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
                if (panel.propertiesTable()->item(r, 0) && panel.propertiesTable()->item(r, 0)->text() == label) return qobject_cast<QComboBox*>(panel.propertiesTable()->cellWidget(r, 1));
            return static_cast<QComboBox*>(nullptr);
        };
        auto sum = [&] { double total = 0.0; for (double h : FilterDesign::firCoefficients(fir)) total += h; return total; };
        if (auto* type = combo("Filter Type")) type->setCurrentText("Highpass");
        TEST_ASSERT(std::abs(sum()) < 0.1, QString("Choosing a high-pass FIR filter calculates its coefficients (sum %1)").arg(sum()));
        if (auto* type = combo("Filter Type")) type->setCurrentText("Custom");
        const QString own = "0.5, 0.5";
        fir.setProperty("coefficients", own);
        if (auto* window = combo("Window Function")) window->setCurrentText("Blackman");
        TEST_ASSERT(fir.getProperty("coefficients").toString() == own, "Your own coefficients stay");
        panel.clearNode();
    }
    {
        std::unique_ptr<NodeBase> cmpOwner(specNode("CMP_GT"));
        NodeBase& cmp = *cmpOwner;
        cmp.setProperty("hysteresis", 5.0);
        PropertiesPanel panel;
        panel.setNode(&cmp);
        panel.updateProperties();
        bool shown = false;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r)
            for (QWidget* w : rowEditors(panel.propertiesTable()->cellWidget(r, 1)))
                if (auto* spin = qobject_cast<QDoubleSpinBox*>(w)) shown |= spin->value() == 5.0;
        TEST_ASSERT(shown, "The inspector shows the hysteresis of an element that has one");
        panel.clearNode();
    }
}

/** TagNode and its typed subclasses */
TEST(LogicNodesTags)
{
    TagNode genericTag(DataType::Boolean, "Tag");
    TEST_ASSERT(genericTag.direction() == "receive", "TagNode default direction is receive");
    TEST_ASSERT(genericTag.tagName() == "TAG_1", "TagNode default name is TAG_1");
    TEST_ASSERT(genericTag.title() == "[>> TAG_1]", "TagNode receive title formatted with prefix");
    TEST_ASSERT(!genericTag.outputPins().isEmpty(), "Receive tag has output pin");
    TEST_ASSERT(genericTag.inputPins().isEmpty(), "Receive tag has no input pins");

    genericTag.setDirection("send");
    TEST_ASSERT(genericTag.direction() == "send", "TagNode switched direction to send");
    TEST_ASSERT(genericTag.title() == "[TAG_1 >>]", "TagNode send title formatted with suffix");
    TEST_ASSERT(!genericTag.inputPins().isEmpty(), "Send tag has input pin");
    TEST_ASSERT(genericTag.outputPins().isEmpty(), "Send tag has no output pins");

    genericTag.setTagName("INTERLOCK_BUS");
    TEST_ASSERT(genericTag.title() == "[INTERLOCK_BUS >>]", "TagNode title updated dynamically with tag name");

    genericTag.setTagDataType(DataType::Float);
    TEST_ASSERT(genericTag.tagDataType() == DataType::Float, "TagNode data type updated to Float");
    TEST_ASSERT(genericTag.inputPins().first()->dataType() == DataType::Float, "Pin data type synchronized with tag");

    BoolTagNode boolTag;
    TEST_ASSERT(boolTag.tagDataType() == DataType::Boolean, "BoolTagNode has Boolean DataType");
    TEST_ASSERT(boolTag.nodeType() == "BoolTag", "BoolTagNode nodeType is BoolTag");

    IntTagNode intTag;
    TEST_ASSERT(intTag.tagDataType() == DataType::Integer, "IntTagNode has Integer DataType");

    FloatTagNode floatTag;
    TEST_ASSERT(floatTag.tagDataType() == DataType::Float, "FloatTagNode has Float DataType");

    ComplexTagNode complexTag;
    TEST_ASSERT(complexTag.tagDataType() == DataType::Complex, "ComplexTagNode has Complex DataType");
}

/** Watermark and painting execution without crash */
TEST(NodeBasePaint)
{
    QPixmap pix(200, 150);
    QPainter painter(&pix);
    QStyleOptionGraphicsItem opt;

    QStringList testTypes = {"AND", "OR", "TON", "PID", "DigitalInput", "Tag"};
    for (const QString& t : testTypes) {
        NodeBase* n = NodeFactory::instance()->createNode(t);
        if (n) {
            TEST_ASSERT(!n->boundingRect().isEmpty(), QString("Node %1 has non-empty bounding rect").arg(t));
            n->paint(&painter, &opt, nullptr);
            delete n;
        }
    }
    TEST_ASSERT(true, "All node watermarks and paint routines executed cleanly without fault");
}

/** Bool, Int, Float, Complex registers */
TEST(LogicNodesRegisters)
{
    BoolRegisterNode boolReg;
    TEST_ASSERT(boolReg.nodeType() == "BoolRegister", "BoolRegisterNode nodeType matches");
    TEST_ASSERT(boolReg.address() == "%B0", "BoolRegisterNode default address is %B0");
    TEST_ASSERT(boolReg.registerMode() == "Normal", "BoolRegisterNode default mode is Normal");
    boolReg.setAddress("%B15");
    boolReg.setAlias("MOTOR_PERMISSIVE");
    TEST_ASSERT(boolReg.address() == "%B15", "BoolRegisterNode mutated address is %B15");
    TEST_ASSERT(boolReg.alias() == "MOTOR_PERMISSIVE", "BoolRegisterNode alias matches");
    TEST_ASSERT(boolReg.title() == "MOTOR_PERMISSIVE", "BoolRegisterNode title tracks alias");

    IntRegisterNode intReg;
    TEST_ASSERT(intReg.nodeType() == "IntRegister", "IntRegisterNode nodeType matches");
    TEST_ASSERT(intReg.initialValue() == 0, "IntRegisterNode default initial value is 0");
    intReg.setInitialValue(1234);
    intReg.setUnits("RPM");
    TEST_ASSERT(intReg.initialValue() == 1234, "IntRegisterNode mutated value is 1234");
    TEST_ASSERT(intReg.units() == "RPM", "IntRegisterNode units match");

    FloatRegisterNode floatReg;
    TEST_ASSERT(floatReg.nodeType() == "FloatRegister", "FloatRegisterNode nodeType matches");
    TEST_ASSERT(floatReg.address() == "%F0", "FloatRegisterNode default address is %F0");
    floatReg.setInitialValue(42.5);
    TEST_ASSERT(qFuzzyCompare(floatReg.initialValue(), 42.5), "FloatRegisterNode initial value preserved");

    ComplexRegisterNode complexReg;
    TEST_ASSERT(complexReg.nodeType() == "ComplexRegister", "ComplexRegisterNode nodeType matches");
    TEST_ASSERT(complexReg.address() == "%C0", "ComplexRegisterNode default address is %C0");
    complexReg.setAlias("PHASOR_Z");
    TEST_ASSERT(complexReg.alias() == "PHASOR_Z", "ComplexRegisterNode alias updated");
}

/** ConstantNode polymorphism and variable binding */
TEST(LogicNodesConstant)
{
    ConstantNode cNode;
    TEST_ASSERT(cNode.nodeType() == "Constant", "ConstantNode nodeType matches");
    TEST_ASSERT(cNode.dataType() == DataType::Boolean, "ConstantNode default dataType is Boolean");
    TEST_ASSERT(cNode.value().toBool() == true, "ConstantNode default value is true");
    TEST_ASSERT(cNode.title() == "TRUE", "ConstantNode title is TRUE");

    cNode.setValue(false);
    TEST_ASSERT(cNode.title() == "FALSE", "ConstantNode title toggles to FALSE");

    cNode.setDataType(DataType::Integer);
    TEST_ASSERT(cNode.dataType() == DataType::Integer, "ConstantNode switched to Integer");
    cNode.setValue(100);
    TEST_ASSERT(cNode.title() == "100", "ConstantNode integer title matches");

    cNode.setDataType(DataType::Float);
    TEST_ASSERT(cNode.dataType() == DataType::Float, "ConstantNode switched to Float");
    cNode.setValue(3.1415);
    TEST_ASSERT(cNode.title().startsWith("3.14"), "ConstantNode float title formatted");

    cNode.setValue("@MAX_SETPOINT");
    TEST_ASSERT(cNode.hasPropertyVariable("value"), "ConstantNode bound to variable MAX_SETPOINT");
    TEST_ASSERT(cNode.title() == "MAX_SETPOINT", "ConstantNode title reflects bound variable name");
}

/** Property variables (@VAR), SER trigger, Event Recorder masks, and operator quick-switching */
TEST(NodeBaseProperties)
{
    // Variable binding and resolution
    ProjectModel project;
    VariableManager* vm = project.variables();
    TEST_ASSERT(vm != nullptr, "VariableManager instance is valid");
    VariableDefinition* setpointVar = new VariableDefinition("VAR_SP_UUID", "SP_VAL", vm);
    setpointVar->setDefaultValue(42.5);
    setpointVar->setCurrentValue(42.5);
    vm->registerVariable(setpointVar);

    std::unique_ptr<NodeBase> andGateOwner(specNode("AND"));
    NodeBase& andGate = *andGateOwner;
    andGate.setVariables(vm);
    andGate.setProperty("threshold", "@SP_VAL");
    TEST_ASSERT(andGate.hasPropertyVariable("threshold"), "hasPropertyVariable detects @SP_VAL binding");
    TEST_ASSERT(andGate.getPropertyVariable("threshold") == "SP_VAL", "getPropertyVariable returns 'SP_VAL'");
    TEST_ASSERT(qFuzzyCompare(andGate.getProperty("threshold").toDouble(), 42.5), "getProperty resolves @SP_VAL to 42.5");

    andGate.clearPropertyVariable("threshold");
    TEST_ASSERT(!andGate.hasPropertyVariable("threshold"), "clearPropertyVariable detached variable reference");

    // SER properties
    andGate.setSerEnabled(true);
    TEST_ASSERT(andGate.isSerEnabled(), "NodeBase isSerEnabled returns true after setSerEnabled(true)");
    andGate.setSerTrigger("Falling");
    TEST_ASSERT(andGate.serTrigger() == "falling", "NodeBase serTrigger normalized to lowercase 'falling'");

    // Event Recorder bitmask & multi-level telemetry
    andGate.setEventRecEnabled(true);
    TEST_ASSERT(andGate.isEventRecEnabled(), "NodeBase isEventRecEnabled returns true");
    andGate.setEventRecLevelsMask(0x05); // Levels 1 and 3 (bits 0 and 2)
    TEST_ASSERT(andGate.isEventRecEnabledForLevel(1), "Level 1 enabled in mask 0x05");
    TEST_ASSERT(!andGate.isEventRecEnabledForLevel(2), "Level 2 disabled in mask 0x05");
    TEST_ASSERT(andGate.isEventRecEnabledForLevel(3), "Level 3 enabled in mask 0x05");
    andGate.setEventRecLevelEnabled(2, true);
    TEST_ASSERT(andGate.eventRecLevelsMask() == 0x07, "setEventRecLevelEnabled added level 2 (mask 0x07)");
    andGate.setEventRecTrigger(true);
    TEST_ASSERT(andGate.isEventRecTrigger(), "isEventRecTrigger returns true");

    // Gate & arithmetic quick-switching and arity
    TEST_ASSERT(andGate.isBooleanGate(), "andGate identified as boolean gate");
    TEST_ASSERT(!andGate.isArithmeticOp(), "andGate is not arithmetic op");
    TEST_ASSERT(andGate.gateInputCount() == 2, "Default gateInputCount is 2");
    andGate.setGateInputCount(4);
    TEST_ASSERT(andGate.gateInputCount() == 4, "setGateInputCount expanded input pin count to 4");
    andGate.switchOperation("OR");
    TEST_ASSERT(andGate.nodeType() == "OR", "switchOperation transitioned AND gate to OR");
    TEST_ASSERT(andGate.title() == "OR", "switchOperation updated title to OR");

    std::unique_ptr<NodeBase> addNodeOwner(specNode("ADD"));
    NodeBase& addNode = *addNodeOwner;
    TEST_ASSERT(addNode.isArithmeticOp(), "addNode identified as arithmetic op");
    addNode.setArithmeticDataType(DataType::Integer);
    TEST_ASSERT(addNode.arithmeticDataType() == DataType::Integer, "setArithmeticDataType set pins to Integer");
    addNode.switchOperation("MULTIPLY");
    TEST_ASSERT(addNode.nodeType() == "MULTIPLY", "switchOperation transitioned ADD to MULTIPLY");
    TEST_ASSERT(addNode.title() == "MUL (*)", "switchOperation updated title to MUL (*)");
}

/** Windowed-sinc FIR synthesis, Hamming/Blackman/Hann/Rect windows, and normalization */
TEST(FirFilterDesign)
{
    std::unique_ptr<NodeBase> firOwner(specNode("FIR_FILTER"));
    NodeBase& fir = *firOwner;
    TEST_ASSERT(fir.nodeType() == "FIR_FILTER", "FirFilterNode nodeType is FIR_FILTER");

    // Design 16-tap Lowpass Hamming filter at 1000 Hz, cutoff 100 Hz
    fir.setProperty("filter_type", "Lowpass");
    fir.setProperty("window_type", "Hamming");
    FilterDesign::setFirTaps(fir, 16);
    fir.setProperty("cutoff_hz", 100.0);
    FilterDesign::designFir(fir, 1000.0);

    QVector<double> coeffs = FilterDesign::firCoefficients(fir);
    TEST_ASSERT(coeffs.size() == 16, "FirFilterNode designed 16 coefficients for Lowpass");

    // Check DC gain normalization (sum should be approximately 1.0)
    double dcSum = 0.0;
    for (double c : coeffs) dcSum += c;
    TEST_ASSERT(std::abs(dcSum - 1.0) < 1e-3, "Lowpass FIR DC gain normalized to ~1.0");

    // Design Highpass filter: symmetric Type I requires odd taps to prevent zero at Nyquist
    fir.setProperty("filter_type", "Highpass");
    FilterDesign::setFirTaps(fir, 16); // Even taps should be automatically adjusted to odd (17)
    FilterDesign::designFir(fir, 1000.0);
    TEST_ASSERT(FilterDesign::firTaps(fir) % 2 == 1, "Highpass FIR adjusted even taps to odd symmetric Type I");
    TEST_ASSERT(FilterDesign::firCoefficients(fir).size() % 2 == 1, "parsedCoefficients matches odd taps count");

    // Verify Moving Average FIR mode
    fir.setProperty("filter_type", "Moving Average");
    FilterDesign::setFirTaps(fir, 10);
    FilterDesign::designFir(fir, 1000.0);
    QVector<double> avgCoeffs = FilterDesign::firCoefficients(fir);
    TEST_ASSERT(avgCoeffs.size() == 10, "Moving Average FIR has 10 coefficients");
    for (double c : avgCoeffs) {
        TEST_ASSERT(std::abs(c - 0.1) < 1e-4, "Moving Average coefficient is uniform 1/N = 0.1");
    }

    // Verify Blackman and Hann window designs complete without error
    fir.setProperty("filter_type", "Lowpass");
    fir.setProperty("window_type", "Blackman");
    FilterDesign::setFirTaps(fir, 21);
    FilterDesign::designFir(fir, 1000.0);
    TEST_ASSERT(FilterDesign::firCoefficients(fir).size() == 21, "Blackman windowed FIR designed 21 coefficients");

    fir.setProperty("window_type", "Hann");
    FilterDesign::designFir(fir, 1000.0);
    TEST_ASSERT(FilterDesign::firCoefficients(fir).size() == 21, "Hann windowed FIR designed 21 coefficients");
}

/** Serial Bus Elements (I2C Master, SPI Master) */
TEST(LogicNodesBus)
{
    I2CNode i2c;
    TEST_ASSERT(i2c.nodeType() == "I2C", "I2CNode nodeType is I2C");
    TEST_ASSERT(i2c.title() == "I2C Master", "I2CNode default title is I2C Master");
    TEST_ASSERT(i2c.devAddr() == "0x48", "I2CNode default devAddr is 0x48");
    TEST_ASSERT(i2c.reg() == 0, "I2CNode default reg is 0");
    TEST_ASSERT(i2c.speed() == "100 kHz (Standard)", "I2CNode default speed is 100 kHz");
    TEST_ASSERT(i2c.pollRateMs() == 100, "I2CNode default pollRateMs is 100");
    TEST_ASSERT(i2c.inputPins().size() == 1, "I2CNode has 1 input pin");
    TEST_ASSERT(i2c.inputPins().first()->name() == "Trigger", "I2CNode input pin is Trigger");
    TEST_ASSERT(i2c.outputPins().size() == 2, "I2CNode has 2 output pins");
    TEST_ASSERT(i2c.outputPins()[0]->name() == "Status", "I2CNode output pin 0 is Status");
    TEST_ASSERT(i2c.outputPins()[1]->name() == "Data", "I2CNode output pin 1 is Data");

    // Mutators
    i2c.setDevAddr("0x68");
    TEST_ASSERT(i2c.devAddr() == "0x68", "I2CNode setDevAddr updates address");
    i2c.setReg(0x1B);
    TEST_ASSERT(i2c.reg() == 0x1B, "I2CNode setReg updates register offset");
    i2c.setSpeed("400 kHz (Fast)");
    TEST_ASSERT(i2c.speed() == "400 kHz (Fast)", "I2CNode setSpeed updates speed");
    i2c.setPollRateMs(25);
    TEST_ASSERT(i2c.pollRateMs() == 25, "I2CNode setPollRateMs updates poll rate");

    SpiNode spi;
    TEST_ASSERT(spi.nodeType() == "SPI", "SpiNode nodeType is SPI");
    TEST_ASSERT(spi.title() == "SPI Master", "SpiNode default title is SPI Master");
    TEST_ASSERT(spi.csPin() == 10, "SpiNode default csPin is 10");
    TEST_ASSERT(spi.speed() == "4 MHz", "SpiNode default speed is 4 MHz");
    TEST_ASSERT(spi.mode() == 0, "SpiNode default mode is 0");
    TEST_ASSERT(spi.pollRateMs() == 0, "SpiNode default pollRateMs is 0");
    TEST_ASSERT(spi.inputPins().size() == 1, "SpiNode has 1 input pin");
    TEST_ASSERT(spi.inputPins().first()->name() == "Trigger", "SpiNode input pin is Trigger");
    TEST_ASSERT(spi.outputPins().size() == 2, "SpiNode has 2 output pins");

    // Mutators
    spi.setCsPin(4);
    TEST_ASSERT(spi.csPin() == 4, "SpiNode setCsPin updates CS pin");
    spi.setSpeed("10 MHz");
    TEST_ASSERT(spi.speed() == "10 MHz", "SpiNode setSpeed updates speed");
    spi.setMode(2);
    TEST_ASSERT(spi.mode() == 2, "SpiNode setMode updates mode");
    spi.setPollRateMs(10);
    TEST_ASSERT(spi.pollRateMs() == 10, "SpiNode setPollRateMs updates poll rate");
}

/** Complex arithmetic operators (CADD, CSUB, CMUL, CDIV) and phasor polar/rectangular coordinate conversions */
TEST(LogicNodesComplex)
{
    std::unique_ptr<NodeBase> caddOwner(specNode("CADD"));
    NodeBase& cadd = *caddOwner;
    TEST_ASSERT(cadd.nodeType() == "CADD", "CAddNode has nodeType CADD");
    TEST_ASSERT(cadd.inputPins().size() == 2, "CAddNode has 2 input pins");
    TEST_ASSERT(cadd.outputPins().size() == 1, "CAddNode has 1 output pin");
    TEST_ASSERT(cadd.inputPins()[0]->dataType() == DataType::Complex, "CAddNode input A is Complex");
    TEST_ASSERT(cadd.outputPins()[0]->dataType() == DataType::Complex, "CAddNode output is Complex");
    TEST_ASSERT(cadd.backgroundColor() == QColor(230, 81, 0), "CAddNode background is orange (230, 81, 0)");

    std::unique_ptr<NodeBase> csubOwner(specNode("CSUB"));
    NodeBase& csub = *csubOwner;
    TEST_ASSERT(csub.nodeType() == "CSUB", "CSubNode has nodeType CSUB");
    TEST_ASSERT(csub.inputPins().size() == 2 && csub.outputPins().size() == 1, "CSubNode pin counts correct");

    std::unique_ptr<NodeBase> cmulOwner(specNode("CMUL"));
    NodeBase& cmul = *cmulOwner;
    TEST_ASSERT(cmul.nodeType() == "CMUL", "CMulNode has nodeType CMUL");

    std::unique_ptr<NodeBase> cdivOwner(specNode("CDIV"));
    NodeBase& cdiv = *cdivOwner;
    TEST_ASSERT(cdiv.nodeType() == "CDIV", "CDivNode has nodeType CDIV");

    std::unique_ptr<NodeBase> c2pOwner(specNode("COMPLEX2POLAR"));
    NodeBase& c2p = *c2pOwner;
    TEST_ASSERT(c2p.nodeType() == "COMPLEX2POLAR", "Complex2PolarNode has nodeType COMPLEX2POLAR");
    TEST_ASSERT(c2p.inputPins().size() == 1 && c2p.outputPins().size() == 2, "Complex2PolarNode has 1 in and 2 out pins");
    TEST_ASSERT(c2p.inputPins()[0]->dataType() == DataType::Complex, "Complex2PolarNode input is Complex");
    TEST_ASSERT(c2p.outputPins()[0]->dataType() == DataType::Float, "Complex2PolarNode output Mag is Float");
    TEST_ASSERT(c2p.outputPins()[1]->dataType() == DataType::Float, "Complex2PolarNode output Ang is Float");

    std::unique_ptr<NodeBase> c2rOwner(specNode("COMPLEX2RECT"));
    NodeBase& c2r = *c2rOwner;
    TEST_ASSERT(c2r.nodeType() == "COMPLEX2RECT", "Complex2RectNode has nodeType COMPLEX2RECT");
    TEST_ASSERT(c2r.outputPins().size() == 2, "Complex2RectNode outputs Real and Imag");

    std::unique_ptr<NodeBase> r2cOwner(specNode("RECT2COMPLEX"));
    NodeBase& r2c = *r2cOwner;
    TEST_ASSERT(r2c.nodeType() == "RECT2COMPLEX", "Rect2ComplexNode has nodeType RECT2COMPLEX");
    TEST_ASSERT(r2c.inputPins().size() == 2 && r2c.outputPins().size() == 1, "Rect2ComplexNode has 2 in and 1 out pins");
    TEST_ASSERT(r2c.outputPins()[0]->dataType() == DataType::Complex, "Rect2ComplexNode output is Complex");

    std::unique_ptr<NodeBase> p2cOwner(specNode("POLAR2COMPLEX"));
    NodeBase& p2c = *p2cOwner;
    TEST_ASSERT(p2c.nodeType() == "POLAR2COMPLEX", "Polar2ComplexNode has nodeType POLAR2COMPLEX");

    std::unique_ptr<NodeBase> r2pOwner(specNode("RECT2POLAR"));
    NodeBase& r2p = *r2pOwner;
    TEST_ASSERT(r2p.nodeType() == "RECT2POLAR", "Rect2PolarNode has nodeType RECT2POLAR");
    TEST_ASSERT(r2p.inputPins().size() == 2 && r2p.outputPins().size() == 2, "Rect2PolarNode has 2 in and 2 out pins");

    std::unique_ptr<NodeBase> p2rOwner(specNode("POLAR2RECT"));
    NodeBase& p2r = *p2rOwner;
    TEST_ASSERT(p2r.nodeType() == "POLAR2RECT", "Polar2RectNode has nodeType POLAR2RECT");
    TEST_ASSERT(p2r.inputPins().size() == 2 && p2r.outputPins().size() == 2, "Polar2RectNode has 2 in and 2 out pins");

    std::unique_ptr<NodeBase> pshiftOwner(specNode("PHASOR_SHIFT"));
    NodeBase& pshift = *pshiftOwner;
    TEST_ASSERT(pshift.nodeType() == "PHASOR_SHIFT", "PhasorShiftNode has nodeType PHASOR_SHIFT");
    TEST_ASSERT(pshift.inputPins().size() == 3 && pshift.outputPins().size() == 2, "PhasorShiftNode has 3 in (Real, Imag, Delta) and 2 out (Real, Imag)");
}

/** Complex math and phasor node registrations in NodeFactory */
TEST(RegisterComplexNodes)
{
    NodeFactory* nf = NodeFactory::instance();
    TEST_ASSERT(nf != nullptr, "NodeFactory instance exists");

    const QStringList complexTypes = {
        "CADD", "CSUB", "CMUL", "CDIV",
        "COMPLEX2POLAR", "COMPLEX2RECT", "RECT2COMPLEX", "POLAR2COMPLEX",
        "RECT2POLAR", "POLAR2RECT", "PHASOR_SHIFT"
    };

    for (const QString& typeId : complexTypes) {
        TEST_ASSERT(nf->isValidNodeType(typeId), QString("NodeType '%1' is registered").arg(typeId).toUtf8().constData());
        TEST_ASSERT(nf->canCreateNode(typeId), QString("Can create node for '%1'").arg(typeId).toUtf8().constData());

        NodeMetadata meta = nf->getNodeMetadata(typeId);
        TEST_ASSERT(meta.category == "Complex Math & Phasors", QString("Category for '%1' is Complex Math & Phasors").arg(typeId).toUtf8().constData());

        NodeBase* created = nf->createNode(typeId);
        TEST_ASSERT(created != nullptr, QString("Factory successfully created instance of '%1'").arg(typeId).toUtf8().constData());
        if (created) {
            delete created;
        }
    }

    // Pin definitions and conversions check
    NodeBase* c2p = nf->createNode("COMPLEX2POLAR");
    TEST_ASSERT(c2p != nullptr, "COMPLEX2POLAR node created");
    if (c2p) {
        TEST_ASSERT(c2p->inputPins().size() == 1, "COMPLEX2POLAR has 1 input");
        TEST_ASSERT(c2p->inputPins()[0]->dataType() == DataType::Complex, "COMPLEX2POLAR input is Complex");
        TEST_ASSERT(c2p->outputPins().size() == 2, "COMPLEX2POLAR has 2 outputs");
        TEST_ASSERT(c2p->outputPins()[0]->dataType() == DataType::Float, "COMPLEX2POLAR output 0 is Float Mag");
        TEST_ASSERT(c2p->outputPins()[1]->dataType() == DataType::Float, "COMPLEX2POLAR output 1 is Float Ang");
        delete c2p;
    }

    NodeBase* p2c = nf->createNode("POLAR2COMPLEX");
    TEST_ASSERT(p2c != nullptr, "POLAR2COMPLEX node created");
    if (p2c) {
        TEST_ASSERT(p2c->inputPins().size() == 2, "POLAR2COMPLEX has 2 inputs");
        TEST_ASSERT(p2c->inputPins()[0]->dataType() == DataType::Float, "POLAR2COMPLEX input 0 is Float Mag");
        TEST_ASSERT(p2c->inputPins()[1]->dataType() == DataType::Float, "POLAR2COMPLEX input 1 is Float Ang");
        TEST_ASSERT(p2c->outputPins().size() == 1, "POLAR2COMPLEX has 1 output");
        TEST_ASSERT(p2c->outputPins()[0]->dataType() == DataType::Complex, "POLAR2COMPLEX output is Complex");
        delete p2c;
    }
}

/** Dedicated registration unit for boolean/numeric comparators */
TEST(RegisterComparatorNodes)
{
    NodeFactory* factory = NodeFactory::instance();
    const QStringList compTypes = {
        "CMP_GT", "CMP_LT", "CMP_GE", "CMP_LE", "CMP_EQ", "CMP_NE"
    };
    for (const QString& cType : compTypes) {
        TEST_ASSERT(factory->getAvailableNodeTypes().contains(cType), QString("NodeFactory has registered comparator '%1'").arg(cType));
        NodeMetadata meta = factory->getNodeMetadata(cType);
        TEST_ASSERT(meta.category == "Math & Comparators", QString("Comparator '%1' category is Math & Comparators").arg(cType));
        TEST_ASSERT(meta.tags.contains("compare"), QString("Comparator '%1' has 'compare' tag").arg(cType));
    }

    // Test CMP_GT node instantiation and type
    NodeBase* gtNode = factory->createNode("CMP_GT");
    TEST_ASSERT(gtNode != nullptr, "Factory created CMP_GT node");
    TEST_ASSERT((gtNode && gtNode->nodeType().compare("CMP_GT", Qt::CaseInsensitive) == 0), "CMP_GT casts to CmpGtNode");
    TEST_ASSERT(gtNode->inputPins().size() == 2, "CMP_GT has 2 inputs");
    TEST_ASSERT(gtNode->outputPins().size() == 1, "CMP_GT has 1 output");
    delete gtNode;

    // Test CMP_LT node instantiation and type
    NodeBase* ltNode = factory->createNode("CMP_LT");
    TEST_ASSERT(ltNode != nullptr, "Factory created CMP_LT node");
    TEST_ASSERT((ltNode && ltNode->nodeType().compare("CMP_LT", Qt::CaseInsensitive) == 0), "CMP_LT casts to CmpLtNode");
    TEST_ASSERT(ltNode->inputPins().size() == 2, "CMP_LT has 2 inputs");
    TEST_ASSERT(ltNode->outputPins().size() == 1, "CMP_LT has 1 output");
    delete ltNode;

    // Test CMP_GE node instantiation and type
    NodeBase* geNode = factory->createNode("CMP_GE");
    TEST_ASSERT(geNode != nullptr, "Factory created CMP_GE node");
    TEST_ASSERT((geNode && geNode->nodeType().compare("CMP_GE", Qt::CaseInsensitive) == 0), "CMP_GE casts to CmpGeNode");
    TEST_ASSERT(geNode->inputPins().size() == 2, "CMP_GE has 2 inputs");
    TEST_ASSERT(geNode->outputPins().size() == 1, "CMP_GE has 1 output");
    delete geNode;

    // Test CMP_LE node instantiation and type
    NodeBase* leNode = factory->createNode("CMP_LE");
    TEST_ASSERT(leNode != nullptr, "Factory created CMP_LE node");
    TEST_ASSERT((leNode && leNode->nodeType().compare("CMP_LE", Qt::CaseInsensitive) == 0), "CMP_LE casts to CmpLeNode");
    TEST_ASSERT(leNode->inputPins().size() == 2, "CMP_LE has 2 inputs");
    TEST_ASSERT(leNode->outputPins().size() == 1, "CMP_LE has 1 output");
    delete leNode;

    // Test CMP_EQ node instantiation and type
    NodeBase* eqNode = factory->createNode("CMP_EQ");
    TEST_ASSERT(eqNode != nullptr, "Factory created CMP_EQ node");
    TEST_ASSERT((eqNode && eqNode->nodeType().compare("CMP_EQ", Qt::CaseInsensitive) == 0), "CMP_EQ casts to CmpEqNode");
    TEST_ASSERT(eqNode->inputPins().size() == 2, "CMP_EQ has 2 inputs");
    TEST_ASSERT(eqNode->outputPins().size() == 1, "CMP_EQ has 1 output");
    delete eqNode;

    // Test CMP_NE node instantiation and type
    NodeBase* neNode = factory->createNode("CMP_NE");
    TEST_ASSERT(neNode != nullptr, "Factory created CMP_NE node");
    TEST_ASSERT((neNode && neNode->nodeType().compare("CMP_NE", Qt::CaseInsensitive) == 0), "CMP_NE casts to CmpNeNode");
    TEST_ASSERT(neNode->inputPins().size() == 2, "CMP_NE has 2 inputs");
    TEST_ASSERT(neNode->outputPins().size() == 1, "CMP_NE has 1 output");
    delete neNode;
}

} // namespace LogicElements
