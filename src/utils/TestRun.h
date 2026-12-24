#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QStringList>

/** The self-test runs: ask nothing, open no port, and leave the user's window and project alone */
inline bool isTestRun()
{
    if (!QCoreApplication::instance()) return false;
    const QStringList arguments = QCoreApplication::arguments();
    return arguments.contains("--test") || arguments.contains("-t") || arguments.contains("--self-test");
}
