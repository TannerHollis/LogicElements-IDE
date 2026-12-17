#pragma once

#include <QtCore/QString>

namespace LogicElements {

/// Draw the pictures of the documentation, each in a light and a dark theme, and save them in `folder`. Run with a folder for
/// settings of its own (LOGICELEMENTS_USER_DIR), so that the settings of the user stay as they are. Returns 0 if it worked.
int captureDocScreenshots(const QString& folder);

} // namespace LogicElements
