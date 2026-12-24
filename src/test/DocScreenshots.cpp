#include "stdafx.h"
#include "DocScreenshots.h"
#include "../../LogicElementsIDE.h"
#include "../boards/ProjectSettingsDialog.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../canvas/NodeGraphicsView.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../dialogs/CodeBlockAssist.h"
#include "../dialogs/CodeBlockEditorDialog.h"
#include "../models/NodeGraph.h"
#include "../nodes/NodeFactory.h"
#include "../serialization/JsonSerializer.h"
#include "../panels/DspFilterDesignerDialog.h"
#include "../panels/ElementDocDialog.h"
#include "../styles/ThemeManager.h"
#include "../widgets/TitleBar.h"
#include "../settings/AppSettings.h"
#include "../controllers/DockLayoutManager.h"
#include "../models/ProjectModel.h"
#include "../nodes/NodeBase.h"
#include <QtWidgets/QWidget>
#include <functional>
#include <iostream>

namespace LogicElements {

namespace {

const char* const kFilterCode =
    "// Low-pass filter with a trip that has to hold for five scans.\n"
    "float smooth(float value, float last) {\n"
    "    return last + 0.2 * (value - last);\n"
    "}\n"
    "\n"
    "reg float level;\n"
    "reg int   over;\n"
    "\n"
    "level = smooth(abs(current), level);\n"
    "over = level > pickup ? min(over + 1, 5) : 0;\n"
    "\n"
    "trip = over >= 5;\n";

void settle(int ms = 250)
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // only exec() does this by itself
    }
}

/// The window and the popups over it, with a thin frame, because Windows does not draw one here.
bool save(QWidget& window, const QString& file)
{
    const double scale = window.devicePixelRatioF();
    QPixmap picture = window.grab();
    QPainter p(&picture);
    const QPoint origin = window.mapToGlobal(QPoint(0, 0));
    for (QWidget* popup : window.findChildren<QWidget*>()) {
        if (popup->isWindow() && popup->isVisible() && popup->windowType() == Qt::ToolTip) {
            p.drawPixmap(popup->mapToGlobal(QPoint(0, 0)) - origin, popup->grab());
        }
    }
    p.setPen(QPen(ThemeManager::instance()->currentTheme().borderColor, 1));
    p.drawRect(QRectF(0, 0, picture.width() / scale - 1, picture.height() / scale - 1));
    p.end();
    const bool ok = picture.save(file);
    std::cout << (ok ? "saved " : "FAILED ") << file.toStdString() << std::endl;
    return ok;
}

void showHidden(QWidget& window)
{
    window.ensurePolished(); // adds the title bar, which hidden dialogs do not get
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    settle();
}

QVariantMap port(const char* name, const char* type) { return {{"name", name}, {"type", type}}; }

} // namespace

int captureDocScreenshots(const QString& folder)
{
    if (!QDir().mkpath(folder)) return 1;
    AppSettings::setHardwareAccelerationEnabled(false);
    LogicElementsIDE::setAutoLoadLastProject(false);
    TitleBar::installForDialogs();
    bool ok = true;

    for (const auto& [theme, suffix] : {std::pair{"studio_light", "light"}, std::pair{"vs_dark", "dark"}}) {
        ThemeManager::instance()->applyTheme(theme);
        const auto file = [&, suffix = suffix](const char* name) { return QDir(folder).filePath(QString("%1-%2.png").arg(name, suffix)); };

        LogicElementsIDE window;
        window.resize(1440, 860);
        showHidden(window);
        const QString example = QFileInfo("examples/Line_Terminal_Protection.lep").absoluteFilePath();
        if (!window.openProjectFile(example)) {
            ProjectModel model;
            JsonSerializer serializer;
            QObject::connect(&serializer, &JsonSerializer::errorOccurred, [](const QString& e) { std::cout << e.toStdString() << std::endl; });
            serializer.loadProjectFromFile(&model, example);
            std::cout << "FAILED to open " << example.toStdString() << std::endl;
            ok = false;
        }
        window.setMaximized(false);
        window.resize(1440, 860);
        settle();
        window.dockLayoutManager()->consoleDock()->hide(); // and with it the tabs behind it
        window.dockLayoutManager()->disasmDock()->hide();
        window.dockLayoutManager()->terminalDock()->hide();
        settle();
        if (auto* scene = window.currentScene(); scene && !scene->views().isEmpty()) {
            scene->clearSelection();
            scene->views().first()->fitInView(scene->itemsBoundingRect().adjusted(-40, -40, 40, 40), Qt::KeepAspectRatio);
        }
        for (NodeBase* node : window.projectModel()->graphs().value(0)->nodes()) {
            if (node->nodeType() == "DIST_21") { // something for the inspector to show
                node->setSelected(true);
                break;
            }
        }
        settle(500);
        ok &= save(window, file("window"));

        {
            CodeBlockEditorDialog editor(kFilterCode, {port("current", "float"), port("pickup", "float")}, {port("trip", "bool")},
                                         &window, "", "", "Filtered trip");
            editor.resize(1080, 640);
            showHidden(editor);
            editor.onValidateCode();
            ok &= save(editor, file("hdl-editor"));

            auto* edit = editor.editor();
            QTextCursor c = edit->textCursor();
            c.setPosition(static_cast<int>(edit->toPlainText().indexOf("min(over")) + 1);
            c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            edit->setTextCursor(c);
            settle(50);
            editor.assist()->complete(true);
            settle();
            ok &= save(editor, file("hdl-completion"));
            editor.assist()->hide();

            edit->setPlainText(QString(kFilterCode).replace("over >= 5;", "over >= 5 && restraint;"));
            editor.onValidateCode();
            settle();
            ok &= save(editor, file("hdl-problems"));
        }
        if (NodeBase* filter = NodeFactory::instance()->createNode("BIQUAD")) {
            DspFilterDesignerDialog designer(filter, 1000.0, &window);
            showHidden(designer);
            settle(400);
            ok &= save(designer, file("filter-designer"));
            delete filter;
        }
        {
            ProjectSettingsDialog settings(window.projectModel(), window.projectModel()->boardProfile(), &window);
            showHidden(settings);
            ok &= save(settings, file("project-settings"));
        }
        {
            ElementDocDialog docs(&window);
            docs.showElement("DIST_21");
            showHidden(docs);
            ok &= save(docs, file("element-reference"));
        }
        {
            ApplicationOptionsDialog options(&window);
            options.tabWidget()->setCurrentIndex(3); // the first page shows a path of this computer
            showHidden(options);
            ok &= save(options, file("options"));
        }
        window.projectModel()->setModified(false);
        window.hide();
    }
    return ok ? 0 : 1;
}

} // namespace LogicElements
