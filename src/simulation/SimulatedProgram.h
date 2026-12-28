#pragma once

#include "le_hal.h"
#include "le_vm.h"
#include <QtCore/QByteArray>
#include <QtCore/QString>
#include <complex>
#include <memory>
#include <optional>

/**
 * A compiled program on this computer, in the runtime that the boards have, scan by scan. Its clock only goes on with
 * scan(), so each run gives the same.
 *
 * Only one can exist at a time, because the runtime has one table of hardware functions.
 */
class SimulatedProgram
{
public:
    /** Throws a std::runtime_error if the runtime doesn't take it */
    explicit SimulatedProgram(const QByteArray& program);
    ~SimulatedProgram();
    SimulatedProgram(const SimulatedProgram&) = delete;
    SimulatedProgram& operator=(const SimulatedProgram&) = delete;

    /** From one scan to the next. A program without a rate gets a scan each millisecond */
    int periodUs() const { return m_periodUs; }
    /** Throws a std::runtime_error if the program can't go on */
    void scan();

    // Places of values, as the program has them
    std::optional<quint16> find(const QString& name) const;
    static quint16 placeOfPin(const QString& address);
    static bool isBoolean(quint16 place);
    static bool isPhasor(quint16 place);

    /** On is 1. Only a phasor has an imaginary part */
    std::complex<double> value(quint16 place) const;
    void set(quint16 place, double value);

private:
    QByteArray m_program; ///< The runtime reads it from here
    std::unique_ptr<le_vm_t> m_vm;
    const le_hal_t* m_previous;
    int m_periodUs = 1000;
    uint32_t m_now = 0;
};
