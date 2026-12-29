#pragma once

#include "le_compiler.h"
#include <QtCore/QLibrary>
#include <QtCore/QString>
#include <QtCore/QTemporaryDir>
#include <cstddef>
#include <memory>
#include <stdexcept>

/** The compiler can't be used. The text tells the user why, and what to do. */
class CompilerProblem : public std::runtime_error
{
public:
    explicit CompilerProblem(const QString& text) : std::runtime_error(text.toStdString()) {}
    QString text() const { return QString::fromStdString(what()); }
};

/**
 * The compiler of LogicElements, which turns a circuit into the program for the board. It is a library of its own, loaded when it
 * is needed, so that a newer one works without a new IDE. It is the first of these:
 *   1. The file that the user chose in the options
 *   2. le_compiler.dll (lible_compiler.so on Linux) in the folder of the IDE
 *   3. The one inside the IDE
 */
class CompilerLibrary
{
public:
    /** What the compiler reports. A newer one may report more, after what this IDE knows, so there is room for it. */
    struct Output
    {
        le_compile_result_t result{};
        std::byte room[1024]{};
    };

    /** The one to use now. If its file has changed since the last call, it is loaded again. Throws a CompilerProblem. */
    static std::shared_ptr<const CompilerLibrary> current();
    /** Where the one to use now is: a file, or a resource of the program */
    static QString place();
    /** Where it is if the user chose none */
    static QString defaultPlace();
    static QString fileName();

    /** Throws a CompilerProblem */
    explicit CompilerLibrary(const QString& path);
    ~CompilerLibrary();
    CompilerLibrary(const CompilerLibrary&) = delete;
    CompilerLibrary& operator=(const CompilerLibrary&) = delete;

    /** Its name and version, as it says itself */
    QString version() const { return QString::fromUtf8(getVersion()); }
    /** The version, and where it is from */
    QString description() const;

    int compile(const char* circuit, const char* board, const le_compiler_options_t& options, Output& output) const;

    // The functions of le_compiler.h
    decltype(&::le_compile_result_free) freeResult = nullptr;
    decltype(&::le_disassemble_bin) disassemble = nullptr;
    decltype(&::le_compiler_free_buffer) freeBuffer = nullptr;
    decltype(&::le_compiler_sign_container) sign = nullptr;
    decltype(&::le_compiler_keygen) makeKeys = nullptr;

private:
    bool load(const QString& file);

    QString m_path;
    QTemporaryDir m_folder; // of the copy that is loaded: Windows would lock the file itself, and nobody could replace it
    QLibrary m_library;
    decltype(&::le_compile_json_ex) compileJson = nullptr;
    decltype(&::le_compiler_get_version) getVersion = nullptr;
};
