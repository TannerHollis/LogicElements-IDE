#pragma once

#include <QtCore/QString>

namespace LogicElements {

/// Takes the pictures of the printed guide (docs/guide) and writes the element list that it prints.
/// The website of the guide also shows them in a dark theme. Returns the exit code of the process.
int captureGuideFigures(const QString& folder, const QString& theme = "studio_light");

} // namespace LogicElements
