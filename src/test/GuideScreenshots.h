#pragma once

#include <QtCore/QString>

namespace LogicElements {

/// Takes the pictures of the printed guide (docs/guide) and writes the element list that it prints.
/// Returns the exit code of the process.
int captureGuideFigures(const QString& folder);

} // namespace LogicElements
