#include "stdafx.h"
#include "CompilerLibrary.h"
#include "../settings/AppSettings.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QMutex>
#include <QtCore/QMutexLocker>

namespace {

struct Loaded
{
    QString path;
    QDateTime changed;
    qint64 size = 0;
    std::shared_ptr<const CompilerLibrary> library;
};

QMutex mutex;

Loaded& loaded()
{
    static Loaded one;
    return one;
}

/** Before Qt ends, because it unloads the library */
void unload()
{
    const QMutexLocker lock(&mutex);
    loaded() = {};
}

} // namespace

QString CompilerLibrary::fileName()
{
#ifdef Q_OS_WIN
    return "le_compiler.dll";
#else
    return "lible_compiler.so";
#endif
}

QString CompilerLibrary::place()
{
    const QString chosen = AppSettings::compilerPath();
    return chosen.isEmpty() ? defaultPlace() : chosen;
}

QString CompilerLibrary::defaultPlace()
{
    if (const QString beside = QDir(QCoreApplication::applicationDirPath()).filePath(fileName()); QFileInfo::exists(beside)) return beside;
    return ":/compiler/" + fileName();
}

std::shared_ptr<const CompilerLibrary> CompilerLibrary::current()
{
    const QMutexLocker lock(&mutex);
    const QString path = place();
    const QFileInfo file(path);
    Loaded& now = loaded();
    if (!now.library || now.path != path || now.changed != file.lastModified() || now.size != file.size()) {
        static const bool registered = [] { qAddPostRoutine(unload); return true; }();
        Q_UNUSED(registered);
        now = {}; // never the last one instead: another compiler may make another program
        now = {path, file.lastModified(), file.size(), std::make_shared<const CompilerLibrary>(path)};
    }
    return now.library;
}

CompilerLibrary::CompilerLibrary(const QString& path)
    : m_path(path)
{
    const QString help = " Choose the compiler in File > Options > General & Storage.";
    const QString shown = QDir::toNativeSeparators(path);
    if (!QFileInfo(path).isFile()) {
        throw CompilerProblem(path.startsWith(":/") ? "This build of the IDE has no compiler inside." + help : QString("The compiler isn't at %1.").arg(shown) + help);
    }

    const QString copy = m_folder.filePath(fileName());
    bool ready = m_folder.isValid() && QFile::copy(path, copy) && QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner) && load(copy);
    // Some computers only run what is in certain folders
    if (!ready && !path.startsWith(":/")) ready = load(QFileInfo(path).absoluteFilePath());
    if (!ready) throw CompilerProblem(QString("The compiler %1 can't be loaded: %2").arg(shown, m_library.errorString()) + help);

    const auto find = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(m_library.resolve(name));
        if (function) return;
        m_library.unload();
        throw CompilerProblem(QString("%1 isn't a compiler that this IDE can use: it has no %2.").arg(shown, name) + help);
    };
    find(compileJson, "le_compile_json_ex");
    find(freeResult, "le_compile_result_free");
    find(disassemble, "le_disassemble_bin");
    find(freeBuffer, "le_compiler_free_buffer");
    find(sign, "le_compiler_sign_container");
    find(makeKeys, "le_compiler_keygen");
    find(getVersion, "le_compiler_get_version");
}

CompilerLibrary::~CompilerLibrary() { m_library.unload(); }

bool CompilerLibrary::load(const QString& file)
{
    m_library.setFileName(file);
    return m_library.load();
}

QString CompilerLibrary::description() const
{
    return QString("%1, %2").arg(version(), m_path.startsWith(":/") ? "built in" : "from " + QDir::toNativeSeparators(m_path));
}

int CompilerLibrary::compile(const char* circuit, const char* board, const le_compiler_options_t& options, Output& output) const
{
    // A newer compiler may know more options, too. Here they are off
    const struct { le_compiler_options_t known; std::byte room[256]; } all{options, {}};
    return compileJson(circuit, board, &all.known, &output.result);
}
