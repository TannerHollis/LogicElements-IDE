// LogicElements-CLI: the commands of src/commands for scripts and people, and as an MCP server for AI agents.
// LogicElements IDE itself has no window here, and nothing changes its settings.
#include "stdafx.h"
#include "src/commands/CommandLine.h"
#include "src/commands/McpServer.h"
#include "src/settings/AppSettings.h"
#include <QtWidgets/QApplication>
#include <cstdio>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#define dup _dup
#define dup2 _dup2
#define fdopen _fdopen
#define fileno _fileno
#else
#include <unistd.h>
#endif

namespace {

/** Warnings of Qt and of the program go to the errors. The rest would only be noise */
void showMessage(QtMsgType type, const QMessageLogContext&, const QString& message)
{
    if (type != QtDebugMsg && type != QtInfoMsg) std::fprintf(stderr, "%s\n", message.toUtf8().constData());
}

int serve(bool onlyRead)
{
    // Whatever writes to the standard output by mistake would break the protocol, so it goes to the errors instead
    std::FILE* answers = fdopen(dup(fileno(stdout)), "wb");
    dup2(fileno(stderr), fileno(stdout));
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(answers), _O_BINARY);
#endif
    const auto readLine = [](QByteArray& line) {
        std::string text;
        if (!std::getline(std::cin, text)) return false;
        line = QByteArray::fromStdString(text);
        return true;
    };
    const auto write = [answers](const QByteArray& line) {
        std::fwrite(line.constData(), 1, size_t(line.size()), answers);
        std::fflush(answers);
    };
    return McpServer(onlyRead).run(readLine, write);
}

void print(const QString& text, std::FILE* to)
{
    const QByteArray bytes = text.toUtf8();
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), to);
    std::fflush(to);
}

} // namespace

int main(int argc, char* argv[])
{
#ifndef _WIN32
    qputenv("QT_QPA_PLATFORM", "offscreen"); // a server has no display. Windows needs none for a program without windows
#endif
    qInstallMessageHandler(showMessage);
    QApplication app(argc, argv);
    QApplication::setApplicationName("LogicElements-IDE"); // it reads the boards that the user added there
    AppSettings::useReadOnly();

    const QStringList arguments = QApplication::arguments().mid(1);
    if (arguments == QStringList{"mcp"} || arguments == QStringList{"mcp", "--read-only"}) return serve(arguments.size() == 2);

#ifdef _WIN32
    const UINT codePage = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
#endif
    const CommandLineOutput output = runCommandLine(arguments);
    print(output.text, stdout);
    print(output.errors, stderr);
#ifdef _WIN32
    SetConsoleOutputCP(codePage);
#endif
    return output.exitCode;
}
