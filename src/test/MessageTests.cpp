// What the program asks before it throws something away, and the message boxes themselves
#include "stdafx.h"
#include "../../LogicElementsIDE.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../controllers/ModuleWorkspaceController.h"
#include "../controllers/ProjectManager.h"
#include "../dialogs/ApplicationOptionsDialog.h"
#include "../elements/LogicNodes.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../modules/ModuleManager.h"
#include "../modules/ModuleNode.h"
#include "../panels/VariablePanel.h"
#include "../settings/AppSettings.h"
#include "../variables/VariableDefinition.h"
#include "../variables/VariableManager.h"
#include "../widgets/Messages.h"
#include "TestSupport.h"
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QGraphicsItem>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <functional>

namespace LogicElements {

using Messages::Icon;
using Messages::Message;

// Shows the real box, and does this to it. A box that this leaves open is closed, so it can't stop the tests.
static QString inBox(const Message& message, const std::function<void(QMessageBox&)>& action)
{
    const Messages::Responder before = Messages::setResponder({});
    bool done = false;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, [&] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!box) return;
        if (done) box->reject();
        else action(*box);
        done = true;
    });
    poll.start(10);
    const QString answer = Messages::ask(nullptr, message);
    Messages::setResponder(before);
    return answer;
}

/** The box that a message makes */
TEST(MessageBoxes)
{
    Message upload{Icon::Warning, "Upload", "Upload it?", {"Store Only", "Store and Run", "Cancel"}, "Cancel", "To slot 1", "uploadDialog"};
    QString answer = inBox(upload, [](QMessageBox& box) {
        TEST_ASSERT(box.objectName() == "uploadDialog" && box.windowTitle() == "Upload" && box.text() == "Upload it?" && box.informativeText() == "To slot 1",
                    "It has the name, title, text, and details");
        TEST_ASSERT(box.icon() == QMessageBox::Warning && box.buttons().size() == 3, "The icon, and three buttons");
        TEST_ASSERT(box.defaultButton() == box.button(QMessageBox::Cancel) && box.escapeButton() == box.defaultButton(), "Cancel is for Enter and Escape");
        for (QAbstractButton* button : box.buttons()) {
            if (button->text() != "Store and Run") continue;
            TEST_ASSERT(box.buttonRole(button) == QMessageBox::AcceptRole, "A button of its own accepts");
            button->click();
        }
    });
    TEST_ASSERT(answer == "Store and Run", "The answer is the text of the button: " + answer);
    answer = inBox(upload, [](QMessageBox& box) { box.reject(); });
    TEST_ASSERT(answer == "Cancel", "Closing it is the last button: " + answer);

    upload.defaultButton.clear();
    inBox(upload, [](QMessageBox& box) {
        TEST_ASSERT(box.defaultButton() && box.defaultButton()->text() == "Store Only", "Without a default, it's the first button");
        box.reject();
    });

    const struct { Icon icon; QStringList buttons; QMessageBox::Icon boxIcon; QMessageBox::StandardButtons standard; } kinds[] = {
        {Icon::Information, {"OK"}, QMessageBox::Information, QMessageBox::Ok},
        {Icon::Question, {"Yes", "No"}, QMessageBox::Question, QMessageBox::Yes | QMessageBox::No},
        {Icon::Error, {"Save", "Discard", "Cancel"}, QMessageBox::Critical, QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel},
    };
    for (const auto& kind : kinds) {
        answer = inBox({kind.icon, "Title", "Text", kind.buttons}, [&kind](QMessageBox& box) {
            TEST_ASSERT(box.icon() == kind.boxIcon && box.standardButtons() == kind.standard, "The buttons of the system: " + kind.buttons.join(", "));
            box.reject();
        });
        TEST_ASSERT(answer == kind.buttons.last(), "Closed as " + answer);
    }
}

/** What each function asks, and what its answers mean */
TEST(MessageAnswers)
{
    TestAnswers user({"Yes", "No", "Yes", "Cancel", "Save", "Discard", "Cancel"});
    TEST_ASSERT(Messages::askYesNo(nullptr, "T", "Q") && !Messages::askYesNo(nullptr, "T", "Q", "Yes"), "Yes, then No");
    TEST_ASSERT(user.shown()[0].defaultButton == "No" && user.shown()[1].defaultButton == "Yes", "No is the default, unless it's given");
    TEST_ASSERT(Messages::askYesCancel(nullptr, "T", "Q") && !Messages::askYesCancel(nullptr, "T", "Q", Icon::Question), "Yes, then Cancel");
    TEST_ASSERT(user.shown()[2].defaultButton == "Cancel" && user.shown()[2].icon == Icon::Warning && user.shown()[3].icon == Icon::Question,
                "Cancel is the default, and it warns unless it only asks");
    TEST_ASSERT(Messages::askToSave(nullptr, "T", "Q") == Messages::SaveChoice::Save, "Save");
    TEST_ASSERT(Messages::askToSave(nullptr, "T", "Q") == Messages::SaveChoice::Discard, "Discard");
    TEST_ASSERT(Messages::askToSave(nullptr, "T", "Q") == Messages::SaveChoice::Cancel, "Cancel");
    TEST_ASSERT(user.shown().last().defaultButton == "Save", "Save is the default");

    Messages::inform(nullptr, "T", "Text");
    TEST_ASSERT(user.asked().startsWith("Text") && user.shown().last().icon == Icon::Information, "A box with only OK needs no answer");
    Messages::warn(nullptr, "T", "Text");
    TEST_ASSERT(user.shown().last().icon == Icon::Warning, "A warning");
    Messages::error(nullptr, "T", "Text");
    TEST_ASSERT(user.shown().last().icon == Icon::Error, "An error");
    {
        TestAnswers inner({"Yes"});
        TEST_ASSERT(Messages::askYesNo(nullptr, "T", "Q") && inner.shown().size() == 1, "The newest one answers");
    }
    const auto before = user.shown().size();
    Messages::inform(nullptr, "T", "Text");
    TEST_ASSERT(user.shown().size() == before + 1, "And then the one before it again");
}

/** Closing the window, or starting another project, with changes that aren't saved */
TEST(UnsavedChangesAsk)
{
    QTemporaryDir folder;
    const QString path = folder.filePath("unsaved.lep");
    LogicElementsIDE window;
    auto* in = new DigitalInputNode;
    in->setAddress("%DIN0");
    window.currentScene()->addNode(in);
    ProjectModel* project = window.projectModel();
    project->setProjectFilePath(path);
    project->setNewProject(false);
    const auto close = [&window] {
        QCloseEvent event;
        QApplication::sendEvent(&window, &event);
        return event.isAccepted();
    };

    project->setModified(true);
    {
        TestAnswers user({"Cancel"});
        TEST_ASSERT(!close(), "Cancel keeps the window open");
        TEST_ASSERT(user.shown().size() == 1 && user.asked().contains("unsaved changes"), "It asks once: " + user.asked());
        TEST_ASSERT(user.shown().first().defaultButton == "Save" && user.shown().first().buttons.last() == "Cancel", "Enter saves, and Escape cancels");
    }
    {
        TestAnswers user({"Cancel"});
        window.projectManager()->newProject();
        TEST_ASSERT(user.shown().size() == 1 && window.projectModel()->projectFilePath() == path, "Cancel keeps the project, instead of a new one");
        TEST_ASSERT(window.currentScene()->items().contains(in), "And what is on its sheet");
    }
    TEST_ASSERT(project->isModified() && !QFile::exists(path), "Nothing is saved, and the changes are still changes");
    {
        TestAnswers user({"Discard"});
        TEST_ASSERT(close() && user.shown().size() == 1, "Discard closes it");
        TEST_ASSERT(!QFile::exists(path), "Without saving");
    }
    {
        TestAnswers user({"Save"});
        TEST_ASSERT(close() && user.shown().size() == 1, "Save closes it");
        TEST_ASSERT(QFile::exists(path) && !project->isModified(), "After saving");
    }
    {
        TestAnswers user;
        TEST_ASSERT(close() && user.shown().isEmpty(), "Without changes, it doesn't ask");
    }
    project->setProjectFilePath(folder.filePath("no such folder/unsaved.lep"));
    project->setModified(true);
    {
        TestAnswers user({"Save"});
        TEST_ASSERT(!close() && project->isModified(), "If it can't be saved, the window stays open");
    }
}

/** Deleting and renaming a variable in the panel */
TEST(VariablePanelAsks)
{
    ProjectModel project;
    VariableManager* variables = project.variables();
    for (const char* name : {"level", "limit"}) {
        auto* variable = new VariableDefinition;
        variable->setName(name);
        variables->registerVariable(variable);
    }
    VariablePanel panel(variables);
    panel.refreshVariables();
    QTableWidget* table = panel.tableWidget();
    const auto rowOf = [table](const QString& name) {
        for (int row = 0; row < table->rowCount(); ++row) if (table->item(row, 0) && table->item(row, 0)->text() == name) return row;
        return -1;
    };
    TEST_ASSERT(rowOf("level") >= 0 && rowOf("limit") >= 0, "Two variables in the table");
    {
        TestAnswers user;
        table->item(rowOf("level"), 0)->setText("limit");
        TEST_ASSERT(user.shown().size() == 1 && user.asked().contains("already in use"), "A name that is taken is refused: " + user.asked());
        table->item(rowOf("level"), 0)->setText("2nd level");
        TEST_ASSERT(user.shown().size() == 2 && user.asked().contains("not a valid"), "So is one that isn't a name: " + user.asked());
        TEST_ASSERT(rowOf("level") >= 0 && variables->getVariableByName("level"), "And the old one stays");
    }

    table->setCurrentCell(rowOf("level"), 0);
    {
        TestAnswers user({"No"});
        panel.onDeleteVariable();
        TEST_ASSERT(user.asked().contains("'level'") && user.shown().first().defaultButton == "No", "It asks before it deletes, with No as the default");
        TEST_ASSERT(variables->getVariableByName("level") && rowOf("level") >= 0, "No keeps it");
    }
    {
        TestAnswers user({"Yes"});
        panel.onDeleteVariable();
        TEST_ASSERT(!variables->getVariableByName("level") && rowOf("level") < 0, "Yes deletes it");
        TEST_ASSERT(variables->getVariableByName("limit"), "And no other");
    }
}

/** Deleting a module of the project, with and without instances */
TEST(DeleteModuleAsks)
{
    LogicElementsIDE window;
    ProjectModel* project = window.projectModel();
    auto* used = new ModuleDefinition;
    used->setModuleName("Pump");
    project->addModule(used);
    auto* unused = new ModuleDefinition;
    unused->setModuleName("Valve");
    project->addModule(unused);
    const QString usedId = used->moduleId(), unusedId = unused->moduleId();
    for (int i = 0; i < 2; ++i) emit window.currentScene()->nodeRequested("Module:" + usedId, QPointF(i * 300.0, 0));
    TEST_ASSERT(project->countModuleInstances(usedId) == 2, "One module has two instances");

    ModuleWorkspaceController* modules = window.moduleWorkspaceController();
    {
        TestAnswers user({"Cancel"});
        modules->deleteProjectModule(used);
        TEST_ASSERT(user.asked().contains("used by 2 instance(s)") && user.shown().first().icon == Icon::Warning, "It warns how often it's used: " + user.asked());
        TEST_ASSERT(user.shown().first().defaultButton == "Cancel", "Cancel is the default");
        TEST_ASSERT(project->getModule(usedId) == used && project->countModuleInstances(usedId) == 2, "And changes nothing");
    }
    {
        TestAnswers user({"Yes"});
        modules->deleteProjectModule(unused);
        TEST_ASSERT(user.shown().first().icon == Icon::Question && user.asked().contains("'Valve'"), "Without instances, it only asks: " + user.asked());
        TEST_ASSERT(!project->getModule(unusedId) && project->getModule(usedId), "Yes deletes that one");
    }
    {
        TestAnswers user({"Yes"});
        modules->deleteProjectModule(used);
        TEST_ASSERT(!project->getModule(usedId) && project->countModuleInstances(usedId) == 0, "Yes deletes the module and its instances");
        int left = 0;
        for (QGraphicsItem* item : window.currentScene()->items()) left += dynamic_cast<ModuleNode*>(item) != nullptr;
        TEST_ASSERT(left == 0, "From the sheet too");
    }
}

/** My Modules: saving over one, and deleting it from the computer */
TEST(MyModulesAsk)
{
    LogicElementsIDE window;
    auto* module = new ModuleDefinition;
    module->setModuleName("AskFirst");
    window.projectModel()->addModule(module);
    ModuleWorkspaceController* modules = window.moduleWorkspaceController();
    const QString file = QDir(AppSettings::modulesDirectory()).filePath("AskFirst.module.json");
    const auto contents = [&file] {
        QFile f(file);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    {
        TestAnswers user;
        modules->saveModuleToMyModules(module);
        TEST_ASSERT(user.shown().size() == 1 && user.asked().contains("successfully saved") && !contents().isEmpty(), "The first time, it only says that it's saved");
    }
    const QByteArray first = contents();
    module->setDescription("Another one");
    {
        TestAnswers user({"No"});
        modules->saveModuleToMyModules(module);
        TEST_ASSERT(user.shown().size() == 1 && user.asked().contains("overwrite") && contents() == first, "Then it asks, and No keeps the file");
    }
    {
        TestAnswers user({"Yes"});
        modules->saveModuleToMyModules(module);
        TEST_ASSERT(user.shown().size() == 2 && contents().contains("Another one"), "Yes overwrites it");
    }
    ModuleDefinition* mine = ModuleManager::instance()->getModuleByName("AskFirst");
    TEST_ASSERT(mine != nullptr, "It's in My Modules");
    if (!mine) return;
    {
        TestAnswers user({"No"});
        modules->deleteMyModule(mine);
        TEST_ASSERT(user.asked().contains("permanently") && QFile::exists(file) && ModuleManager::instance()->getModuleByName("AskFirst"), "No keeps it there");
    }
    {
        TestAnswers user({"Yes"});
        modules->deleteMyModule(mine);
        TEST_ASSERT(!QFile::exists(file) && !ModuleManager::instance()->getModuleByName("AskFirst"), "Yes deletes it, with its file");
    }
}

/** Deleting every autosave, in Application Options */
TEST(ClearAutosavesAsks)
{
    AppSettings::clearAllAutosaves();
    ApplicationOptionsDialog options;
    {
        TestAnswers user;
        options.onClearAllAutosaves();
        TEST_ASSERT(user.asked().contains("already empty"), "Nothing to delete");
    }
    QFile file(QDir(AppSettings::autosavesDirectory()).filePath("autosave_test.json"));
    TEST_ASSERT(file.open(QIODevice::WriteOnly) && file.write("{}") == 2, "An autosave");
    file.close();
    {
        TestAnswers user({"Cancel"});
        options.onClearAllAutosaves();
        TEST_ASSERT(user.asked().contains("all 1 autosave") && user.shown().first().defaultButton == "Cancel", "It asks: " + user.asked());
        TEST_ASSERT(AppSettings::autosavesCount() == 1, "Cancel keeps it");
    }
    {
        TestAnswers user({"Yes"});
        options.onClearAllAutosaves();
        TEST_ASSERT(AppSettings::autosavesCount() == 0 && user.shown().size() == 2, "Yes deletes it, and says so");
    }
}

} // namespace LogicElements
