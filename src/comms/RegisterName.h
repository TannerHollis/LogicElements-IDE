#pragma once

#include "le_addr.h"
#include <QtCore/QString>

namespace LogicElements {

/** Name of a register of the board, such as %B3. The board itself only knows numbers. */
inline QString registerName(quint16 address)
{
    // Boolean, integer, and float registers take up two regions each
    const struct { quint16 base, mask; const char* prefix; } regions[] = {
        {LE_REGION_DIN, 0x0FFF, "%DIN"},       {LE_REGION_DOUT, 0x0FFF, "%DOUT"},    {LE_REGION_AIN, 0x0FFF, "%AIN"},
        {LE_REGION_AOUT, 0x0FFF, "%AOUT"},   {LE_REGION_BOOL_REG, 0x1FFF, "%B"}, {LE_REGION_INT_REG, 0x1FFF, "%N"},
        {LE_REGION_FLOAT, 0x1FFF, "%F"},     {LE_REGION_CMPLX, 0x0FFF, "%C"},
    };
    for (const auto& region : regions) {
        if ((address & ~region.mask) == region.base) return region.prefix + QString::number(address & region.mask);
    }
    return "constant " + QString::number(address & 0x0FFF);
}

} // namespace LogicElements
