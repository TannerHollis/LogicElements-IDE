// The connection to a board: the protocol, uploading, and controlling the outputs
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../boards/BoardPanel.h"
#include "../boards/BoardProfile.h"
#include "../comms/BoardComms.h"
#include "../compiler/CircuitCompiler.h"
#include "../controllers/CompilationController.h"
#include "../controllers/ExportController.h"
#include "../controllers/HardwareController.h"
#include "../controllers/ProjectManager.h"
#include "../dialogs/BoardWindow.h"
#include "../elements/LogicNodes.h"
#include "../models/NodeGraph.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeConnection.h"
#include "../nodes/NodeFactory.h"
#include "../nodes/NodePin.h"
#include "../panels/PropertiesPanel.h"
#include "../utils/FormatBytes.h"
#include "../controllers/ToolBarManager.h"
#include "SimulatedBoard.h"
#include "TestSupport.h"
#include "le_binary.h"
#include "le_loader.h"
#include "../controllers/BoardController.h"
#include "../panels/ConsolePanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>
#include <QtGui/QCloseEvent>
#include <QtCore/QTimer>
#include <QtCore/QByteArray>
#include <QtCore/QStringList>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <functional>

namespace LogicElements {

/** Communications Protocol & CRC16 Framing */
TEST(CommsFraming)
{
    BoardComms comms;
    QByteArray payload;
    payload.append("HELLO_LE");

    quint8 seq = 42;
    QByteArray packet = comms.buildPacket(LE_CMD_GET_CAPS, seq, payload);

    // [0xAA] [CMD] [SEQ] [LEN_L] [LEN_H] [PAYLOAD: 8] [CRC_L] [CRC_H] = 1 + 1 + 1 + 2 + 8 + 2 = 15 bytes
    TEST_ASSERT(packet.size() == 15, "Framed packet size is 15 bytes");
    TEST_ASSERT(static_cast<quint8>(packet.at(0)) == LE_COMMS_SYNC_BYTE, "Frame sync byte is 0xAA");
    TEST_ASSERT(static_cast<quint8>(packet.at(1)) == LE_CMD_GET_CAPS, "Packet command byte is 0x02");
    TEST_ASSERT(static_cast<quint8>(packet.at(2)) == seq, "Packet sequence byte is 42");

    quint16 len = static_cast<quint8>(packet.at(3)) | (static_cast<quint8>(packet.at(4)) << 8);
    TEST_ASSERT(len == 8, "Packet payload length field is 8");

    // Verify CRC16 computation
    quint16 computedCrc = comms.computeCrc16(
        reinterpret_cast<const quint8*>(packet.constData() + 1),
        packet.size() - 3 // excluding sync and 2 CRC bytes
    );
    quint16 frameCrc = static_cast<quint8>(packet.at(13)) | (static_cast<quint8>(packet.at(14)) << 8);
    TEST_ASSERT(computedCrc == frameCrc, "Frame CRC16 matches CCITT computed checksum");
}

/** Hardware Pulse Protocol & Framing */
TEST(PulseProtocolPacketFraming)
{
    // 1. Packet framing for LE_CMD_PULSE (0x41)
    {
        quint16 addr = LE_ADDR_MAKE_DOUT(3); // 0x1003
        quint32 durationMs = 2500;
        quint8 seq = 17;

        QByteArray payload(6, 0);
        payload[0] = static_cast<char>(addr & 0xFF);
        payload[1] = static_cast<char>((addr >> 8) & 0xFF);
        payload[2] = static_cast<char>(durationMs & 0xFF);
        payload[3] = static_cast<char>((durationMs >> 8) & 0xFF);
        payload[4] = static_cast<char>((durationMs >> 16) & 0xFF);
        payload[5] = static_cast<char>((durationMs >> 24) & 0xFF);

        QByteArray packet = BoardComms::buildPacket(LE_CMD_PULSE, seq, payload);
        // Header (5) + Payload (6) + CRC (2) = 13 bytes
        TEST_ASSERT(packet.size() == 13, QString("Pulse packet size is 13 bytes (got %1)").arg(packet.size()));
        TEST_ASSERT(static_cast<quint8>(packet.at(0)) == LE_COMMS_SYNC_BYTE, "Sync byte is 0xAA");
        TEST_ASSERT(static_cast<quint8>(packet.at(1)) == LE_CMD_PULSE, "Command byte is LE_CMD_PULSE (0x41)");
        TEST_ASSERT(static_cast<quint8>(packet.at(2)) == seq, "Sequence byte is 17");

        quint16 len = static_cast<quint8>(packet.at(3)) | (static_cast<quint8>(packet.at(4)) << 8);
        TEST_ASSERT(len == 6, "Payload length field is 6");

        // Verify address inside payload
        quint16 decAddr = static_cast<quint8>(packet.at(5)) | (static_cast<quint8>(packet.at(6)) << 8);
        TEST_ASSERT(decAddr == addr, "Decoded target address in payload matches 0x1003");

        // Verify duration inside payload
        quint32 decDur = static_cast<quint8>(packet.at(7))
                       | (static_cast<quint8>(packet.at(8)) << 8)
                       | (static_cast<quint8>(packet.at(9)) << 16)
                       | (static_cast<quint8>(packet.at(10)) << 24);
        TEST_ASSERT(decDur == durationMs, "Decoded pulse duration matches 2500 ms");

        // Check CRC
        quint16 computedCrc = BoardComms::computeCrc16(
            reinterpret_cast<const quint8*>(packet.constData() + 1),
            packet.size() - 3
        );
        quint16 frameCrc = static_cast<quint8>(packet.at(11)) | (static_cast<quint8>(packet.at(12)) << 8);
        TEST_ASSERT(computedCrc == frameCrc, "Frame CRC16 matches CCITT checksum");
    }

    // 2. PropertiesPanel pulse signal emission
    {
        PropertiesPanel panel;
        QString receivedTarget;
        float receivedSecs = 0.0f;

        QObject::connect(&panel, &PropertiesPanel::pulseRequested,
                         [&](const QString& target, float secs) {
            receivedTarget = target;
            receivedSecs = secs;
        });

        // Test DOUT node with alias
        DigitalOutputNode dout;
        dout.setAddress("%DOUT2");
        dout.setAlias("PUMP_A");
        panel.setNode(&dout);

        // Find the pulse button in properties table
        QPushButton* pulseBtn = nullptr;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QWidget* w = panel.propertiesTable()->cellWidget(r, 1);
            if (auto* btn = qobject_cast<QPushButton*>(w)) {
                if (btn->text().contains("Pulse")) {
                    pulseBtn = btn;
                    break;
                }
            }
        }
        TEST_ASSERT(pulseBtn != nullptr, "PropertiesPanel created Pulse button for DigitalOutputNode");
        if (pulseBtn) {
            pulseBtn->click();
            TEST_ASSERT(receivedTarget == "%DOUT2", QString("The pulse goes to the output itself, whose name the board may not know (got '%1')").arg(receivedTarget));
            TEST_ASSERT(std::abs(receivedSecs - 1.0f) < 0.01f, "Emitted pulse duration is 1.0s");
        }

        // Test BoolRegister node: properties panel only shows Alias, SER and Event Recording (no Pulse button)
        BoolRegisterNode breg;
        breg.setNodeId("B_COOL");
        breg.setAlias("FAN_ON");
        panel.setNode(&breg);

        pulseBtn = nullptr;
        for (int r = 0; r < panel.propertiesTable()->rowCount(); ++r) {
            QWidget* w = panel.propertiesTable()->cellWidget(r, 1);
            if (auto* btn = qobject_cast<QPushButton*>(w)) {
                if (btn->text().contains("Pulse")) {
                    pulseBtn = btn;
                    break;
                }
            }
        }
        TEST_ASSERT(pulseBtn == nullptr, "PropertiesPanel suppresses Pulse button for Register nodes (only Alias, SER, and Event Rec shown)");
    }
}

TEST(UnifiedRamWorkspaceAndBitPackedTelemetry)
{
    // 1. The memory for the registers, from the header of a program
    {
        const auto arena = [](quint16 din, quint16 dout, quint16 bools, quint16 floats, quint16 ints, quint16 complex, quint16 ain, quint16 aout) {
            le_header_t header{};
            header.digital_in_count = din;
            header.digital_out_count = dout;
            header.bool_reg_count = bools;
            header.float_reg_count = floats;
            header.int_reg_count = ints;
            header.complex_reg_count = complex;
            header.analog_in_count = ain;
            header.analog_out_count = aout;
            return static_cast<size_t>(le_process_image_regs_len(&header));
        };
        // Zero registers -> 0 bytes
        size_t zeroBytes = arena(0, 0, 0, 0, 0, 0, 0, 0);
        TEST_ASSERT(zeroBytes == 0, "Zero registers allocate 0 bytes in RAM arena");

        // Small logic circuit: 2 DIN, 2 DOUT, 2 BOOL
        // (2 + 2 + 2 + 7) / 8 = 1 byte -> aligned up to 4 bytes = 4 bytes
        size_t smallBytes = arena(2, 2, 2, 0, 0, 0, 0, 0);
        TEST_ASSERT(smallBytes == 4, QString("2 DIN, 2 DOUT, 2 BOOL arena is 4 bytes (got %1)").arg(smallBytes));

        // Mixed registers: 16 DIN, 16 DOUT, 128 BOOL, 64 FLOAT, 32 INT, 16 CMPLX, 8 AIN
        // bits_bytes = (16 + 16 + 128 + 7) / 8 = 20
        // floats_off = (20 + 3) & ~3 = 20
        // ints_off = (20 + 64*4 + 3) & ~3 = 276
        // cmplx_off = (276 + 32*4 + 3) & ~3 = 404
        // ain_off = (404 + 16*8 + 3) & ~3 = 532
        // arena_len = 532 + 8*8 = 596
        size_t mixedBytes = arena(16, 16, 128, 64, 32, 16, 8, 0);
        TEST_ASSERT(mixedBytes == 596, QString("Mixed register arena matches 596 bytes (got %1)").arg(mixedBytes));
    }

    // 2. le_header_t layout, 44-byte size, version 12, and instruction alignment
    {
        TEST_ASSERT(sizeof(le_header_t) == 44, QString("sizeof(le_header_t) is exactly 44 bytes (got %1)").arg(sizeof(le_header_t)));
        TEST_ASSERT(sizeof(le_instruction_t) == 8, QString("sizeof(le_instruction_t) is exactly 8 bytes (got %1)").arg(sizeof(le_instruction_t)));
        TEST_ASSERT((sizeof(le_header_t) % 4) == 0, "le_header_t length is 4-byte aligned for instructions");

        TEST_ASSERT(offsetof(le_header_t, magic) == 0, "le_header_t magic offset is 0");
        TEST_ASSERT(offsetof(le_header_t, version) == 4, "le_header_t version offset is 4");
        TEST_ASSERT(offsetof(le_header_t, flags) == 6, "le_header_t flags offset is 6");
        TEST_ASSERT(offsetof(le_header_t, instruction_count) == 8, "le_header_t instruction_count offset is 8");
        TEST_ASSERT(offsetof(le_header_t, digital_in_count) == 10, "le_header_t digital_in_count offset is 10");
        TEST_ASSERT(offsetof(le_header_t, digital_out_count) == 12, "le_header_t digital_out_count offset is 12");
        TEST_ASSERT(offsetof(le_header_t, bool_reg_count) == 14, "le_header_t bool_reg_count offset is 14");
        TEST_ASSERT(offsetof(le_header_t, float_reg_count) == 16, "le_header_t float_reg_count offset is 16");
        TEST_ASSERT(offsetof(le_header_t, complex_reg_count) == 18, "le_header_t complex_reg_count offset is 18");
        TEST_ASSERT(offsetof(le_header_t, int_reg_count) == 20, "le_header_t int_reg_count offset is 20");
        TEST_ASSERT(offsetof(le_header_t, analog_in_count) == 22, "le_header_t analog_in_count offset is 22");
        TEST_ASSERT(offsetof(le_header_t, analog_out_count) == 24, "le_header_t analog_out_count offset is 24");
        TEST_ASSERT(offsetof(le_header_t, block_count) == 26, "le_header_t block_count offset is 26");
        TEST_ASSERT(offsetof(le_header_t, state_desc_count) == 28, "le_header_t state_desc_count offset is 28");
        TEST_ASSERT(offsetof(le_header_t, state_img_len) == 30, "le_header_t state_img_len offset is 30");
        TEST_ASSERT(offsetof(le_header_t, alias_count) == 34, "le_header_t alias_count offset is 34");
        TEST_ASSERT(offsetof(le_header_t, timing_count) == 36, "le_header_t timing_count offset is 36");
        TEST_ASSERT(offsetof(le_header_t, reserved) == 38, "le_header_t reserved offset is 38");
        TEST_ASSERT(offsetof(le_header_t, crc32) == 40, "le_header_t crc32 offset is 40");
    }

    // 3. Board Profiles unified RAM limits and capability flags
    {
        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        TEST_ASSERT(nucleo.workspaceBytes() == 2048, QString("STM32 workspaceBytes is 2048 (got %1)").arg(nucleo.workspaceBytes()));
        TEST_ASSERT(nucleo.supportsComplex() == true, "STM32 supports complex registers");
        TEST_ASSERT(nucleo.supportsAnalog() == true, "STM32 supports analog inputs");

        BoardProfile rp2040 = BoardProfile::builtinProfiles()["RP2040-Pico"];
        TEST_ASSERT(rp2040.workspaceBytes() == 4096, QString("RP2040 workspaceBytes is 4096 (got %1)").arg(rp2040.workspaceBytes()));
        TEST_ASSERT(rp2040.supportsComplex() == true, "RP2040 supports complex registers");
        TEST_ASSERT(rp2040.supportsAnalog() == true, "RP2040 supports analog inputs");

        // le_caps_payload_t conversion
        le_caps_payload_t caps = {};
        caps.protocol_version = 1;
        caps.firmware_major = 2;
        caps.firmware_minor = 0;
        qstrncpy(caps.platform_name, "STM32F4-Custom", sizeof(caps.platform_name));
        caps.max_digital_in = 10;
        caps.max_digital_out = 10;
        caps.max_analog_in = 4;
        caps.max_bool_regs = 64;
        caps.max_floats = 32;
        caps.workspace_bytes = 1024;
        caps.config_slots = 2;
        caps.slot_size_bytes = 1024;
        caps.feature_flags = LE_CAP_COMPLEX | LE_CAP_ANALOG;

        BoardProfile capProf = BoardProfile::fromCapsPayload(caps);
        TEST_ASSERT(capProf.name() == "STM32F4-Custom", "le_caps_payload_t parsed platform_name");
        TEST_ASSERT(capProf.workspaceBytes() == 1024, "le_caps_payload_t parsed workspace_bytes=1024");
        TEST_ASSERT(capProf.limits().complexRegs == 32, "le_caps_payload_t parsed complexRegs=32 when flag set");
        TEST_ASSERT(capProf.limits().analogInputs == 4, "le_caps_payload_t parsed analogInputs=4");
        TEST_ASSERT(capProf.supportsComplex() == true, "le_caps_payload_t parsed LE_CAP_COMPLEX flag");
        TEST_ASSERT(capProf.supportsAnalog() == true, "le_caps_payload_t parsed LE_CAP_ANALOG flag");
    }

    // 4. CircuitCompiler RAM workspace budgeting in CompileResult
    {
        NodeGraph graph("TestGraphRAM");
        DigitalInputNode* din1 = new DigitalInputNode(); din1->setAddress("%DIN0");
        DigitalInputNode* din2 = new DigitalInputNode(); din2->setAddress("%DIN1");
        NodeBase* andGate = specNode("AND");
        DigitalOutputNode* dout1 = new DigitalOutputNode(); dout1->setAddress("%DOUT0");

        graph.addNode(din1);
        graph.addNode(din2);
        graph.addNode(andGate);
        graph.addNode(dout1);

        NodePin* din1Pin = din1->getPinByName("Out", PinType::Output);
        NodePin* din2Pin = din2->getPinByName("Out", PinType::Output);
        NodePin* andInA = andGate->getPinByName("A", PinType::Input);
        NodePin* andInB = andGate->getPinByName("B", PinType::Input);
        NodePin* andOut = andGate->getPinByName("Out", PinType::Output);
        NodePin* doutPin = dout1->getPinByName("In", PinType::Input);

        NodeConnection* c1 = new NodeConnection(din1Pin, andInA);
        NodeConnection* c2 = new NodeConnection(din2Pin, andInB);
        NodeConnection* c3 = new NodeConnection(andOut, doutPin);
        graph.addConnection(c1);
        graph.addConnection(c2);
        graph.addConnection(c3);

        BoardProfile nucleo = BoardProfile::builtinProfiles()["STM32F401RE-Nucleo"];
        CircuitCompiler compiler;
        CompileResult res = compiler.compile(&graph, nucleo, 0);

        TEST_ASSERT(res.success == true, "Compilation succeeded");
        // The runtime reserves room for all pins of the board, not only for those that the circuit uses
        le_header_t header{};
        TEST_ASSERT(le_loader_validate(reinterpret_cast<const uint8_t*>(res.binaryData.constData()), static_cast<size_t>(res.binaryData.size()), &header) == LE_OK, "The compiled program is valid");
        QByteArray memory(nucleo.workspaceBytes() + 8, 0);
        uint8_t* arena = reinterpret_cast<uint8_t*>((reinterpret_cast<quintptr>(memory.data()) + 7) & ~quintptr(7));
        le_process_image_t image{};
        uint32_t taken = 0;
        TEST_ASSERT(le_process_image_bind(&image, arena, static_cast<uint32_t>(nucleo.workspaceBytes()), &header, &taken) == LE_OK, "The registers fit on the board");
        TEST_ASSERT(res.memory.registers == static_cast<int>(taken), QString("The register memory is what the runtime takes, %1 bytes (got %2)").arg(taken).arg(res.memory.registers));
        TEST_ASSERT(res.memory.total() == res.memory.registers + res.memory.states,
                    "Total RAM workspace is sum of register arena and state image bytes");
        TEST_ASSERT(res.memory.total() <= nucleo.workspaceBytes(),
                    "Total RAM workspace is well within STM32 2048-byte limit");

        // A program for a board that is larger than the limits of the library in this program
        BoardProfile large = nucleo;
        BoardLimits limits = large.limits();
        limits.digitalInputs = 100;
        limits.workspaceBytes = 32768;
        large.setLimits(limits);
        NodeBase* timer = specNode("TON");
        graph.addNode(timer);
        graph.addConnection(new NodeConnection(din1Pin, timer->getPinByName("IN", PinType::Input)));
        DigitalOutputNode* dout2 = new DigitalOutputNode(); dout2->setAddress("%DOUT1");
        graph.addNode(dout2);
        graph.addConnection(new NodeConnection(timer->getPinByName("Q", PinType::Output), dout2->getPinByName("In", PinType::Input)));
        const CompileResult onLarge = compiler.compile(&graph, large, 0);
        TEST_ASSERT(onLarge.success, "A circuit with a timer compiles for a large board: " + onLarge.errorMessage);
        TEST_ASSERT(le_loader_validate(reinterpret_cast<const uint8_t*>(onLarge.binaryData.constData()), static_cast<size_t>(onLarge.binaryData.size()), &header) == LE_ERR_CAPACITY,
                    "The library in this program couldn't run it");
        TEST_ASSERT(onLarge.memory.registers >= 100 / 8 && onLarge.memory.states > 0,
                    QString("But its memory counts, the timer included (%1 + %2 bytes)").arg(onLarge.memory.registers).arg(onLarge.memory.states));

        QTemporaryDir folder;
        QFile file(folder.filePath("large.lebin"));
        TEST_ASSERT(file.open(QIODevice::WriteOnly) && file.write(onLarge.binaryData) == onLarge.binaryData.size(), "The program is saved");
        file.close();
        ExportController files;
        TEST_ASSERT(files.importBinaryProgram(file.fileName()) == onLarge.binaryData, "Such a program opens from a file");
    }

    // 5. Dynamic Bit-Packed Telemetry in BoardComms (LE_CMD_IMAGE_DATA)
    {
        BoardComms comms;
        comms.setActiveChannelCounts(6, 6, 20); // 6 DIN, 6 DOUT, 20 BOOL -> 32 total bits (4 bytes)

        TEST_ASSERT(comms.activeDinCount() == 6, "Active DIN count set to 6");
        TEST_ASSERT(comms.activeDoutCount() == 6, "Active DOUT count set to 6");
        TEST_ASSERT(comms.activeBoolCount() == 20, "Active BOOL count set to 20");

        QByteArray receivedDin;
        QByteArray receivedDout;
        QByteArray receivedBool;

        QObject::connect(&comms, &BoardComms::processImageUpdated,
                         [&](const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs) {
            receivedDin = din;
            receivedDout = dout;
            receivedBool = boolRegs;
        });

        // Contiguous bitstream layout:
        // Byte 0:
        //   Bits 0..5 (DIN 0..5): DIN[0]=1, DIN[1]=0, DIN[2]=1, DIN[3]=0, DIN[4]=0, DIN[5]=1 -> 0x25
        //   Bits 6..7 (DOUT 0..1): DOUT[0]=1, DOUT[1]=0 -> 0x40
        //   Byte 0 = 0x65
        // Byte 1:
        //   Bits 0..3 (DOUT 2..5): DOUT[2]=1, DOUT[3]=0, DOUT[4]=0, DOUT[5]=1 -> 0x09
        //   Bits 4..7 (BOOL 0..3): BOOL[0]=1, BOOL[1]=0, BOOL[2]=1, BOOL[3]=0 -> 0x50
        //   Byte 1 = 0x59
        // Byte 2:
        //   Bits 0..7 (BOOL 4..11): BOOL[4]=1, BOOL[11]=1, others=0 -> 0x81
        //   Byte 2 = 0x81
        // Byte 3:
        //   Bits 0..7 (BOOL 12..19): BOOL[19]=1, others=0 -> 0x80
        //   Byte 3 = 0x80
        QByteArray telemetryPayload(4, 0);
        telemetryPayload[0] = static_cast<char>(0x65);
        telemetryPayload[1] = static_cast<char>(0x59);
        telemetryPayload[2] = static_cast<char>(0x81);
        telemetryPayload[3] = static_cast<char>(0x80);

        QByteArray packet = BoardComms::buildPacket(LE_CMD_IMAGE_DATA, 1, telemetryPayload);
        comms.processIncomingBytes(packet);

        auto checkBit = [](const QByteArray& ba, int idx) -> bool {
            if ((idx >> 3) >= ba.size()) return false;
            return (static_cast<quint8>(ba.at(idx >> 3)) & (1U << (idx & 7))) != 0;
        };

        TEST_ASSERT(receivedDin.size() == 1, QString("Unpacked DIN size is 1 byte (got %1)").arg(receivedDin.size()));
        TEST_ASSERT(receivedDout.size() == 1, QString("Unpacked DOUT size is 1 byte (got %1)").arg(receivedDout.size()));
        TEST_ASSERT(receivedBool.size() == 3, QString("Unpacked BOOL size is 3 bytes (got %1)").arg(receivedBool.size()));

        // Check DIN channels
        TEST_ASSERT(checkBit(receivedDin, 0) == true, "DIN[0] is true");
        TEST_ASSERT(checkBit(receivedDin, 1) == false, "DIN[1] is false");
        TEST_ASSERT(checkBit(receivedDin, 2) == true, "DIN[2] is true");
        TEST_ASSERT(checkBit(receivedDin, 3) == false, "DIN[3] is false");
        TEST_ASSERT(checkBit(receivedDin, 4) == false, "DIN[4] is false");
        TEST_ASSERT(checkBit(receivedDin, 5) == true, "DIN[5] is true");

        // Check DOUT channels across byte boundary
        TEST_ASSERT(checkBit(receivedDout, 0) == true, "DOUT[0] is true");
        TEST_ASSERT(checkBit(receivedDout, 1) == false, "DOUT[1] is false");
        TEST_ASSERT(checkBit(receivedDout, 2) == true, "DOUT[2] is true");
        TEST_ASSERT(checkBit(receivedDout, 3) == false, "DOUT[3] is false");
        TEST_ASSERT(checkBit(receivedDout, 4) == false, "DOUT[4] is false");
        TEST_ASSERT(checkBit(receivedDout, 5) == true, "DOUT[5] is true");

        // Check BOOL registers across byte boundaries
        TEST_ASSERT(checkBit(receivedBool, 0) == true, "BOOL[0] is true");
        TEST_ASSERT(checkBit(receivedBool, 1) == false, "BOOL[1] is false");
        TEST_ASSERT(checkBit(receivedBool, 2) == true, "BOOL[2] is true");
        TEST_ASSERT(checkBit(receivedBool, 3) == false, "BOOL[3] is false");
        TEST_ASSERT(checkBit(receivedBool, 4) == true, "BOOL[4] is true");
        TEST_ASSERT(checkBit(receivedBool, 11) == true, "BOOL[11] is true");
        TEST_ASSERT(checkBit(receivedBool, 19) == true, "BOOL[19] is true");
    }
}

/** The bits of the board show on the wires of its pins and registers, under current and older names */
TEST(LiveValuesOnTheSheet)
{
    LogicElementsIDE window;
    window.projectManager()->newProject();
    auto* input = new DigitalInputNode;
    auto* output = new DigitalOutputNode;
    auto* flag = new BoolRegisterNode;
    auto* oldFlag = new BoolRegisterNode;
    input->setAddress("%DIN9");
    output->setAddress("%DOUT1");
    flag->setAddress("%B3");
    oldFlag->setProperty("address", "%M4"); // as in an older project
    for (NodeBase* node : {static_cast<NodeBase*>(input), static_cast<NodeBase*>(output), static_cast<NodeBase*>(flag), static_cast<NodeBase*>(oldFlag)})
        window.currentScene()->addNode(node);
    const auto shown = [&] {
        return QString("%1%2%3%4").arg(input->getPinByName("Out", PinType::Output)->isSignalActive()).arg(output->getPinByName("In", PinType::Input)->isSignalActive())
            .arg(flag->getPinByName("Out", PinType::Output)->isSignalActive()).arg(oldFlag->getPinByName("Out", PinType::Output)->isSignalActive());
    };
    const auto bits = [](int first, int second = 0) { return QByteArray(1, char(first)) + QByteArray(1, char(second)); };

    emit window.comms()->processImageUpdated(bits(0, 1 << 1), bits(1 << 1), bits(1 << 3));
    TEST_ASSERT(shown() == "1110", "Input 9, output 1 and register 3 are on: " + shown());
    emit window.comms()->processImageUpdated(bits(0xff), bits(0xfd), bits(1 << 4));
    TEST_ASSERT(shown() == "0001", "Only register 4 is on: " + shown());
    emit window.comms()->processImageUpdated({}, {}, {});
    TEST_ASSERT(shown() == "0001", "A shorter image changes nothing: " + shown());
}

/** BoardComms Safe Exit & Destruction Resiliency */
TEST(CommsSafeExitAndShutdown)
{
    // 1. BoardComms isolated destruction with active monitoring and signals
    int signalsEmitted = 0;
    {
        BoardComms* comms = new BoardComms();
        QObject::connect(comms, &BoardComms::disconnected, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::processImageUpdated, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::commsError, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::timingReportReceived, [&]() { signalsEmitted++; });
        QObject::connect(comms, &BoardComms::capsReceived, [&]() { signalsEmitted++; });

        comms->setLiveMonitoringEnabled(true, 20);
        TEST_ASSERT(comms->isLiveMonitoringEnabled(), "BoardComms monitoring is active before destruction");
        TEST_ASSERT(comms->serialPort() != nullptr, "BoardComms internal serial port exists");

        // Delete comms object while monitoring is running
        delete comms;
        comms = nullptr;

        TEST_ASSERT(signalsEmitted == 0, "No comms signals emitted during BoardComms destruction (signals safely blocked)");
    }

    // 2. disconnectFromPort resets monitoring safely
    {
        BoardComms comms;
        comms.setLiveMonitoringEnabled(true, 50);
        TEST_ASSERT(comms.isLiveMonitoringEnabled(), "Monitoring active before disconnectFromPort");

        comms.disconnectFromPort();
        TEST_ASSERT(!comms.isLiveMonitoringEnabled(), "Monitoring stopped after disconnectFromPort");
    }

    // 3. LogicElementsIDE window lifecycle: shutdown while comms is active
    {
        LogicElementsIDE* mainWindow = new LogicElementsIDE();
        TEST_ASSERT(mainWindow->comms() != nullptr, "LogicElementsIDE initializes comms subsystem");
        TEST_ASSERT(mainWindow->boardPanel() != nullptr, "LogicElementsIDE initializes BoardPanel");

        // Enable comms live monitoring
        mainWindow->comms()->setLiveMonitoringEnabled(true, 25);
        TEST_ASSERT(mainWindow->comms()->isLiveMonitoringEnabled(), "Comms monitoring enabled on main window");

        // Simulate QCloseEvent being dispatched to the window
        QCloseEvent closeEv;
        QApplication::sendEvent(mainWindow, &closeEv);

        // Verification after closeEvent: comms monitoring must be stopped
        TEST_ASSERT(!mainWindow->comms()->isLiveMonitoringEnabled(), "Comms monitoring cleanly stopped on closeEvent");

        // Simulate application exit and deletion of mainWindow
        delete mainWindow;
        mainWindow = nullptr;
        TEST_ASSERT(mainWindow == nullptr, "LogicElementsIDE destroyed cleanly without crash on exit");
    }

    // 4. Defensive verification: signal delivery to UI widgets and subsequent destruction
    {
        LogicElementsIDE* mainWindow = new LogicElementsIDE();
        TEST_ASSERT(mainWindow->comms() != nullptr, "LogicElementsIDE comms valid");

        // Verify comms error signal handling
        emit mainWindow->comms()->commsError("Test simulated comms port error");
        TEST_ASSERT(mainWindow->consolePanel() != nullptr, "Console panel still valid after error handler");

        // Verify comms disconnected signal handling
        emit mainWindow->comms()->disconnected();

        // Verify capabilities received
        BoardProfile testProfile = BoardProfile::createDefaultSTM32();
        emit mainWindow->comms()->capsReceived(testProfile);

        // Verify upload progress and completion signals
        emit mainWindow->comms()->uploadProgress(50, "Uploading chunk...");
        emit mainWindow->comms()->uploadFinished(false, "Simulated upload cancel");

        // Clean destruction
        delete mainWindow;
        TEST_ASSERT(true, "LogicElementsIDE safely handled comms signals and destructed without error");
    }
}

/** Canonical Host Comms Delegation & Program Upload Decoupling */
TEST(HostCommsMigrationAndCliDecoupling)
{
    // 1. Verification of findCliExecutable
    logMessage("  Checking BoardComms::availablePorts()...");
    QStringList ports = BoardComms::availablePorts();
    logMessage(QString("  BoardComms::availablePorts() returned %1 ports: %2").arg(ports.size()).arg(ports.join(", ")));

    QString cliPath = BoardComms::findCliExecutable();
    TEST_ASSERT(!cliPath.isEmpty(), "BoardComms::findCliExecutable located " + BoardComms::cliName());
    TEST_ASSERT(QFile::exists(cliPath), QString("CLI executable exists on disk at %1").arg(cliPath));

    // 2. Direct CRC16 delegation to canonical le_host_crc16
    const quint8 testData[] = { 0x10, 0x01, 0x00, 0x04, 0x80, 0x00, 0x00, 0x00 };
    quint16 uiCrc = BoardComms::computeCrc16(testData, sizeof(testData));
    uint16_t canonicalCrc = le_host_crc16(0xFFFF, testData, sizeof(testData));
    TEST_ASSERT(uiCrc == canonicalCrc, QString("BoardComms::computeCrc16 matches canonical le_host_crc16 (0x%1 == 0x%2)")
                                           .arg(uiCrc, 4, 16, QChar('0'))
                                           .arg(canonicalCrc, 4, 16, QChar('0')));

    // Incremental byte update check
    quint16 runningUiCrc = 0xFFFF;
    for (size_t i = 0; i < sizeof(testData); ++i) {
        runningUiCrc = BoardComms::crc16Update(runningUiCrc, testData[i]);
    }
    TEST_ASSERT(runningUiCrc == canonicalCrc, "BoardComms::crc16Update byte-by-byte matches canonical le_host_crc16");

    // 3. Binary packet framing with canonical constants and CRC
    QByteArray payload = "LE_TEST_PAYLOAD";
    QByteArray packet = BoardComms::buildPacket(LE_CMD_PING, 7, payload);
    TEST_ASSERT(packet.size() == 5 + payload.size() + 2, "buildPacket correctly sized with header, payload, and CRC");
    TEST_ASSERT(static_cast<quint8>(packet.at(0)) == LE_COMMS_SYNC_BYTE, "Packet starts with LE_COMMS_SYNC_BYTE (0xAA)");
    TEST_ASSERT(static_cast<quint8>(packet.at(1)) == LE_CMD_PING, "Packet command byte is LE_CMD_PING (0x01)");
    TEST_ASSERT(static_cast<quint8>(packet.at(2)) == 7, "Packet sequence byte is 7");
    quint16 lenField = static_cast<quint8>(packet.at(3)) | (static_cast<quint8>(packet.at(4)) << 8);
    TEST_ASSERT(lenField == payload.size(), "Packet length field matches payload length");

    quint16 packetCrc = static_cast<quint8>(packet.at(packet.size() - 2)) | (static_cast<quint8>(packet.at(packet.size() - 1)) << 8);
    uint16_t expectedCrc = le_host_crc16(0xFFFF, reinterpret_cast<const uint8_t*>(packet.constData() + 1), packet.size() - 3);
    TEST_ASSERT(packetCrc == expectedCrc, "Packet trailing CRC matches le_host_crc16 calculation");

    // 4. Decoupled Upload error handling and signal dispatching
    {
        BoardComms comms;
        bool uploadFinishedEmitted = false;
        bool uploadSuccess = true;
        QString uploadMsg;

        QObject::connect(&comms, &BoardComms::uploadFinished, [&](bool success, const QString& msg) {
            uploadFinishedEmitted = true;
            uploadSuccess = success;
            uploadMsg = msg;
        });

        // 4a. Upload empty binary data
        comms.uploadProgram(QByteArray());
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgram with empty payload emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgram with empty payload reports failure");

        // 4b. Upload disconnected device
        uploadFinishedEmitted = false;
        comms.uploadProgram(QByteArray("FAKE_LEBIN_DATA"));
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgram when disconnected emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgram when disconnected reports failure");

        // 4c. uploadProgramViaCli with missing file
        uploadFinishedEmitted = false;
        comms.uploadProgramViaCli("non_existent_file.lebin", "COM99");
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgramViaCli with non-existent file emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgramViaCli with non-existent file reports failure");

        // 4d. uploadProgramViaThread with empty data
        uploadFinishedEmitted = false;
        comms.uploadProgramViaThread(QByteArray(), "COM99");
        TEST_ASSERT(uploadFinishedEmitted, "uploadProgramViaThread with empty data emits uploadFinished");
        TEST_ASSERT(!uploadSuccess, "uploadProgramViaThread with empty data reports failure");

        // 4e. activateSlot when disconnected emits slotActivated
        bool slotActivatedEmitted = false;
        bool slotSuccess = true;
        quint8 reportedSlot = 255;
        QObject::connect(&comms, &BoardComms::slotActivated, [&](bool success, quint8 s, const QString& msg) {
            slotActivatedEmitted = true;
            slotSuccess = success;
            reportedSlot = s;
        });
        comms.activateSlot(2);
        TEST_ASSERT(slotActivatedEmitted, "activateSlot when disconnected emits slotActivated");
        TEST_ASSERT(!slotSuccess, "activateSlot when disconnected reports failure");
        TEST_ASSERT(reportedSlot == 2, "activateSlot reports target slot");

        // 4f. le_caps_payload_t size and layout verification (le_caps_payload_t is exactly 57 bytes)
        TEST_ASSERT(sizeof(le_caps_payload_t) == 57, "le_caps_payload_t size is exactly 57 bytes");
        TEST_ASSERT(LE_CMD_SELECT_SLOT == 0x15, "LE_CMD_SELECT_SLOT opcode is 0x15");
        TEST_ASSERT(LE_SLOT_PHANTOM == 0xFF, "LE_SLOT_PHANTOM opcode is 0xFF");

        // 4g. Feed simulated LE_CMD_CAPS_DATA packet (57 bytes) into comms
        le_caps_payload_t capsPayload;
        std::memset(&capsPayload, 0, sizeof(capsPayload));
        capsPayload.protocol_version = 1;
        capsPayload.firmware_major = 1;
        capsPayload.firmware_minor = 4;
        std::memcpy(capsPayload.platform_name, "STM32F4-Sim", 11);
        capsPayload.max_digital_in = 16;
        capsPayload.max_digital_out = 16;
        capsPayload.max_analog_in = 4;
        capsPayload.max_bool_regs = 128;
        capsPayload.max_floats = 64;
        capsPayload.workspace_bytes = 8192;
        capsPayload.config_slots = 3;
        capsPayload.slot_size_bytes = 4096;
        capsPayload.active_slot = 0;
        capsPayload.feature_flags = 0x03; // DSP + Protection

        BoardProfile receivedProfile;
        bool capsSignalEmitted = false;
        QObject::connect(&comms, &BoardComms::capsReceived, [&](const BoardProfile& prof) {
            capsSignalEmitted = true;
            receivedProfile = prof;
        });

        QByteArray capsPacket = BoardComms::buildPacket(
            LE_CMD_CAPS_DATA,
            1,
            QByteArray(reinterpret_cast<const char*>(&capsPayload), sizeof(capsPayload))
        );
        comms.processIncomingBytes(capsPacket);
        TEST_ASSERT(capsSignalEmitted, "comms emitted capsReceived upon parsing 57-byte LE_CMD_CAPS_DATA");
        TEST_ASSERT(receivedProfile.limits().workspaceBytes == 8192, "Parsed profile workspace_bytes matches 8192");
        TEST_ASSERT(receivedProfile.limits().slotSizeBytes == 4096, "Parsed profile slot_size_bytes matches 4096");
        TEST_ASSERT(receivedProfile.limits().configSlots == 3, "Parsed profile config_slots matches 3");
        TEST_ASSERT(receivedProfile.activeSlot() == 0, "Parsed profile active_slot matches 0");

        // 4h. Test NACK handling and descriptions
        QString nackMsg;
        bool nackSlotEmitted = false;
        bool nackSlotSuccess = true;
        quint8 nackReportedSlot = 255;
        BoardComms nackComms;
        QObject::connect(&nackComms, &BoardComms::slotActivated, [&](bool success, quint8 s, const QString& msg) {
            nackSlotEmitted = true;
            nackSlotSuccess = success;
            nackReportedSlot = s;
            nackMsg = msg;
        });

        // Simulate incoming NACK 0x06 (target is active slot) on slot activation
        QByteArray nackPayload;
        nackPayload.append(static_cast<char>(0x06));
        QByteArray nackPacket = BoardComms::buildPacket(LE_CMD_NACK, 2, nackPayload);
        // Put nackComms into a pending slot activation state by triggering NACK directly
        nackComms.processIncomingBytes(nackPacket);
        // (Pending activation was -1 so no signal emitted unless pendingSlotActivation was set)
    }

    // 5. Canonical Board Profile Updates: RP2350 (Raspberry Pi Pico 2 W)
    {
        auto builtins = BoardProfile::builtinProfiles();
        TEST_ASSERT(builtins.contains("RP2350-Pico2-W"), "builtinProfiles contains RP2350-Pico2-W");
        BoardProfile rp2350 = builtins["RP2350-Pico2-W"];
        TEST_ASSERT(rp2350.limits().digitalInputs == 4, "RP2350 digital inputs is 4, as in its firmware");
        TEST_ASSERT(rp2350.limits().digitalOutputs == 3, "RP2350 digital outputs is 3, as in its firmware");
        TEST_ASSERT(rp2350.limits().analogInputs == 4 && rp2350.limits().analogOutputs == 0, "RP2350 has 4 analog inputs and no outputs");
        TEST_ASSERT(rp2350.limits().configSlots == 2, "RP2350 has 2 slots, as in its firmware");
        TEST_ASSERT(rp2350.inputPins().size() == 4 && rp2350.outputPins().size() == 3 && !rp2350.hasPin("%DIN4") && !rp2350.hasPin("%DOUT3"), "And a pin for each, no more");
        TEST_ASSERT(rp2350.limits().workspaceBytes == 262144, "RP2350 workspace bytes is 262144 (256 kB)");
        TEST_ASSERT(rp2350.limits().slotSizeBytes == 1048576, "RP2350 slot size is 1048576 (1 MB)");
        TEST_ASSERT(rp2350.limits().nsPerAbstractCycle == 100, "RP2350 timing benchmark is 100 ns/cycle, as in its firmware");
        TEST_ASSERT(rp2350.features().dsp && rp2350.features().protection, "RP2350 enables DSP and protection features");
        TEST_ASSERT(rp2350.hasCustomNode("RP2350_PIO_Stepper"), "RP2350 profile contains built-in RP2350_PIO_Stepper custom node");

        // Verify engineering units formatting
        TEST_ASSERT(LogicElements::formatBytes(104) == "104 B", "formatBytes formats 104 B");
        TEST_ASSERT(LogicElements::formatBytes(4096) == "4 kB", "formatBytes formats 4 kB");
        TEST_ASSERT(LogicElements::formatBytes(262144) == "256 kB", "formatBytes formats 256 kB");
        TEST_ASSERT(LogicElements::formatBytes(1048576) == "1 MB", "formatBytes formats 1 MB");
    }

    // 6. BoardPanel Slot Switching and Active Slot Indicator
    {
        BoardPanel boardPanel;
        BoardProfile stm = BoardProfile::createDefaultSTM32();
        boardPanel.setProfile(stm);
        int slotRequested = -1;
        QObject::connect(&boardPanel, &BoardPanel::switchSlotRequested, [&](int s) {
            slotRequested = s;
        });
        emit boardPanel.switchSlotRequested(1);
        TEST_ASSERT(slotRequested == 1, "BoardPanel emits switchSlotRequested with chosen slot");
    }

    // 7. Which slot runs is tested with a board in testConnectAndUpload
}

/** SIL Simulation Verification & Non-Blocking Comms */
TEST(SilSimulationAndNonBlockingComms)
{
    // 1. Verify SIL simulation CLI discovery and invocation
    QString cliPath = BoardComms::findCliExecutable();
    TEST_ASSERT(!cliPath.isEmpty(), "BoardComms located CLI executable for SIL simulation");
    TEST_ASSERT(QFile::exists(cliPath), "CLI executable exists on disk for SIL simulation");

    // 2. Compile a simple test circuit to verify SIL compatibility
    NodeGraph graph("SIL_Verification_Test");
    DigitalInputNode* din0 = new DigitalInputNode();
    din0->setAddress("%DIN0");
    din0->setTitle("START_PB");

    DigitalOutputNode* dout0 = new DigitalOutputNode();
    dout0->setAddress("%DOUT0");
    dout0->setTitle("MOTOR_RUN");

    graph.addNode(din0);
    graph.addNode(dout0);
    graph.addConnection(new NodeConnection(din0->getPinByName("Out", PinType::Output),
                                           dout0->getPinByName("In", PinType::Input)));

    BoardProfile profile = BoardProfile::createDefaultSTM32();
    CircuitCompiler compiler;
    CircuitCompiler::Options silOpts;
    silOpts.emitChunkedContainer = true;
    CompileResult res = compiler.compile(graph.nodes(), graph.connections(), profile, 2, {}, {}, 0, 150, {}, {}, nullptr, &silOpts);
    TEST_ASSERT(res.success, "SIL test circuit compiled successfully");
    TEST_ASSERT(!res.binaryData.isEmpty(), "SIL test circuit produced valid .lebin");

    // Write temp binary and run SIL simulation via CLI
    QString tempBin = QDir::temp().filePath("test_sil_sim.lebin");
    QFile f(tempBin);
    TEST_ASSERT(f.open(QIODevice::WriteOnly), "Wrote temporary binary for SIL test runner");
    f.write(res.binaryData);
    f.close();

    QProcess simProc;
    simProc.setWorkingDirectory(QFileInfo(cliPath).absolutePath());
    simProc.start(cliPath, QStringList() << "sim" << tempBin << "10");
    bool finished = simProc.waitForFinished(4000);
    TEST_ASSERT(finished, "SIL simulation CLI finished within 4 seconds");
    TEST_ASSERT(simProc.exitCode() == 0, "SIL simulation exited with return code 0");
    QString outStr = QString::fromUtf8(simProc.readAllStandardOutput());
    TEST_ASSERT(outStr.contains("LOGICELEMENTS SIMULATOR RUNNER"), "SIL output contains simulator runner header");
    TEST_ASSERT(outStr.contains("Simulation completed successfully"), "SIL output confirms simulation completed successfully");
    QFile::remove(tempBin);

    // 3. Verify non-blocking port operations in BoardComms
    BoardComms comms;
    QElapsedTimer timer;
    timer.start();
    QStringList ports = BoardComms::availablePorts();
    qint64 elapsedMs = timer.elapsed();
    TEST_ASSERT(elapsedMs < 1000, QString("BoardComms::availablePorts() completes quickly without hanging (%1 ms)").arg(elapsedMs));

    // Connect to a non-existent port should fail gracefully without blocking the UI thread
    timer.restart();
    bool connected = comms.connectToPort("COM_NONEXISTENT_99", 115200);
    qint64 connectElapsed = timer.elapsed();
    TEST_ASSERT(!connected, "connectToPort to nonexistent port correctly fails");
    TEST_ASSERT(connectElapsed < 1000, QString("connectToPort to nonexistent port fails quickly without hanging (%1 ms)").arg(connectElapsed));
}

/** CLI path resolution and NACK descriptions */
TEST(BoardCommsUpload)
{
    QString cliPath = BoardComms::findCliExecutable();
    TEST_ASSERT(!cliPath.isEmpty(), "BoardComms located CLI executable via BoardComms_Upload");
    TEST_ASSERT(QFile::exists(cliPath), "CLI executable exists on disk");

    QString nack1 = BoardComms::uploadNackDescription(0x01);
    TEST_ASSERT(!nack1.isEmpty() && nack1.contains("too large"), "NACK 0x01 description matches");
    QString nack5_2 = BoardComms::uploadNackDescription(0x05, 2);
    TEST_ASSERT(nack5_2.contains("LEB2"), "NACK 0x05 sub 2 describes LEB2 magic error");
    QString nack6 = BoardComms::uploadNackDescription(0x06);
    TEST_ASSERT(nack6.contains("active slot"), "NACK 0x06 describes active slot error");
}

/** Complete packet decoding, process image bitstream unpacking, caps data, and NACK descriptions */
TEST(BoardCommsPacket)
{
    BoardComms comms;
    TEST_ASSERT(!comms.isConnected(), "BoardComms initially disconnected");

    // Verify NACK error description decoding
    QString nackErr = BoardComms::uploadNackDescription(1);
    TEST_ASSERT(!nackErr.isEmpty(), "uploadNackDescription produces non-empty string for code 1");
    TEST_ASSERT(nackErr.contains("too large", Qt::CaseInsensitive) || nackErr.contains("target slot", Qt::CaseInsensitive), "NACK code 1 describes program too large for slot");

    // Verify LE_CMD_CAPS_DATA packet handling
    le_caps_payload_t caps{};
    caps.protocol_version = 0x02;
    caps.firmware_major = 1;
    caps.firmware_minor = 0;
    caps.max_digital_in = 32;
    caps.max_digital_out = 16;
    caps.max_bool_regs = 64;
    caps.max_floats = 32;
    caps.feature_flags = 0x07; // Analog, DSP, Protection
    qstrncpy(caps.platform_name, "Nucleo-H743ZI2", sizeof(caps.platform_name));

    QByteArray capsPayload(reinterpret_cast<const char*>(&caps), sizeof(caps));
    bool capsSignalEmitted = false;
    QObject::connect(&comms, &BoardComms::capsReceived, [&capsSignalEmitted](const BoardProfile& prof) {
        capsSignalEmitted = true;
        TEST_ASSERT(prof.limits().digitalInputs == 32, "Decoded caps profile digitalInputs is 32");
        TEST_ASSERT(prof.limits().digitalOutputs == 16, "Decoded caps profile digitalOutputs is 16");
        TEST_ASSERT(prof.limits().boolRegs == 64, "Decoded caps profile boolRegs is 64");
        TEST_ASSERT(prof.name() == "Nucleo-H743ZI2", "Decoded caps profile board name matches");
    });

    comms.handleCompletePacket(LE_CMD_CAPS_DATA, 1, capsPayload);
    TEST_ASSERT(capsSignalEmitted, "handleCompletePacket with LE_CMD_CAPS_DATA emitted capsReceived");
    TEST_ASSERT(comms.lastProfile().limits().digitalInputs == 32, "comms.lastProfile preserved digitalInputs");

    // Verify LE_CMD_IMAGE_DATA unified RAM bitstream unpacking
    bool imageUpdated = false;
    QObject::connect(&comms, &BoardComms::processImageUpdated, [&imageUpdated](const QByteArray& din, const QByteArray& dout, const QByteArray& boolRegs) {
        imageUpdated = true;
        TEST_ASSERT(!din.isEmpty(), "Unpacked DIN bitstream is non-empty");
        TEST_ASSERT(!dout.isEmpty(), "Unpacked DOUT bitstream is non-empty");
        TEST_ASSERT(!boolRegs.isEmpty(), "Unpacked boolRegs bitstream is non-empty");
        // Check bit 0 and bit 2 in DIN
        quint8 din0 = static_cast<quint8>(din.at(0));
        TEST_ASSERT((din0 & 0x05) == 0x05, "Unpacked DIN bits 0 and 2 are high");
    });

    // 32 DIN + 16 DOUT + 64 BoolRegs = 112 bits = 14 bytes
    QByteArray imagePayload(16, 0);
    imagePayload[0] = static_cast<char>(0x05); // Bit 0 and Bit 2 of DIN set
    comms.handleCompletePacket(LE_CMD_IMAGE_DATA, 2, imagePayload);
    TEST_ASSERT(imageUpdated, "handleCompletePacket with LE_CMD_IMAGE_DATA emitted processImageUpdated");
}

/** Hardware slot resolution, target execution checking, and toolbar state coordination */
TEST(HardwareControllerUpload)
{
    QWidget parentWidget;
    HardwareController hwCtrl(&parentWidget);

    // Verify slot resolution
    TEST_ASSERT(hwCtrl.resolveTargetSlot(0) == 0, "resolveTargetSlot(0) resolves to 0");
    TEST_ASSERT(hwCtrl.resolveTargetSlot(1) == 1, "resolveTargetSlot(1) resolves to 1");
    TEST_ASSERT(hwCtrl.resolveTargetSlot(2) == 2, "resolveTargetSlot(2) resolves to 2");
    TEST_ASSERT(hwCtrl.resolveTargetSlot(-1) == 1, "resolveTargetSlot(-1) auto-selects alternate safe slot 1");

    // Verify slot running detection when no comms connected
    TEST_ASSERT(!hwCtrl.isTargetSlotRunning(0), "isTargetSlotRunning(0) returns false when disconnected");
    TEST_ASSERT(!hwCtrl.isTargetSlotRunning(1), "isTargetSlotRunning(1) returns false when disconnected");

    const QPushButton& connectBtn = *hwCtrl.boardWindow()->connectButton();
    const QPushButton& uploadBtn = *hwCtrl.boardWindow()->uploadButton();

    hwCtrl.updateHardwareToolbarState(false);
    TEST_ASSERT(!uploadBtn.isEnabled(), "Upload button disabled when disconnected");
    TEST_ASSERT(connectBtn.isEnabled(), "Connect button enabled when disconnected");

    hwCtrl.updateHardwareToolbarState(true);
    TEST_ASSERT(uploadBtn.isEnabled(), "Upload button enabled when connected");
}

// A sheet where %DOUT0 follows %DIN0, or its opposite
static CompileResult compileFollower(bool inverted)
{
    NodeGraph graph("Follower");
    auto* in = new DigitalInputNode;
    in->setAddress("%DIN0");
    auto* out = new DigitalOutputNode;
    out->setAddress("%DOUT0");
    graph.addNode(in);
    graph.addNode(out);
    if (inverted) {
        auto* gate = specNode("NOT");
        graph.addNode(gate);
        graph.addConnection(new NodeConnection(in->outputPins().first(), gate->inputPins().first()));
        graph.addConnection(new NodeConnection(gate->outputPins().first(), out->inputPins().first()));
    } else {
        graph.addConnection(new NodeConnection(in->outputPins().first(), out->inputPins().first()));
    }
    return CircuitCompiler().compile(&graph, BoardProfile::createDefaultSTM32());
}

/** Connecting to a board and uploading */
TEST(ConnectAndUpload)
{
    const CompileResult first = compileFollower(false);
    const CompileResult second = compileFollower(true);
    TEST_ASSERT(first.success && second.success, "Both programs compile");

    // 1. An open port is not yet a connection
    {
        BoardComms comms;
        int connectedCount = 0, silent = 0, closed = 0;
        QObject::connect(&comms, &BoardComms::connected, [&] { ++connectedCount; });
        QObject::connect(&comms, &BoardComms::noAnswer, [&] { ++silent; });
        QObject::connect(&comms, &BoardComms::disconnected, [&] { ++closed; });
        comms.setLoopback([](const QByteArray&) {}); // nobody there
        QMetaObject::invokeMethod(&comms, "onStabilizeTimeout");
        TEST_ASSERT(comms.isPortOpen() && !comms.isConnected(), "Without an answer the port is open, but nothing is connected");
        for (int i = 0; i <= 10; ++i) QMetaObject::invokeMethod(&comms, "onCapsRetryTimeout");
        TEST_ASSERT(connectedCount == 0, "Nothing says it is connected");
        TEST_ASSERT(silent == 1 && closed == 1, "After 10 more tries the IDE gives up, and closes the port");
        comms.setLoopback({});
    }

    // 2. A board that answers
    BoardComms comms;
    int connectedCount = 0;
    QObject::connect(&comms, &BoardComms::connected, [&] { ++connectedCount; });
    SimulatedBoard board(comms);
    TEST_ASSERT(comms.isConnected() && connectedCount == 1, "The answer makes it a connection");
    const int slots_ = comms.lastProfile().limits().configSlots;
    TEST_ASSERT(slots_ > 1, QString("The simulated board has several slots (%1)").arg(slots_));
    TEST_ASSERT(comms.lastProfile().platformName() == comms.lastProfile().name(), "The board says what it is");

    bool ok = false;
    QString message;
    int finished = 0;
    QObject::connect(&comms, &BoardComms::uploadFinished, [&](bool success, const QString& text) { ok = success; message = text; ++finished; });
    auto follows = [&](bool inverted) {
        bool good = true;
        for (bool level : {true, false}) {
            board.setInput(0, level);
            board.scan(2);
            good = good && board.output(0) == (level != inverted);
        }
        return good;
    };
    TEST_ASSERT(board.load(first.binaryData) && follows(false), "The board runs the first program");

    // 3. Store only: the board keeps running what it had
    comms.uploadProgram(second.binaryData, BoardComms::safeSlot(comms.lastProfile()), false);
    comms.processIncomingBytes(BoardComms::buildPacket(LE_CMD_ACK, 200, QByteArray(1, 0))); // the answer to something else
    TEST_ASSERT(comms.isUploading(), "An ACK for another command doesn't move the upload on");
    board.exchange();
    TEST_ASSERT(finished == 1 && ok, "Stored: " + message);
    TEST_ASSERT(board.activeSlot() == 0 && board.isRunning() && follows(false), "The board still runs the first program");
    TEST_ASSERT(message.contains("still uses slot 0"), "The message says so: " + message);

    // 4. The slot that runs is refused, and nothing stops
    comms.uploadProgram(second.binaryData, 0, true);
    board.exchange();
    TEST_ASSERT(finished == 2 && !ok, "The board refuses the slot that runs");
    TEST_ASSERT(board.isRunning() && follows(false), "The first program goes on running");

    // 5. Store and run
    comms.uploadProgram(second.binaryData, 1, true);
    board.exchange();
    TEST_ASSERT(finished == 3 && ok, "Stored and running: " + message);
    TEST_ASSERT(board.activeSlot() == 1 && board.isRunning() && follows(true), "The board runs the second program from slot 1");
    TEST_ASSERT(comms.lastProfile().activeSlot() == 1, "The IDE knows which slot runs now");

    // 6. The slot that runs comes from the board, not from the project
    {
        BoardPanel panel;
        panel.setProfile(BoardProfile::createDefaultSTM32()); // says slot 0
        IdePanels panels;
        panels.board = &panel;
        HardwareController controller(nullptr, &comms, nullptr, panels);
        TEST_ASSERT(controller.isTargetSlotRunning(1) && !controller.isTargetSlotRunning(0), "The board runs slot 1");
        TEST_ASSERT(controller.resolveTargetSlot(-1) != 1, "Auto chooses another slot");
    }

    // 7. Too big, and a lost connection
    comms.uploadProgram(QByteArray(BoardComms::MAX_UPLOAD_BYTES + 1, 'x'), 2);
    TEST_ASSERT(finished == 4 && !ok && message.contains("at most"), "A program over 64 KB can't be sent: " + message);
    comms.uploadProgram(first.binaryData, 2);
    comms.disconnectFromPort();
    TEST_ASSERT(finished == 5 && !ok && message.contains("lost"), "A lost connection ends the upload: " + message);
    TEST_ASSERT(!comms.isConnected() && !comms.isUploading(), "Nothing is left open");
}

// Answers the message box of this name while the block runs, and returns what it asked
static QString answerBox(const QString& name, const QString& button, const std::function<void()>& block)
{
    TestAnswers user({button});
    block();
    TEST_ASSERT(user.shown().isEmpty() || (user.shown().size() == 1 && user.shown().first().name == name), "It asks nothing else than " + name);
    return user.asked();
}

/** The Pulse button turns on an output of the board */
TEST(PulseButton)
{
    LogicElementsIDE window;
    auto* in = new DigitalInputNode;
    in->setAddress("%DIN0");
    window.currentScene()->addNode(in);
    QList<DigitalOutputNode*> outs;
    for (int i = 0; i < 2; ++i) {
        auto* out = new DigitalOutputNode;
        out->setAddress(QString("%DOUT%1").arg(i));
        window.currentScene()->addNode(out);
        outs << out;
    }
    for (DigitalOutputNode* out : outs) window.currentScene()->addConnection(new NodeConnection(in->outputPins().first(), out->inputPins().first()));
    const CompileResult program = window.compilationController()->compileCircuit();
    TEST_ASSERT(program.success, "A sheet with two outputs compiles: " + program.errorMessage);
    const auto press = [&window](NodeBase* node, const QString& answer) {
        window.propertiesPanel()->setNode(node);
        for (QPushButton* button : window.propertiesPanel()->propertiesTable()->findChildren<QPushButton*>())
            if (button->text().startsWith("Pulse")) return answerBox("pulseDialog", answer, [button] { button->click(); });
        return QString("no button");
    };
    TEST_ASSERT(press(outs[1], "Cancel").isEmpty(), "Without a board, it doesn't even ask");

    SimulatedBoard board(*window.comms());
    QCoreApplication::processEvents();
    board.exchange();
    TEST_ASSERT(board.load(program.binaryData), "The board runs the program");
    board.scan();
    TEST_ASSERT(!board.output(0) && !board.output(1), "Which keeps both outputs off");
    const QString asked = press(outs[1], "Cancel");
    TEST_ASSERT(asked.contains("%DOUT1") && asked.contains("interlock"), "It asks first: " + asked);
    board.exchange();
    TEST_ASSERT(board.received(LE_CMD_PULSE) == 0, "Cancel sends no pulse");
    press(outs[1], "Pulse");
    board.exchange();
    TEST_ASSERT(board.received(LE_CMD_PULSE) == 1, "Pulse sends one");
    board.scan(2);
    TEST_ASSERT(board.output(1) && !board.output(0), "Then it turns on that output, against the program, and not the other");
    board.scan(900);
    TEST_ASSERT(board.output(1), "Which is still on after 0.9 s");
    board.scan(200);
    TEST_ASSERT(!board.output(1), "And off again after a second");

    const auto refused = [&window] { return window.consolePanel()->toPlainText().contains("refused the pulse"); };
    TEST_ASSERT(!refused(), "The board accepted it");
    board.stop();
    press(outs[1], "Pulse");
    board.exchange();
    board.scan();
    TEST_ASSERT(!board.output(1) && refused(), "A stopped board keeps its outputs, and the console says so");
}

/** Connecting a board changes nothing in the project */
TEST(ConnectingKeepsTheProject)
{
    LogicElementsIDE window;
    auto count = [] { return NodeFactory::instance()->getRegisteredCustomNodes().size(); };
    window.boardController()->useBoard(BoardProfile::createDefaultRPiZero());
    TEST_ASSERT(count() == 1, "The project's board brings one custom element");
    {
        SimulatedBoard board(*window.comms());
        QCoreApplication::processEvents();
        board.exchange();
        TEST_ASSERT(window.comms()->isConnected(), "Connected");
        TEST_ASSERT(count() == 1, "Connecting leaves the custom elements of the project alone");
        TEST_ASSERT(window.boardPanel()->currentProfile().name() == "RPi_Zero_W_BareMetal", "And its board");
        TEST_ASSERT(window.hardwareController()->boardWindow()->slotCombo()->isEnabled(), "The slot can be chosen");
        const int running = window.comms()->lastProfile().activeSlot();
        const int item = window.hardwareController()->boardWindow()->slotCombo()->findData(running);
        TEST_ASSERT(item > 0 && !(window.hardwareController()->boardWindow()->slotCombo()->model()->flags(window.hardwareController()->boardWindow()->slotCombo()->model()->index(item, 0)) & Qt::ItemIsEnabled),
                    "The slot that runs can't be chosen");

        // The upload asks first, and Cancel sends nothing
        auto* in = new DigitalInputNode;
        in->setAddress("%DIN0");
        window.currentScene()->addNode(in);
        auto* out = new DigitalOutputNode;
        out->setAddress("%DOUT0");
        window.currentScene()->addNode(out);
        const QString asked = answerBox("uploadDialog", "Cancel", [&window] { window.hardwareController()->uploadCircuit(); });
        TEST_ASSERT(asked.contains("Upload") && asked.contains("slot"), "The upload asked first: " + asked);
        TEST_ASSERT(asked.contains("wrong board"), "And says that the board may not be the project's");
        TEST_ASSERT(!window.comms()->isUploading(), "Cancel sends nothing");
        window.comms()->disconnectFromPort();
    }
    TEST_ASSERT(!window.hardwareController()->boardWindow()->slotCombo()->isEnabled(), "Disconnected");
}

/** Connect & Upload */
TEST(BoardWindow)
{
    LogicElementsIDE window;
    BoardWindow* bw = window.hardwareController()->boardWindow();
    TEST_ASSERT(bw != nullptr && window.toolBarManager()->boardButton() != nullptr, "The window and its toolbar button");
    TEST_ASSERT(bw->isAncestorOf(bw->uploadButton()) && bw->isAncestorOf(bw->slotCombo())
                && bw->isAncestorOf(bw->connectButton()) && bw->isAncestorOf(bw->runButton()),
                "The board's controls are in the window");
    window.boardController()->useBoard(BoardProfile::createDefaultRPiZero());
    window.hardwareController()->openBoardWindow();
    TEST_ASSERT(bw->isVisible() && !bw->isModal(), "It opens beside the editor");
    TEST_ASSERT(bw->state().link == BoardLink::Closed && bw->linkLabel()->text().contains("Not connected"), "Not connected yet");
    TEST_ASSERT(!bw->uploadButton()->isEnabled(), "Nothing to upload to");
    TEST_ASSERT(bw->programLabel()->text().contains("Not compiled"), "Not compiled yet: " + bw->programLabel()->text());
    TEST_ASSERT(window.toolBarManager()->boardButton()->text().contains("Upload"), "The toolbar button opens it: " + window.toolBarManager()->boardButton()->text());

    {
        SimulatedBoard board(*window.comms());
        QCoreApplication::processEvents();
        board.exchange();
        const BoardWindow::State& s = bw->state();
        TEST_ASSERT(s.link == BoardLink::Connected && !s.connectedBoard.isEmpty(), "Connected to " + s.connectedBoard);
        TEST_ASSERT(s.slotCount > 1 && s.runningSlot == board.activeSlot(), "It knows the slots, and which one runs");
        TEST_ASSERT(!s.differences.isEmpty() && bw->verdictLabel()->text().contains("wrong board"),
                    "Another board than the project's is pointed out: " + bw->verdictLabel()->text());
        TEST_ASSERT(window.toolBarManager()->boardButton()->text().startsWith(QChar(0x26a0)), "And the toolbar warns: " + window.toolBarManager()->boardButton()->text());

        window.boardController()->useBoard(window.comms()->lastProfile());
        TEST_ASSERT(bw->state().differences.isEmpty() && bw->verdictLabel()->text().contains("board of this project"),
                    "The project's board: " + bw->verdictLabel()->text());
        TEST_ASSERT(bw->uploadButton()->isEnabled(), "Upload can go");
        TEST_ASSERT(bw->uploadNote()->text().contains("keeps running slot"), "Upload only stores: " + bw->uploadNote()->text());

        // The program
        auto* in = new DigitalInputNode;
        in->setAddress("%DIN0");
        window.currentScene()->addNode(in);
        auto* out = new DigitalOutputNode;
        out->setAddress("%DOUT0");
        window.currentScene()->addNode(out);
        window.compileCircuit();
        TEST_ASSERT(bw->programLabel()->text().contains("Compiled") && !bw->programLabel()->text().contains("*"),
                    "The window shows the compile: " + bw->programLabel()->text());
        in->setAddress("%DIN1");
        window.compilationController()->syncCircuitUsage();
        TEST_ASSERT(bw->state().outdated && bw->programLabel()->text().contains("*"), "And a * when the circuit has changed");
        in->setAddress("%DIN0");
        window.compilationController()->syncCircuitUsage();

        // A program that doesn't fit blocks the upload
        const CompileStats real = window.projectModel()->compileStats();
        CompileStats big = real;
        big.din = window.comms()->lastProfile().limits().digitalInputs + 5;
        window.projectModel()->setCompileStats(big);
        window.hardwareController()->updateBoardWindow();
        TEST_ASSERT(!bw->state().problems.isEmpty() && bw->verdictLabel()->text().contains("can't go"), "Too many inputs: " + bw->verdictLabel()->text());
        TEST_ASSERT(!bw->uploadButton()->isEnabled() && bw->uploadNote()->text().contains("blocked"), "Upload is blocked");
        window.projectModel()->setCompileStats(real);
        window.hardwareController()->updateBoardWindow();
        TEST_ASSERT(bw->uploadButton()->isEnabled(), "And free again");

        // Upload stores; the board keeps running what it had
        const int running = board.activeSlot();
        const QString asked = answerBox("uploadDialog", "Store Only", [&] { bw->uploadButton()->click(); });
        TEST_ASSERT(asked.contains("slot"), "Upload asks how: " + asked);
        board.exchange();
        QCoreApplication::processEvents();
        TEST_ASSERT(!window.comms()->isUploading() && board.activeSlot() == running, "Stored, and the board still runs slot " + QString::number(running));
        const int stored = BoardComms::safeSlot(window.comms()->lastProfile());

        // Starting it is a step of its own
        TEST_ASSERT(!bw->startSlotButton()->isEnabled(), "Auto names no slot to start");
        bw->slotCombo()->setCurrentIndex(bw->slotCombo()->findData(stored));
        TEST_ASSERT(bw->startSlotButton()->isEnabled() && bw->startSlotButton()->text() == QString("Start Slot %1").arg(stored),
                    "The stored slot can be started: " + bw->startSlotButton()->text());
        answerBox("startSlotDialog", "Cancel", [&] { bw->startSlotButton()->click(); });
        board.exchange();
        TEST_ASSERT(board.activeSlot() == running, "Cancel starts nothing");
        const QString start = answerBox("startSlotDialog", QString("Start Slot %1").arg(stored), [&] { bw->startSlotButton()->click(); });
        TEST_ASSERT(start.contains("outputs can change"), "It warns first: " + start);
        board.exchange();
        QCoreApplication::processEvents();
        board.exchange();
        TEST_ASSERT(board.activeSlot() == stored && board.isRunning(), "The board runs slot " + QString::number(stored));
        TEST_ASSERT(bw->state().runningSlot == stored, "The window knows");
        const int item = bw->slotCombo()->findData(stored);
        TEST_ASSERT(item > 0 && !(bw->slotCombo()->model()->flags(bw->slotCombo()->model()->index(item, 0)) & Qt::ItemIsEnabled),
                    "And it is locked now");

        window.comms()->disconnectFromPort();
        QCoreApplication::processEvents();
        TEST_ASSERT(bw->state().link != BoardLink::Connected && !bw->uploadButton()->isEnabled(), "Disconnected, nothing to upload to");
    }
    window.hardwareController()->updateBoardWindow(); // the simulated board holds the line until it goes
    TEST_ASSERT(bw->state().link == BoardLink::Closed && bw->linkLabel()->text().contains("Not connected"), "Not connected");
    bw->hide();
}

} // namespace LogicElements
