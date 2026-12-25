#include "stdafx.h"
#include "SimulatedProgram.h"
#include "../boards/BoardProfile.h"
#include "le_loader.h"
#include "le_process_image.h"
#include <stdexcept>

extern "C" const le_hal_t* le_hal_get_sim(void);

namespace {

std::runtime_error failure(const char* what, le_status_t status)
{
    const QString why = status == LE_ERR_CAPACITY         ? QString("it needs more than the simulator has")
                        : status == LE_ERR_UNKNOWN_OPCODE ? QString("it has something that only its board can do, such as a custom element")
                                                          : QString("error %1 of the runtime").arg(int(status));
    return std::runtime_error(QString("%1: %2.").arg(what, why).toStdString());
}

} // namespace

SimulatedProgram::SimulatedProgram(const QByteArray& program)
    : m_program(program)
    , m_vm(std::make_unique<le_vm_t>())
    , m_previous(g_le_hal)
{
    le_hal_set(le_hal_get_sim());
    le_vm_init(m_vm.get());
    if (const le_status_t status = le_loader_load(m_vm.get(), reinterpret_cast<const uint8_t*>(m_program.constData()), size_t(m_program.size())); status != LE_OK) {
        le_hal_set(m_previous);
        throw failure("The program can't be simulated", status);
    }
    if (m_vm->scan_period_us > 0) m_periodUs = int(m_vm->scan_period_us);
    le_vm_start(m_vm.get());
}

SimulatedProgram::~SimulatedProgram() { le_hal_set(m_previous); }

void SimulatedProgram::scan()
{
    m_now += uint32_t(m_periodUs);
    if (const le_status_t status = le_vm_step_us(m_vm.get(), m_now); status != LE_OK) throw failure("The program stopped", status);
}

std::optional<quint16> SimulatedProgram::find(const QString& name) const
{
    uint16_t place = 0;
    if (le_alias_lookup(m_vm.get(), name.toUtf8().constData(), &place) != LE_OK) return {};
    return place;
}

quint16 SimulatedProgram::placeOfPin(const QString& address)
{
    PinKind kind = PinKind::DigitalInput;
    int index = 0;
    BoardProfile::parsePinAddress(address, &kind, &index);
    switch (kind) {
    case PinKind::DigitalInput: return LE_ADDR_MAKE_DIN(index);
    case PinKind::DigitalOutput: return LE_ADDR_MAKE_DOUT(index);
    case PinKind::AnalogInput: return LE_ADDR_MAKE_AIN(index);
    case PinKind::AnalogOutput: break;
    }
    return LE_ADDR_MAKE_AOUT(index);
}

bool SimulatedProgram::isBoolean(quint16 place) { return LE_ADDR_IS_DIN(place) || LE_ADDR_IS_DOUT(place) || LE_ADDR_IS_BOOL(place); }
bool SimulatedProgram::isPhasor(quint16 place) { return LE_ADDR_IS_CMPLX(place); }

std::complex<double> SimulatedProgram::value(quint16 place) const
{
    const le_process_image_t* image = &m_vm->image;
    if (isBoolean(place)) return le_process_image_get_bool(image, place) ? 1.0 : 0.0;
    if (LE_ADDR_IS_INT(place)) return double(le_process_image_get_int(image, place));
    if (LE_ADDR_IS_AOUT(place)) return double(le_pi_get_aout(image, place & LE_ADDR_INDEX_MASK));
    if (!isPhasor(place)) return double(le_process_image_get_float(image, place));
    const le_complex_t phasor = le_process_image_get_complex(image, place);
    return {double(phasor.r), double(phasor.i)};
}

void SimulatedProgram::set(quint16 place, double value)
{
    le_process_image_t* image = &m_vm->image;
    if (isBoolean(place)) le_process_image_set_bool(image, place, value != 0.0);
    else if (LE_ADDR_IS_INT(place)) le_process_image_set_int(image, place, int32_t(value));
    else le_process_image_set_float(image, place, float(value));
}
