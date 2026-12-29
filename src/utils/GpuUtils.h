#pragma once

#include <QtCore/QString>
#include <QtCore/QList>
#include <QtCore/QCoreApplication>

struct GpuInfo
{
    QString name;               // e.g. "NVIDIA GeForce RTX 3070 Ti"
    quint64 dedicatedMemory = 0;// Dedicated VRAM in bytes
    quint32 vendorId = 0;       // 0x10DE = NVIDIA, 0x1002 = AMD, 0x8086 = Intel
    quint32 deviceId = 0;
    bool isDedicated = false;   // True if dedicated discrete GPU
    bool isSoftware = false;    // True if software fallback
    int preferenceValue = 2;    // 2 = High Performance, 1 = Power Saving, 0 = Windows Default

    QString formattedDescription(bool includeRecommendation = false) const;
};

class GpuUtils
{
public:
    /** Whether the graphics driver can draw the sheets. Without a driver, as in some virtual machines, Windows only has OpenGL 1.1. */
    static bool hasOpenGl();

    // Enumerate installed physical GPUs on the host system
    static QList<GpuInfo> enumerateGpus();

    // Find the recommended high-performance GPU, if any
    static GpuInfo bestDedicatedGpu();

    // Set Windows DirectX application GPU preference in HKCU\Software\Microsoft\DirectX\UserGpuPreferences
    // preference: 2 = High Performance, 1 = Power Saving, 0 = Remove preference / Default
    static bool setWindowsGpuPreference(const QString& appPath, int preference);

    // Get current Windows DirectX GPU preference for the application
    static int getWindowsGpuPreference(const QString& appPath = QString());
};
