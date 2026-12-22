#include "stdafx.h"
#include "BoardProfile.h"
#include "../Common.h"
#include <QtGui/QColor>

QMap<QString, BoardProfile> BoardProfile::builtinProfiles()
{
    QMap<QString, BoardProfile> map;
    map["STM32F401RE-Nucleo"] = createDefaultSTM32();
    map["STM32F746G-DISCO"] = createDefaultSTM32F746();
    map["RP2040-Pico"] = createDefaultRP2040();
    map["RP2350-Pico2-W"] = createDefaultRP2350();
    map["RPi_Zero_W_BareMetal"] = createDefaultRPiZero();
    map["ATmega328P-Arduino"] = createDefaultAVR();
    map["Desktop-Simulator"] = createDefaultSimulator();
    map["Generic-Relay-32AI"] = createDefaultGenericRelay();
    return map;
}

BoardProfile BoardProfile::createDefaultSTM32()
{
    BoardProfile p("STM32F401RE-Nucleo");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 16;
    lim.digitalOutputs = 16;
    lim.analogInputs = 6;
    lim.analogOutputs = 2;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 64;
    lim.complexRegs = 32;
    lim.workspaceBytes = 2048;
    lim.maxAliases = 32;
    lim.timers = 16;
    lim.counters = 8;
    lim.configSlots = 3;
    lim.slotSizeBytes = 2048;
    lim.dspFilters = 16;
    lim.nsPerAbstractCycle = 600;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    p.setPinMapping(false, "%DIN0", "USER_BUTTON", "PC13", "Onboard User Pushbutton (active-low)");
    p.setPinMapping(false, "%DIN1", "LIMIT_SW_FWD", "PA0", "Forward Limit Switch");
    p.setPinMapping(false, "%DIN2", "LIMIT_SW_REV", "PA1", "Reverse Limit Switch");
    p.setPinMapping(false, "%DIN3", "ESTOP", "PA4", "Emergency Stop Contact");
    for (int i = 4; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%DIN%1").arg(i), "", QString("PC%1").arg(i), QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%DOUT0", "USER_LED", "PA5", "Green Onboard LED (LD2)");
    p.setPinMapping(true, "%DOUT1", "MOTOR_FWD", "PB0", "Motor Forward Relay");
    p.setPinMapping(true, "%DOUT2", "MOTOR_REV", "PB7", "Motor Reverse Relay");
    p.setPinMapping(true, "%DOUT3", "ALARM_BUZZER", "PB6", "Fault Alarm Buzzer");
    for (int i = 4; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%DOUT%1").arg(i), "", QString("PB%1").arg(i), QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("%AIN0", "AIN_A0", "PA0", "Arduino Header A0 / ADC1_IN0");
    p.setAnalogPinMapping("%AIN1", "AIN_A1", "PA1", "Arduino Header A1 / ADC1_IN1");
    p.setAnalogPinMapping("%AIN2", "AIN_A2", "PA4", "Arduino Header A2 / ADC1_IN4");
    p.setAnalogPinMapping("%AIN3", "AIN_A3", "PB0", "Arduino Header A3 / ADC1_IN8");
    p.setAnalogPinMapping("%AIN4", "AIN_A4", "PC1", "Arduino Header A4 / ADC1_IN11");
    p.setAnalogPinMapping("%AIN5", "AIN_A5", "PC0", "Arduino Header A5 / ADC1_IN10");
    p.setAnalogPinMapping("%AOUT0", "AOUT0", "PA4", "Arduino Header A2 / DAC1_OUT");
    p.setAnalogPinMapping("%AOUT1", "AOUT1", "PA5", "Arduino Header D13 / DAC2_OUT");

    // Built-in Board Designer Custom Nodes
    CustomNodeDefinition pwm;
    pwm.typeId = "PWM_Generator";
    pwm.displayName = "PWM Generator";
    pwm.category = "STM32 Peripherals";
    pwm.description = "Hardware timer-driven PWM pulse generator for motor and LED control.";
    pwm.color = QColor("#388E3C");
    pwm.customOpcode = LogicElements::OP_EXT_CALL;
    pwm.functionId = 1;
    pwm.cFunction = "bsp_stm32_pwm_set";
    pwm.cHeader = "<bsp_pwm.h>";
    pwm.addInput("Enable", DataType::Boolean);
    pwm.addInput("DutyCycle", DataType::Float, 50.0);
    pwm.addOutput("Active", DataType::Boolean);
    CustomPropertyDef pPwmTimer;
    pPwmTimer.key = "timer_channel";
    pPwmTimer.label = "Timer Channel";
    pPwmTimer.type = "enum";
    pPwmTimer.defaultValue = "TIM1_CH1";
    pPwmTimer.enumOptions = QStringList() << "TIM1_CH1" << "TIM2_CH1" << "TIM3_CH1";
    pwm.addProperty(pPwmTimer);
    CustomPropertyDef pPwmFreq;
    pPwmFreq.key = "frequency_hz";
    pPwmFreq.label = "Frequency";
    pPwmFreq.type = "float";
    pPwmFreq.defaultValue = 1000.0;
    pPwmFreq.minVal = 1.0;
    pPwmFreq.maxVal = 100000.0;
    pPwmFreq.unit = "Hz";
    pwm.addProperty(pPwmFreq);
    p.addCustomNode(pwm);

    CustomNodeDefinition enc;
    enc.typeId = "QuadratureEncoder";
    enc.displayName = "Quadrature Encoder";
    enc.category = "STM32 Peripherals";
    enc.description = "Hardware timer in quadrature encoder mode for motor feedback.";
    enc.color = QColor("#0288D1");
    enc.customOpcode = LogicElements::OP_EXT_CALL;
    enc.functionId = 2;
    enc.cFunction = "bsp_stm32_encoder_read";
    enc.cHeader = "<bsp_encoder.h>";
    enc.addInput("Reset", DataType::Boolean);
    enc.addOutput("Count", DataType::Integer);
    enc.addOutput("Speed", DataType::Float);
    CustomPropertyDef pEncCpr;
    pEncCpr.key = "cpr";
    pEncCpr.label = "Counts Per Rev (CPR)";
    pEncCpr.type = "int";
    pEncCpr.defaultValue = 1024;
    pEncCpr.minVal = 1.0;
    pEncCpr.maxVal = 65535.0;
    enc.addProperty(pEncCpr);
    p.addCustomNode(enc);

    return p;
}

BoardProfile BoardProfile::createDefaultSTM32F746()
{
    BoardProfile p("STM32F746G-DISCO");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 16;
    lim.digitalOutputs = 16;
    lim.analogInputs = 6;
    lim.analogOutputs = 16;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 64;
    lim.complexRegs = 32;
    lim.workspaceBytes = 65536;
    lim.maxAliases = 32;
    lim.timers = 16;
    lim.counters = 8;
    lim.configSlots = 2;
    lim.slotSizeBytes = 16384;
    lim.dspFilters = 16;
    lim.nsPerAbstractCycle = 150;
    lim.nvramTotalBytes = 262144; // Kept values: QSPI flash: 64 sectors, the most a region takes
    lim.nvramBlockSize = 4096;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.fpu = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    // Pin mappings matching stm32f746g_disco.leconfig
    p.setPinMapping(false, "%DIN0", "BTN_USER", "PI11", "Onboard Blue Pushbutton B1 (active-high)");
    p.setPinMapping(false, "%DIN1", "LIMIT_SW_FWD", "PG6", "Arduino Header D2 Digital Input");
    p.setPinMapping(false, "%DIN2", "LIMIT_SW_REV", "PG7", "Arduino Header D4 Digital Input");
    p.setPinMapping(false, "%DIN3", "ESTOP", "PI3", "Arduino Header D7 Emergency Stop");
    p.setPinMapping(false, "%DIN4", "TOUCH_START", "LCD_TOUCH", "Screen Soft Button: START");
    p.setPinMapping(false, "%DIN5", "TOUCH_STOP", "LCD_TOUCH", "Screen Soft Button: STOP");
    p.setPinMapping(false, "%DIN6", "TOUCH_TRIP", "LCD_TOUCH", "Screen Soft Button: TRIP INJECT");
    for (int i = 7; i < 16; ++i) {
        p.setPinMapping(false, QString("%DIN%1").arg(i), QString("IN%1").arg(i), "", QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%DOUT0", "LED_USER", "PI1", "Onboard Green LED LD1");
    p.setPinMapping(true, "%DOUT1", "RELAY_MOTOR", "PI2", "Arduino Header D8 Motor Contactor");
    p.setPinMapping(true, "%DOUT2", "RELAY_AUX", "PB14", "Arduino Header D12 Auxiliary Relay");
    p.setPinMapping(true, "%DOUT3", "ALARM_BEACON", "PI0", "Arduino Header D5 Alarm Indicator");
    for (int i = 4; i < 16; ++i) {
        p.setPinMapping(true, QString("%DOUT%1").arg(i), QString("OUT%1").arg(i), "", QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("%AIN0", "POT_INPUT", "PA0", "Arduino Header A0 (ADC3_IN0, 0-3.3V)");
    p.setAnalogPinMapping("%AIN1", "ADC_CH1", "PF10", "Arduino Header A1 (ADC3_IN8, 0-3.3V)");
    p.setAnalogPinMapping("%AIN2", "ADC_CH2", "PF9", "Arduino Header A2 (ADC3_IN7, 0-3.3V)");
    p.setAnalogPinMapping("%AIN3", "ADC_CH3", "PF8", "Arduino Header A3 (ADC3_IN6, 0-3.3V)");
    p.setAnalogPinMapping("%AIN4", "ADC_CH4", "PF7", "Arduino Header A4 (ADC3_IN5, 0-3.3V)");
    p.setAnalogPinMapping("%AIN5", "ADC_CH5", "PF6", "Arduino Header A5 (ADC3_IN4, 0-3.3V)");

    // The camera and USB use the pins of the DAC (PA4, PA5), so analog outputs have no pin on this board.
    for (int i = 0; i < 16; ++i) {
        p.setAnalogPinMapping(QString("%AOUT%1").arg(i), QString("AOUT%1").arg(i), "", QString("Analog Output %1").arg(i));
    }

    // Custom nodes
    CustomNodeDefinition lcd;
    lcd.typeId = "DISCO_LCD_BarGraph";
    lcd.displayName = "LCD Bar Graph";
    lcd.category = "DISCO Display";
    lcd.description = "Animated horizontal bar graph on 480x272 TFT LCD";
    lcd.customOpcode = LogicElements::OP_EXT_CALL;
    lcd.functionId = 1;
    lcd.color = QColor("#00838F");
    lcd.addInput("Value", DataType::Float, 0.0);
    lcd.addInput("Min", DataType::Float, 0.0);
    lcd.addInput("Max", DataType::Float, 100.0);
    lcd.addOutput("OverRange", DataType::Boolean);
    CustomPropertyDef barY;
    barY.key = "bar_y";
    barY.label = "Screen Y (px)";
    barY.type = "int";
    barY.defaultValue = 180;
    lcd.addProperty(barY);
    p.addCustomNode(lcd);

    CustomNodeDefinition buzzer;
    buzzer.typeId = "DISCO_Audio_Buzzer";
    buzzer.displayName = "Alarm Annunciator";
    buzzer.category = "DISCO Sound";
    buzzer.description = "Audible alarm tone generator via WM8994 audio codec";
    buzzer.customOpcode = LogicElements::OP_EXT_CALL;
    buzzer.functionId = 3;
    buzzer.color = QColor("#D32F2F");
    buzzer.addInput("Trigger", DataType::Boolean, false);
    buzzer.addOutput("Active", DataType::Boolean);
    p.addCustomNode(buzzer);

    return p;
}

BoardProfile BoardProfile::createDefaultRP2040()
{
    BoardProfile p("RaspberryPi-Pico-RP2040");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 16;
    lim.digitalOutputs = 16;
    lim.analogInputs = 3;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 64;
    lim.complexRegs = 64;
    lim.workspaceBytes = 4096;
    lim.maxAliases = 32;
    lim.timers = 16;
    lim.counters = 8;
    lim.configSlots = 4;
    lim.slotSizeBytes = 4096;
    lim.dspFilters = 16;
    lim.nsPerAbstractCycle = 400;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 2;
    feat.spiDevices = 2;
    p.setFeatures(feat);

    p.setPinMapping(false, "%DIN0", "BUTTON_A", "GP14", "User Button A");
    p.setPinMapping(false, "%DIN1", "BUTTON_B", "GP15", "User Button B");
    p.setPinMapping(false, "%DIN2", "SENSOR_PROX", "GP16", "Proximity Sensor Input");
    p.setPinMapping(false, "%DIN3", "ESTOP", "GP17", "Emergency Stop Contact");
    for (int i = 4; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%DIN%1").arg(i), "", QString("GP%1").arg(i), QString("Digital Input %1").arg(i));
    }

    p.setPinMapping(true, "%DOUT0", "ONBOARD_LED", "GP25", "Raspberry Pi Pico Green LED");
    p.setPinMapping(true, "%DOUT1", "RELAY_1", "GP18", "Output Relay Channel 1");
    p.setPinMapping(true, "%DOUT2", "RELAY_2", "GP19", "Output Relay Channel 2");
    p.setPinMapping(true, "%DOUT3", "STATUS_LED", "GP20", "External Red Status LED");
    for (int i = 4; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%DOUT%1").arg(i), "", QString("GP%1").arg(i + 4), QString("Digital Output %1").arg(i));
    }

    p.setAnalogPinMapping("%AIN0", "ADC0", "GP26", "ADC Channel 0 (GP26)");
    p.setAnalogPinMapping("%AIN1", "ADC1", "GP27", "ADC Channel 1 (GP27)");
    p.setAnalogPinMapping("%AIN2", "ADC2", "GP28", "ADC Channel 2 (GP28)");

    // Built-in RP2040 Custom Nodes
    CustomNodeDefinition pio;
    pio.typeId = "PIO_PulseTrain";
    pio.displayName = "PIO Pulse Train";
    pio.category = "RP2040 PIO";
    pio.description = "Programmable I/O hardware pulse train generator for stepper drives.";
    pio.color = QColor("#C2185B");
    pio.customOpcode = LogicElements::OP_EXT_CALL;
    pio.functionId = 10;
    pio.cFunction = "bsp_rp2040_pio_pulse";
    pio.cHeader = "<bsp_pio.h>";
    pio.addInput("Trigger", DataType::Boolean);
    pio.addInput("Frequency", DataType::Float, 1000.0);
    pio.addOutput("Busy", DataType::Boolean);
    p.addCustomNode(pio);

    CustomNodeDefinition temp;
    temp.typeId = "OnboardTempSensor";
    temp.displayName = "Onboard Temp Sensor";
    temp.category = "RP2040 Sensors";
    temp.description = "RP2040 internal ADC channel 4 temperature sensor.";
    temp.color = QColor("#E64A19");
    temp.customOpcode = LogicElements::OP_EXT_CALL;
    temp.functionId = 11;
    temp.cFunction = "bsp_rp2040_read_temp";
    temp.addOutput("TempC", DataType::Float);
    p.addCustomNode(temp);

    return p;
}

BoardProfile BoardProfile::createDefaultRP2350()
{
    BoardProfile p("Raspberry Pi Pico 2 W RP2350");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    // As the firmware in LogicElements-Pico2W has them (le_board_config.h, le_port_rp2350.c)
    BoardLimits lim;
    lim.digitalInputs = 4;  // GP14, GP15, GP22, GP13
    lim.digitalOutputs = 3; // GP2, GP3, GP7
    lim.analogInputs = 4;   // GP26..GP29
    lim.analogOutputs = 0;  // no DAC
    lim.boolRegs = 256;
    lim.intRegs = 128;
    lim.floats = 128;
    lim.complexRegs = 128;
    lim.workspaceBytes = 262144; // 256 kB unified RAM workspace
    lim.maxAliases = 64;
    lim.timers = 32;
    lim.counters = 16;
    lim.configSlots = 2;
    lim.slotSizeBytes = 1048576; // 1 MB flash program slot
    lim.dspFilters = 32;
    lim.nsPerAbstractCycle = 100; // Cortex-M33 at 150 MHz
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 2;
    feat.spiDevices = 2;
    p.setFeatures(feat);

    p.setPinMapping(false, "%DIN0", "BTN_A", "GP14", "Pushbutton A (Pull-up)");
    p.setPinMapping(false, "%DIN1", "BTN_B", "GP15", "Pushbutton B (Pull-up)");
    p.setPinMapping(false, "%DIN2", "SENSOR_1", "GP22", "Digital Proximity Sensor 1");
    p.setPinMapping(false, "%DIN3", "SENSOR_2", "GP13", "Digital Proximity Sensor 2");

    p.setPinMapping(true, "%DOUT0", "LED_0", "GP2", "External LED / Relay 0 (the onboard LED in firmware built with LE_PORT_CYW43_LED)");
    p.setPinMapping(true, "%DOUT1", "RELAY_1", "GP3", "External Relay Channel 1");
    p.setPinMapping(true, "%DOUT2", "RELAY_2", "GP7", "External Relay Channel 2");

    p.setAnalogPinMapping("%AIN0", "ADC0", "GP26", "Analog channel 0 (12-bit)");
    p.setAnalogPinMapping("%AIN1", "ADC1", "GP27", "Analog channel 1 (12-bit)");
    p.setAnalogPinMapping("%AIN2", "ADC2", "GP28", "Analog channel 2 (12-bit)");
    p.setAnalogPinMapping("%AIN3", "ADC3", "GP29", "Analog channel 3 (12-bit)");

    // Built-in RP2350 PIO Stepper Custom Node
    CustomNodeDefinition stepper;
    stepper.typeId = "RP2350_PIO_Stepper";
    stepper.displayName = "PIO Stepper Driver";
    stepper.category = "RP2350 Peripherals";
    stepper.description = "Deterministic PIO state machine step/dir generator";
    stepper.color = QColor("#E91E63");
    stepper.customOpcode = LogicElements::OP_EXT_CALL;
    stepper.functionId = 1;
    stepper.addInput("StepEnable", DataType::Boolean, false);
    stepper.addInput("Direction", DataType::Boolean, true);
    stepper.addOutput("StepActive", DataType::Boolean);
    CustomPropertyDef prop;
    prop.key = "step_rate_hz";
    prop.label = "Step Rate (Hz)";
    prop.type = "int";
    prop.defaultValue = 5000;
    prop.minVal = 100;
    prop.maxVal = 100000;
    stepper.addProperty(prop);
    p.addCustomNode(stepper);

    return p;
}

BoardProfile BoardProfile::createDefaultAVR()
{
    BoardProfile p("Arduino-Uno-ATmega328P");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 6;
    lim.digitalOutputs = 6;
    lim.analogInputs = 6;
    lim.boolRegs = 32;
    lim.intRegs = 16;
    lim.floats = 16;
    lim.complexRegs = 8;
    lim.workspaceBytes = 512;
    lim.maxAliases = 16;
    lim.timers = 4;
    lim.counters = 2;
    lim.configSlots = 2;
    lim.slotSizeBytes = 512;
    lim.dspFilters = 4;
    lim.nsPerAbstractCycle = 3000;
    lim.nvramTotalBytes = 1024; // Kept values: the whole 1 KB EEPROM
    lim.nvramBlockSize = 256;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = false;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 0;
    feat.spiDevices = 0;
    feat.eventRecorder = false; // no RAM to spare
    p.setFeatures(feat);

    p.setPinMapping(false, "%DIN0", "BTN_START", "D2", "Digital Pin 2");
    p.setPinMapping(false, "%DIN1", "BTN_STOP", "D3", "Digital Pin 3");
    p.setPinMapping(false, "%DIN2", "LIMIT_SW", "D4", "Digital Pin 4");
    for (int i = 3; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%DIN%1").arg(i), "", QString("D%1").arg(i + 2), QString("Digital Pin %1").arg(i + 2));
    }

    p.setPinMapping(true, "%DOUT0", "PIN13_LED", "D13", "Builtin LED (D13)");
    p.setPinMapping(true, "%DOUT1", "RELAY_OUT", "D8", "Digital Pin 8");
    for (int i = 2; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%DOUT%1").arg(i), "", QString("D%1").arg(i + 7), QString("Digital Pin %1").arg(i + 7));
    }

    p.setAnalogPinMapping("%AIN0", "A0", "PC0", "Analog In 0 (PC0)");
    p.setAnalogPinMapping("%AIN1", "A1", "PC1", "Analog In 1 (PC1)");
    p.setAnalogPinMapping("%AIN2", "A2", "PC2", "Analog In 2 (PC2)");
    p.setAnalogPinMapping("%AIN3", "A3", "PC3", "Analog In 3 (PC3)");
    p.setAnalogPinMapping("%AIN4", "A4", "PC4", "Analog In 4 (PC4)");
    p.setAnalogPinMapping("%AIN5", "A5", "PC5", "Analog In 5 (PC5)");

    // Built-in AVR Custom Nodes
    CustomNodeDefinition pwmAvr;
    pwmAvr.typeId = "HardwarePWM";
    pwmAvr.displayName = "Hardware PWM";
    pwmAvr.category = "AVR Peripherals";
    pwmAvr.description = "ATmega328P 8-bit timer hardware PWM output.";
    pwmAvr.color = QColor("#5E35B1");
    pwmAvr.customOpcode = LogicElements::OP_EXT_CALL;
    pwmAvr.functionId = 20;
    pwmAvr.cFunction = "bsp_avr_pwm_write";
    pwmAvr.addInput("Duty", DataType::Integer, 128);
    pwmAvr.addOutput("Active", DataType::Boolean);
    p.addCustomNode(pwmAvr);

    return p;
}

BoardProfile BoardProfile::createDefaultSimulator()
{
    BoardProfile p("Desktop-Simulator-HAL");
    p.setFirmwareVersion("2.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 64;
    lim.digitalOutputs = 64;
    lim.analogInputs = 16;
    lim.boolRegs = 256;
    lim.intRegs = 64;
    lim.floats = 128;
    lim.timers = 32;
    lim.counters = 16;
    lim.configSlots = 4;
    lim.slotSizeBytes = 4096;
    lim.complexRegs = 64;
    lim.workspaceBytes = 4096;
    lim.maxAliases = 32;
    lim.nsPerAbstractCycle = 50;
    lim.nvramTotalBytes = 16384; // Kept values: RAM, in sectors as le_nvram_init_ram picks them
    lim.nvramBlockSize = 1024;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.i2cDevices = 4;
    feat.spiDevices = 4;
    p.setFeatures(feat);

    for (int i = 0; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%DIN%1").arg(i), "", QString("SIM_IN%1").arg(i), QString("Simulated Input %1").arg(i));
    }
    for (int i = 0; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%DOUT%1").arg(i), "", QString("SIM_OUT%1").arg(i), QString("Simulated Output %1").arg(i));
    }
    for (int i = 0; i < lim.analogInputs; ++i) {
        p.setAnalogPinMapping(QString("%AIN%1").arg(i), "", QString("SIM_AIN%1").arg(i), QString("Simulated Analog Input %1").arg(i));
    }
    for (int i = 0; i < lim.analogOutputs; ++i) {
        p.setAnalogPinMapping(QString("%AOUT%1").arg(i), "", QString("SIM_AOUT%1").arg(i), QString("Simulated Analog Output %1").arg(i));
    }

    // Built-in Simulator Custom Nodes
    CustomNodeDefinition sig;
    sig.typeId = "SignalGenerator";
    sig.displayName = "Signal Generator";
    sig.category = "Simulator Peripherals";
    sig.description = "Virtual waveform signal generator for testing and simulation.";
    sig.color = QColor("#00897B");
    sig.customOpcode = LogicElements::OP_EXT_CALL;
    sig.functionId = 30;
    sig.cFunction = "sim_signal_gen";
    sig.addInput("Enable", DataType::Boolean);
    sig.addInput("Frequency", DataType::Float, 5.0);
    sig.addOutput("Waveform", DataType::Float);
    p.addCustomNode(sig);

    return p;
}

BoardProfile BoardProfile::createDefaultGenericRelay()
{
    BoardProfile p("Generic-Relay-32AI");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(1);

    BoardLimits lim;
    lim.digitalInputs = 32;
    lim.digitalOutputs = 32;
    lim.analogInputs = 32;
    lim.analogOutputs = 0;
    lim.boolRegs = 1024;
    lim.intRegs = 256;
    lim.floats = 1024;
    lim.complexRegs = 512;
    lim.workspaceBytes = 262144; // as in the simulator of the library
    lim.maxAliases = 128;
    lim.timers = 128;
    lim.counters = 64;
    lim.configSlots = 2;
    lim.slotSizeBytes = 65536; // the largest program that the simulator of the library runs
    lim.dspFilters = 128;
    lim.nsPerAbstractCycle = 50; // assumed: a Cortex-M7 at about 600 MHz
    lim.nvramTotalBytes = 262144; // Kept values: flash: room for retained values, the list of changes and long records
    lim.nvramBlockSize = 4096;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.fpu = true;
    feat.i2cDevices = 2;
    feat.spiDevices = 2;
    p.setFeatures(feat);

    for (int i = 0; i < lim.digitalInputs; ++i) {
        p.setPinMapping(false, QString("%DIN%1").arg(i), "", "", QString("Digital Input %1").arg(i));
    }
    for (int i = 0; i < lim.digitalOutputs; ++i) {
        p.setPinMapping(true, QString("%DOUT%1").arg(i), "", "", QString("Digital Output %1").arg(i));
    }
    for (int i = 0; i < lim.analogInputs; ++i) {
        p.setAnalogPinMapping(QString("%AIN%1").arg(i), "", "", QString("Analog Input %1 (current or voltage)").arg(i));
    }

    return p;
}

BoardProfile BoardProfile::createDefaultRPiZero()
{
    BoardProfile p("RPi_Zero_W_BareMetal");
    p.setPlatformName("Raspberry Pi Zero W (BCM2835)");
    p.setFirmwareVersion("1.0");
    p.setProtocolVersion(3);

    BoardLimits lim;
    lim.digitalInputs = 8;
    lim.digitalOutputs = 8;
    lim.analogInputs = 4;
    lim.analogOutputs = 4;
    lim.boolRegs = 128;
    lim.intRegs = 64;
    lim.floats = 128;
    lim.complexRegs = 32;
    lim.workspaceBytes = 65536;
    lim.configSlots = 4;
    lim.slotSizeBytes = 16384;
    lim.nsPerAbstractCycle = 50; // ARM1176JZF-S @ 1 GHz with VFPv2 hardware float
    lim.nvramTotalBytes = 65536; // Kept values: flash
    lim.nvramBlockSize = 4096;
    p.setLimits(lim);

    BoardFeatures feat;
    feat.protection = true;
    feat.serialBus = true;
    feat.dsp = true;
    feat.complex = true;
    feat.analog = true;
    feat.fpu = true;
    feat.i2cDevices = 1;
    feat.spiDevices = 2;
    p.setFeatures(feat);

    // Digital Inputs
    p.setPinMapping("%DIN0", "DIN_0", "P_IN0", "GPIO 17 (Header Pin 11)");
    p.setPinMapping("%DIN1", "DIN_1", "P_IN1", "GPIO 27 (Header Pin 13)");
    p.setPinMapping("%DIN2", "DIN_2", "P_IN2", "GPIO 22 (Header Pin 15)");
    p.setPinMapping("%DIN3", "DIN_3", "P_IN3", "GPIO 23 (Header Pin 16)");
    p.setPinMapping("%DIN4", "DIN_4", "P_IN4", "GPIO 24 (Header Pin 18)");
    p.setPinMapping("%DIN5", "DIN_5", "P_IN5", "GPIO 25 (Header Pin 22)");
    p.setPinMapping("%DIN6", "DIN_6", "P_IN6", "GPIO 5 (Header Pin 29)");
    p.setPinMapping("%DIN7", "DIN_7", "P_IN7", "GPIO 6 (Header Pin 31)");

    // Digital Outputs
    p.setPinMapping("%DOUT0", "ACT_LED", "P_OUT0", "Onboard Green ACT LED (GPIO 47) + GPIO 18 (Pin 12)");
    p.setPinMapping("%DOUT1", "DOUT_1", "P_OUT1", "GPIO 12 (Header Pin 32)");
    p.setPinMapping("%DOUT2", "DOUT_2", "P_OUT2", "GPIO 13 (Header Pin 33)");
    p.setPinMapping("%DOUT3", "DOUT_3", "P_OUT3", "GPIO 16 (Header Pin 36)");
    p.setPinMapping("%DOUT4", "DOUT_4", "P_OUT4", "GPIO 19 (Header Pin 35)");
    p.setPinMapping("%DOUT5", "DOUT_5", "P_OUT5", "GPIO 20 (Header Pin 38)");
    p.setPinMapping("%DOUT6", "DOUT_6", "P_OUT6", "GPIO 21 (Header Pin 40)");
    p.setPinMapping("%DOUT7", "DOUT_7", "P_OUT7", "GPIO 26 (Header Pin 37)");

    // Analog Inputs
    p.setAnalogPinMapping("%AIN0", "ADC0", "P_AIN0", "Virtual / SPI ADC Channel 0");
    p.setAnalogPinMapping("%AIN1", "ADC1", "P_AIN1", "Virtual / SPI ADC Channel 1");
    p.setAnalogPinMapping("%AIN2", "ADC2", "P_AIN2", "Virtual / SPI ADC Channel 2");
    p.setAnalogPinMapping("%AIN3", "ADC3", "P_AIN3", "Virtual / SPI ADC Channel 3");

    // Custom Nodes
    CustomNodeDefinition sqrtNode;
    sqrtNode.typeId = "BCM2835_VFP_Sqrt";
    sqrtNode.displayName = "VFPv2 HW Sqrt";
    sqrtNode.category = "BCM2835 Hardware";
    sqrtNode.description = "ARM1176JZF-S VFPv2 hardware square root (VSQRT.F32)";
    sqrtNode.functionId = 1;
    sqrtNode.addInput("In", DataType::Float, 0.0);
    sqrtNode.addOutput("Out", DataType::Float);
    p.addCustomNode(sqrtNode);

    return p;
}
