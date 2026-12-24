#pragma once

#include <QtCore/QString>

namespace LogicElements {

/** A number of bytes for people to read, in B, kB, MB, or GB. */
inline QString formatBytes(qint64 bytes)
{
    if (bytes < 0) return QString("%1 B").arg(bytes);
    if (bytes < 1024) return QString("%1 B").arg(bytes);
    if (bytes < 1024LL * 1024LL) {
        double kb = bytes / 1024.0;
        if (bytes % 1024 == 0) {
            return QString("%1 kB").arg(static_cast<qint64>(kb));
        }
        return QString("%1 kB").arg(QString::number(kb, 'f', (kb < 10.0 ? 1 : 0)));
    }
    if (bytes < 1024LL * 1024LL * 1024LL) {
        double mb = bytes / (1024.0 * 1024.0);
        if (bytes % (1024 * 1024) == 0) {
            return QString("%1 MB").arg(static_cast<qint64>(mb));
        }
        return QString("%1 MB").arg(QString::number(mb, 'f', (mb < 10.0 ? 2 : 1)));
    }
    double gb = bytes / (1024.0 * 1024.0 * 1024.0);
    return QString("%1 GB").arg(QString::number(gb, 'f', 2));
}

} // namespace LogicElements
