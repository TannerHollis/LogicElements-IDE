#include "stdafx.h"
#include "GpuUtils.h"
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtGui/QOffscreenSurface>
#include <QtGui/QOpenGLContext>
#include <QtGui/QOpenGLFunctions>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dxgi.h>
#pragma comment(lib, "dxgi.lib")
#endif

bool GpuUtils::hasOpenGl()
{
    static const bool has = [] {
        QOpenGLContext context;
        QOffscreenSurface surface;
        surface.create();
        if (!context.create() || !context.makeCurrent(&surface)) return false;
        // What QOpenGLWidget draws with
        const bool enough = context.functions()->hasOpenGLFeature(QOpenGLFunctions::Shaders)
                         && context.functions()->hasOpenGLFeature(QOpenGLFunctions::Framebuffers);
        context.doneCurrent();
        return enough;
    }();
    return has;
}

QString GpuInfo::formattedDescription(bool includeRecommendation) const
{
    QString typeStr = isDedicated ? "Dedicated" : "Integrated";
    QString desc;
    if (dedicatedMemory > 0) {
        double gb = static_cast<double>(dedicatedMemory) / (1024.0 * 1024.0 * 1024.0);
        desc = QString("%1 (%2, %3 GB VRAM)").arg(name, typeStr).arg(gb, 0, 'f', 1);
    } else {
        desc = QString("%1 (%2)").arg(name, typeStr);
    }

    if (includeRecommendation && isDedicated) {
        desc += " [Recommended]";
    }
    return desc;
}

QList<GpuInfo> GpuUtils::enumerateGpus()
{
    QList<GpuInfo> gpus;

#ifdef Q_OS_WIN
    IDXGIFactory1* pFactory = nullptr;
    HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&pFactory));
    if (SUCCEEDED(hr) && pFactory) {
        UINT index = 0;
        IDXGIAdapter1* pAdapter = nullptr;
        while (pFactory->EnumAdapters1(index, &pAdapter) != DXGI_ERROR_NOT_FOUND) {
            if (pAdapter) {
                DXGI_ADAPTER_DESC1 desc;
                if (SUCCEEDED(pAdapter->GetDesc1(&desc))) {
                    GpuInfo info;
                    info.name = QString::fromWCharArray(desc.Description).trimmed();
                    info.dedicatedMemory = desc.DedicatedVideoMemory;
                    info.vendorId = desc.VendorId;
                    info.deviceId = desc.DeviceId;
                    info.isSoftware = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 ||
                                      info.name.contains("Basic Render", Qt::CaseInsensitive) ||
                                      info.name.contains("Software", Qt::CaseInsensitive);

                    if (!info.isSoftware) {
                        // NVIDIA = 0x10DE, AMD = 0x1002, Intel = 0x8086
                        // Classify as dedicated if NVIDIA, or if VRAM >= 1GB
                        if (info.vendorId == 0x10DE || info.dedicatedMemory >= (1024ULL * 1024ULL * 1024ULL)) {
                            info.isDedicated = true;
                            info.preferenceValue = 2; // High performance
                        } else {
                            info.isDedicated = false;
                            info.preferenceValue = 1; // Power saving
                        }
                        gpus.append(info);
                    }
                }
                pAdapter->Release();
            }
            index++;
        }
        pFactory->Release();
    }
#endif

    // Sort so dedicated GPUs come first, then by VRAM descending
    std::sort(gpus.begin(), gpus.end(), [](const GpuInfo& a, const GpuInfo& b) {
        if (a.isDedicated != b.isDedicated) {
            return a.isDedicated > b.isDedicated;
        }
        return a.dedicatedMemory > b.dedicatedMemory;
    });

    if (gpus.isEmpty()) {
        GpuInfo fallback;
        fallback.name = "Default System Graphics";
        fallback.isDedicated = false;
        fallback.preferenceValue = 0;
        gpus.append(fallback);
    }

    return gpus;
}

GpuInfo GpuUtils::bestDedicatedGpu()
{
    QList<GpuInfo> list = enumerateGpus();
    for (const GpuInfo& g : list) {
        if (g.isDedicated) return g;
    }
    return list.isEmpty() ? GpuInfo() : list.first();
}

bool GpuUtils::setWindowsGpuPreference(const QString& appPath, int preference)
{
#ifdef Q_OS_WIN
    QString targetPath = appPath.isEmpty() ? QCoreApplication::applicationFilePath() : appPath;
    targetPath = QDir::toNativeSeparators(targetPath);
    if (targetPath.isEmpty()) return false;

    HKEY hKey = nullptr;
    LSTATUS status = RegCreateKeyExW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\DirectX\\UserGpuPreferences",
        0, NULL, 0, KEY_SET_VALUE, NULL, &hKey, NULL
    );
    if (status != ERROR_SUCCESS || !hKey) {
        return false;
    }

    std::wstring keyName = targetPath.toStdWString();
    if (preference <= 0) {
        RegDeleteValueW(hKey, keyName.c_str());
    } else {
        std::wstring prefVal = (QString("GpuPreference=%1;").arg(preference)).toStdWString();
        RegSetValueExW(
            hKey,
            keyName.c_str(),
            0,
            REG_SZ,
            reinterpret_cast<const BYTE*>(prefVal.c_str()),
            static_cast<DWORD>((prefVal.size() + 1) * sizeof(wchar_t))
        );
    }
    RegCloseKey(hKey);
    return true;
#else
    Q_UNUSED(appPath);
    Q_UNUSED(preference);
    return false;
#endif
}

int GpuUtils::getWindowsGpuPreference(const QString& appPath)
{
#ifdef Q_OS_WIN
    QString targetPath = appPath.isEmpty() ? QCoreApplication::applicationFilePath() : appPath;
    targetPath = QDir::toNativeSeparators(targetPath);
    if (targetPath.isEmpty()) return 0;

    HKEY hKey = nullptr;
    LSTATUS status = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\DirectX\\UserGpuPreferences",
        0, KEY_QUERY_VALUE, &hKey
    );
    if (status != ERROR_SUCCESS || !hKey) {
        return 0;
    }

    std::wstring keyName = targetPath.toStdWString();
    wchar_t buffer[512] = {0};
    DWORD bufSize = sizeof(buffer);
    DWORD type = 0;
    status = RegQueryValueExW(hKey, keyName.c_str(), NULL, &type, reinterpret_cast<LPBYTE>(buffer), &bufSize);
    RegCloseKey(hKey);

    if (status == ERROR_SUCCESS) {
        QString val = QString::fromWCharArray(buffer);
        if (val.contains("GpuPreference=2")) return 2;
        if (val.contains("GpuPreference=1")) return 1;
    }
    return 0;
#else
    Q_UNUSED(appPath);
    return 0;
#endif
}
