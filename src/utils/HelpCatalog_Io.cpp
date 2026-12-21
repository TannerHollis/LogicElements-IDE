#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogIo()
{
    // =========================================================================
    // 6. Board I/O & Memory Registers
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "DigitalInput";
        d.displayName = "Digital Input";
        d.category = "Board I/O";
        d.standard = "Microcontroller GPIO";
        d.summary = "Reads a digital input of the board";
        d.detailedDescription = "Defines a physical digital input channel mapped to hardware microcontroller GPIO. Evaluated every PLC scan before logic execution.";
        d.outputs = { {"out", "Bool", "Live hardware GPIO state"} };
        d.parameters = {
            {"address", "String", "%DIN0", "Microcontroller hardware input address"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "(no instruction emitted — defines source address for consumers)";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "DigitalOutput";
        d.displayName = "Digital Output";
        d.category = "Board I/O";
        d.standard = "Microcontroller GPIO";
        d.summary = "Switches a digital output of the board";
        d.detailedDescription = "Writes calculated boolean logic state to physical microcontroller GPIO pin at the end of each scan. When the program stops, the pin takes its safe state.";
        d.inputs = { {"in", "Bool", "Boolean value to flush to physical hardware pin"} };
        d.parameters = {
            {"address", "String", "%DOUT0", "Microcontroller hardware output address"},
            {"safe_state", "Integer", "0", "Value after the program stops or a scan fails: 0 for off, 1 for on"}
        };
        d.markdownFile = "ELEMENTS.md";
        d.exampleDisasm = "[0000]  MOVE           DIN[0]       -            -> DOUT[0]";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "AnalogInput";
        d.displayName = "Analog Input";
        d.category = "Board I/O";
        d.standard = "Microcontroller ADC";
        d.summary = "Physical analog input channel reading from MCU ADC (AIN0, AIN1, ...)";
        d.detailedDescription = "Reads analog voltage from microcontroller ADC converter. Supports automatic linear scaling to engineering units directly at the compiler level.";
        d.outputs = { {"out", "Float", "Analog measurement scaled to engineering units"} };
        d.parameters = {
            {"channel", "String", "%AIN0", "Hardware ADC channel index"},
            {"raw_min", "Float", "0.0", "Smallest value from the board, in volts for most boards"},
            {"raw_max", "Float", "3.3", "Largest value from the board (e.g. 3.3 for volts, or 4095 for the counts of a 12-bit ADC)"},
            {"scale_min", "Float", "0.0", "Engineering unit minimum (e.g. 0.0 V)"},
            {"scale_max", "Float", "10.0", "Engineering unit maximum (e.g. 10.0 V)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "AnalogOutput";
        d.displayName = "Analog Output";
        d.category = "Board I/O";
        d.standard = "Microcontroller DAC";
        d.summary = "Physical analog output channel driving MCU DAC or filtered PWM (AOUT0, AOUT1, ...)";
        d.detailedDescription = "Drives analog voltage output from microcontroller digital-to-analog converter (DAC). Accepts floating-point values from math and filter blocks. When the program stops, the channel takes its safe value.";
        d.inputs = { {"in", "Float", "Analog signal value to write to DAC"} };
        d.parameters = {
            {"channel", "String", "%AOUT0", "Hardware DAC channel index"},
            {"safe_value", "Float", "0.0", "Value after the program stops or a scan fails"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "BoolRegister";
        d.displayName = "Bool Register";
        d.category = "Registers & Memory";
        d.standard = "Bool register (%B)";
        d.summary = "Named boolean memory register / internal coil";
        d.inputs = { {"in", "Bool", "Input value to store in register"} };
        d.outputs = { {"out", "Bool", "Stored boolean register value"} };
        d.parameters = {
            {"alias", "String", "", "Name of the register. The compiler chooses its place."}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FloatRegister";
        d.displayName = "Float Register";
        d.category = "Registers & Memory";
        d.standard = "Float register (%F)";
        d.summary = "Named float memory register";
        d.inputs = { {"in", "Float", "Input float value to store in register"} };
        d.outputs = { {"out", "Float", "Stored float register value"} };
        d.parameters = {
            {"alias", "String", "", "Name of the register. The compiler chooses its place."}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "Constant";
        d.displayName = "Constant";
        d.category = "Registers & Memory";
        d.standard = "Literal";
        d.summary = "Literal numeric or boolean constant injected directly into bytecode operands";
        d.outputs = { {"out", "Float/Int/Bool", "Literal constant value"} };
        d.parameters = {
            {"value", "Float", "0.0", "Constant numeric or boolean literal value"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 7. Communication & Hardware Peripherals
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "I2C";
        d.displayName = "I2C Master";
        d.category = "Communication & Peripherals";
        d.standard = "Hardware Bus";
        d.summary = "Not supported yet. It can't exchange data with a device, and a circuit with it doesn't compile.";
        d.inputs = { {"Trigger", "Bool", "Initiate I2C transfer on rising edge"} };
        d.outputs = {
            {"Success", "Bool", "True if transaction acknowledged by peripheral"},
            {"DataByte0", "Integer", "Received data byte"}
        };
        d.parameters = {
            {"bus_address", "String", "0x68", "7-bit hexadecimal I2C device address"},
            {"register_address", "String", "0x00", "Internal device register address"},
            {"read_length", "Integer", "1", "Number of bytes to read"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "SPI";
        d.displayName = "SPI Master";
        d.category = "Communication & Peripherals";
        d.standard = "Hardware Bus";
        d.summary = "Not supported yet. It can't exchange data with a device, and a circuit with it doesn't compile.";
        d.inputs = {
            {"Trigger", "Bool", "Initiate transfer"},
            {"TxData", "Integer", "Data byte or word to transmit"}
        };
        d.outputs = {
            {"RxData", "Integer", "Received data byte or word"},
            {"Done", "Bool", "Transfer completed flag"}
        };
        d.parameters = {
            {"chip_select", "Integer", "0", "Hardware chip select / slave select pin index"},
            {"baudrate_hz", "Integer", "1000000", "SPI clock frequency in Hertz"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 14. Tags & Additional Registers
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "BoolTag";
        d.displayName = "Bool Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named boolean process tag — a labeled read/write boolean variable in the process image";
        d.detailedDescription =
            "A BoolTag defines a named boolean variable in the process data image. Tags serve as symbolic "
            "cross-references: any element can write to or read from a tag by name, enabling clean signal "
            "routing without explicit wiring across long distances in a circuit.";
        d.inputs = { {"in", "Bool", "Optional write input — value to publish to tag"} };
        d.outputs = { {"out", "Bool", "Current tag value"} };
        d.parameters = {
            {"tag_name", "String", "BoolTag0", "Unique symbolic name for this boolean process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "IntTag";
        d.displayName = "Int Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named integer process tag — a labeled read/write integer variable in the process image";
        d.inputs = { {"in", "Integer", "Optional write input — value to publish to tag"} };
        d.outputs = { {"out", "Integer", "Current tag value"} };
        d.parameters = {
            {"tag_name", "String", "IntTag0", "Unique symbolic name for this integer process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "FloatTag";
        d.displayName = "Float Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named float process tag — a labeled read/write float variable in the process image";
        d.inputs = { {"in", "Float", "Optional write input — value to publish to tag"} };
        d.outputs = { {"out", "Float", "Current float tag value"} };
        d.parameters = {
            {"tag_name", "String", "FloatTag0", "Unique symbolic name for this float process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ComplexTag";
        d.displayName = "Complex Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Named complex phasor process tag — a labeled read/write complex variable in the process image";
        d.inputs = { {"in", "Complex", "Optional write input — complex value to publish to tag"} };
        d.outputs = { {"out", "Complex", "Current complex tag value"} };
        d.parameters = {
            {"tag_name", "String", "ComplexTag0", "Unique symbolic name for this complex process tag"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "Tag";
        d.displayName = "Generic Tag";
        d.category = "Hardware I/O & Memory";
        d.standard = "Tag / Named Variable";
        d.summary = "Generic named process tag with auto-inferred type from connected signals";
        d.inputs = { {"in", "Any", "Input value to publish to the tag"} };
        d.outputs = { {"out", "Any", "Current tag value (same type as in)"} };
        d.parameters = {
            {"tag_name", "String", "Tag0", "Unique symbolic tag name"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "IntRegister";
        d.displayName = "Int Register";
        d.category = "Registers & Memory";
        d.standard = "PLC Register (%N)";
        d.summary = "Named integer memory register in the process image";
        d.inputs = { {"in", "Integer", "Integer value to store in register"} };
        d.outputs = { {"out", "Integer", "Stored integer register value"} };
        d.parameters = {
            {"alias", "String", "", "Name of the register. The compiler chooses its place."}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    {
        ElementDocInfo d;
        d.typeId = "ComplexRegister";
        d.displayName = "Complex Register";
        d.category = "Registers & Memory";
        d.standard = "PLC Register (%C)";
        d.summary = "Named complex phasor memory register in the process image";
        d.inputs = { {"in", "Complex Phasor", "Complex phasor value to store"} };
        d.outputs = { {"out", "Complex Phasor", "Stored complex phasor value"} };
        d.parameters = {
            {"alias", "String", "", "Name of the register. The compiler chooses its place."}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // --- Embedded Code / HDL Block ---
    {
        ElementDocInfo d;
        d.typeId = "HDL_BLOCK";
        d.displayName = "HDL Block";
        d.category = "Embedded Code";
        d.standard = "LogicElements Hardware Description Language (HDL)";
        d.summary = "Hardware Description Language block synthesizing into cycle-bounded logic gates, arithmetic units, multiplexers, complex phasor calculators, and state registers (wire/reg)";
        d.detailedDescription = "Allows authoring circuit designs programmatically using high-level hardware description syntax. Statements define combinational nets ('wire') and synchronous clocked registers ('reg'). Supports full 64-bit complex phasor math (polar2complex, rect2complex, .real/.imag/.mag/.angle, CADD/CSUB/CMUL/CDIV). During circuit compilation, the HDL block is lowered directly into discrete hardware primitives (ALUs, MUXes, logic gates, and registers) and synthesized nets without runtime VM interpreter overhead.";
        d.formulaOrTiming = "Hardware synthesis: 'wire' nets synthesize with zero delay (t=0); 'reg' variables synthesize clocked registers with unit scan delay (z^-1) and non-blocking semantics; conditionals synthesize to MUXes.";
        d.inputs = { {"in0", "Float / Int / Bool / Complex", "Configurable inputs defined in HDL Block Editor"} };
        d.outputs = { {"out0", "Float / Int / Bool / Complex", "Configurable outputs defined in HDL Block Editor"} };
        d.parameters = {
            {"code", "String", "wire float sum = in_a + in_b;\nout = sum;", "HDL statements defining hardware signals, wires, and registers"},
            {"inputs", "Array", "[]", "JSON array of input port definitions: [{name, type}]"},
            {"outputs", "Array", "[]", "JSON array of output port definitions: [{name, type}]"}
        };
        d.markdownFile = "HDL_BLOCK_GUIDE.md";
        registerDoc(d);

        // Backward compatibility alias for CODE_BLOCK
        ElementDocInfo dCb = d;
        dCb.typeId = "CODE_BLOCK";
        dCb.displayName = "Code Block (HDL)";
        registerDoc(dCb);
    }
}
