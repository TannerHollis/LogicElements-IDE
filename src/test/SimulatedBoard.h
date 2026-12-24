#pragma once

#include "../comms/BoardComms.h"
#include "../compiler/CircuitCompiler.h"
#include "le_comms.h"
#include "le_hal.h"
#include "le_loader.h"
#include "le_process_image.h"
#include "le_storage.h"
#include "le_vm.h"
#include <QtCore/QByteArray>
#include <QtCore/QHash>
#include <QtCore/QRegularExpression>
#include <memory>

extern "C" const le_hal_t* le_hal_get_sim(void);

namespace LogicElements {

/**
 * A board in this process: the real runtime and the real serial protocol, without a cable.
 * Only one can exist at a time, because the runtime has one hardware layer.
 */
class SimulatedBoard
{
public:
    explicit SimulatedBoard(BoardComms& comms)
        : m_comms(comms), m_vm(std::make_unique<le_vm_t>()), m_storage(std::make_unique<le_storage_t>())
    {
        m_hal = *le_hal_get_sim();
        m_hal.uart_write = [](const uint8_t* data, size_t size) {
            s_toHost.append(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size));
            return size;
        };
        m_previous = g_le_hal;
        le_hal_set(&m_hal);
        s_toHost.clear();
        le_vm_init(m_vm.get());
        le_storage_init(m_storage.get(), g_le_hal);
        le_comms_init(&m_protocol, m_vm.get(), m_storage.get());
        m_comms.setLoopback([this](const QByteArray& packet) {
            m_toBoard.append(packet);
            ++m_received[static_cast<quint8>(packet[1])];
        });
        m_comms.queryCapabilities();
        exchange();
    }
    ~SimulatedBoard()
    {
        m_comms.setLoopback({});
        le_hal_set(m_previous ? m_previous : le_hal_get_sim());
    }
    SimulatedBoard(const SimulatedBoard&) = delete;
    SimulatedBoard& operator=(const SimulatedBoard&) = delete;

    bool load(const QByteArray& program)
    {
        if (le_loader_load(m_vm.get(), reinterpret_cast<const uint8_t*>(program.constData()), static_cast<size_t>(program.size())) != LE_OK) return false;
        le_vm_start(m_vm.get());
        return true;
    }
    void setInput(int channel, bool on) { le_process_image_set_bool(&m_vm->image, static_cast<uint16_t>(LE_ADDR_MAKE_DIN(channel)), on); }
    void setAnalog(int channel, float value) { le_process_image_set_float(&m_vm->image, static_cast<uint16_t>(LE_ADDR_MAKE_AIN(channel)), value); }
    bool isRunning() const { return m_vm->running; }
    int activeSlot() const { return le_storage_get_active_slot(m_storage.get()); }
    void stop() { le_vm_stop(m_vm.get()); }
    void start() { le_vm_start(m_vm.get()); }
    bool output(int channel) const { return le_process_image_get_bool(&m_vm->image, static_cast<uint16_t>(LE_ADDR_MAKE_DOUT(channel))); }
    double analogOutput(int channel) const { return le_pi_get_aout(&m_vm->image, static_cast<uint16_t>(channel)); }
    /** Finds a register by its alias, since the compiler numbers the registers itself. */
    double value(const CompileResult& program, const QString& alias) const
    {
        const auto match = QRegularExpression("%" + alias + "\\s+-> %([A-Z]+)\\[(\\d+)\\]").match(program.disassemblyText);
        const QString region = match.captured(1);
        const int index = match.captured(2).toInt();
        if (region.startsWith('B')) return le_process_image_get_bool(&m_vm->image, LE_ADDR_MAKE_BOOL_REG(index));
        if (region.startsWith('N') || region.startsWith("INT")) return le_process_image_get_int(&m_vm->image, LE_ADDR_MAKE_INT_REG(index));
        if (region.startsWith('F')) return le_process_image_get_float(&m_vm->image, LE_ADDR_MAKE_FLOAT(index));
        return qQNaN();
    }
    void scan(int times = 1)
    {
        for (int i = 0; i < times; ++i) le_vm_step_us(m_vm.get(), m_now += 1000);
    }
    /** Carries packets in both directions until neither side has anything left to say. */
    int exchange()
    {
        int packets = 0;
        while (!m_toBoard.isEmpty() || !s_toHost.isEmpty()) {
            const QByteArray out = std::exchange(m_toBoard, {});
            for (char byte : out) le_comms_process_byte(&m_protocol, static_cast<uint8_t>(byte));
            QByteArray in = std::exchange(s_toHost, {});
            if (!in.isEmpty()) ++packets;
            if (damageReply == packets && in.size() > 6) in[6] = static_cast<char>(in[6] ^ 0x55);
            m_comms.processIncomingBytes(in);
        }
        return packets;
    }

    /** How often the IDE sent this command, such as LE_CMD_PULSE. It also sends some by itself, at any moment. */
    int received(quint8 command) const { return m_received.value(command); }

    int damageReply = 0; // damages the reply with this number in the next exchange

private:
    inline static QByteArray s_toHost;
    BoardComms& m_comms;
    std::unique_ptr<le_vm_t> m_vm;
    std::unique_ptr<le_storage_t> m_storage;
    le_comms_t m_protocol{};
    le_hal_t m_hal{};
    const le_hal_t* m_previous = nullptr;
    QByteArray m_toBoard;
    QHash<quint8, int> m_received;
    uint32_t m_now = 1000;
};

} // namespace LogicElements
