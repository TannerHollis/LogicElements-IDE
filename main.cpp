#include "stdafx.h"
#include "LogicElementsIDE.h"
#include "src/controllers/ProjectManager.h"
#include "src/test/DocScreenshots.h"
#include "src/test/GuideScreenshots.h"
#include "src/test/SelfTest.h"
#include "src/widgets/TitleBar.h"
#include "src/settings/AppSettings.h"
#include <QtWidgets/QApplication>
#include <QtGui/QSurfaceFormat>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <iostream>

static bool s_isTestMode = false;

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

static LONG WINAPI unhandledCrashFilter(EXCEPTION_POINTERS* ep)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    char dumpPath[MAX_PATH];
    sprintf_s(dumpPath, "crash_%04d%02d%02d_%02d%02d%02d.dmp",
              st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    HANDLE hFile = CreateFileA(dumpPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei;
        mei.ThreadId = GetCurrentThreadId();
        mei.ExceptionPointers = ep;
        mei.ClientPointers = FALSE;
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal, &mei, NULL, NULL);
        CloseHandle(hFile);
    }

    char msg[1024];
    sprintf_s(msg,
              "LogicElements IDE encountered an unhandled exception:\n\n"
              "  Exception Code: 0x%08lX\n"
              "  Fault Address:  0x%p\n\n"
              "A crash minidump has been saved to:\n  %s\n\n"
              "You can open this .dmp file in Visual Studio to view the exact call stack.",
              ep->ExceptionRecord->ExceptionCode,
              ep->ExceptionRecord->ExceptionAddress,
              dumpPath);

    if (s_isTestMode) {
        std::cerr << "\n" << msg << std::endl;
        std::cerr.flush();
    } else {
        MessageBoxA(NULL, msg, "LogicElements IDE - Crash Detected", MB_OK | MB_ICONERROR);
    }

    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

int main(int argc, char *argv[])
{
#ifdef _WIN32
    SetUnhandledExceptionFilter(unhandledCrashFilter);
#endif

    // Configure standard surface format for hardware accelerated viewports (QOpenGLWidget)
    QSurfaceFormat defaultFmt = QSurfaceFormat::defaultFormat();
    defaultFmt.setDepthBufferSize(24);
    defaultFmt.setStencilBufferSize(8);
    defaultFmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(defaultFmt);

    for (int i = 1; i < argc; ++i) {
        if (QString(argv[i]) == "--test" || QString(argv[i]) == "-t" || QString(argv[i]) == "--self-test") {
            s_isTestMode = true;
            LogicElementsIDE::setAutoLoadLastProject(false);
#ifdef _WIN32
            HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
            if (!hOut || hOut == INVALID_HANDLE_VALUE || GetFileType(hOut) == FILE_TYPE_UNKNOWN) {
                if (AttachConsole(ATTACH_PARENT_PROCESS)) {
                    FILE* fp;
                    freopen_s(&fp, "CONOUT$", "w", stdout);
                    freopen_s(&fp, "CONOUT$", "w", stderr);
                }
            }
#endif
            QApplication app(argc, argv);
            return LogicElements::runSelfTests();
        }
        if (QString(argv[i]) == "--capture-docs" && i + 1 < argc) {
            s_isTestMode = true;
            QApplication app(argc, argv);
            app.setWindowIcon(QIcon(":/LogicElementsIDE/resources/icons/app_icon.svg"));
            return LogicElements::captureDocScreenshots(QString::fromLocal8Bit(argv[i + 1]));
        }
        if (QString(argv[i]) == "--capture-guide" && i + 1 < argc) {
            s_isTestMode = true;
            qputenv("QT_SCALE_FACTOR", "2"); // sharp enough to print
            QApplication app(argc, argv);
            app.setWindowIcon(QIcon(":/LogicElementsIDE/resources/icons/app_icon.svg"));
            return LogicElements::captureGuideFigures(QString::fromLocal8Bit(argv[i + 1]), i + 2 < argc ? argv[i + 2] : "studio_light");
        }
    }

    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/LogicElementsIDE/resources/icons/app_icon.svg"));
    AppSettings::migrateFromOldName();
    TitleBar::installForDialogs();
    LogicElementsIDE window;

    // If a project file was provided as command line argument, open it
    bool opened = false;
    for (int i = 1; i < argc; ++i) {
        QString arg = QString::fromLocal8Bit(argv[i]);
        if (!arg.startsWith("-") && QFile::exists(arg)) {
            opened = window.openProjectFile(arg);
            break;
        }
    }

    window.show();
    // Without a project, start with the questions that set one up. Cancel leaves the empty one.
    if (!opened && window.startedEmpty()) QMetaObject::invokeMethod(window.projectManager(), &ProjectManager::runNewProjectWizard, Qt::QueuedConnection);
    return app.exec();
}

