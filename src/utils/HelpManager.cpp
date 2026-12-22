#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "HelpManager.h"
#include "MarkdownRenderer.h"
#include "../panels/ElementDocDialog.h"
#include "../nodes/NodeFactory.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTextStream>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QRegularExpression>
#include <QtWidgets/QApplication>
#include "../styles/ThemeManager.h"

HelpManager* HelpManager::instance()
{
    static HelpManager s_instance;
    return &s_instance;
}

HelpManager::HelpManager()
{
    initializeCatalog();
}

void HelpManager::registerDoc(const ElementDocInfo& doc)
{
    m_catalog[doc.typeId] = doc;
    if (doc.typeId == "OVERCURRENT_51") {
        // Transparent alias
        ElementDocInfo alias = doc;
        alias.typeId = "OVERCURRENT";
        m_catalog["OVERCURRENT"] = alias;
    }
}

bool HelpManager::hasElementInfo(const QString& typeId)
{
    QString key = typeId;
    if (key == "OVERCURRENT") key = "OVERCURRENT_51";
    if (const ElementSpec* spec = ElementSpecs::find(key)) key = spec->type; // also by the node's type, or another name
    return instance()->m_catalog.contains(key);
}

ElementDocInfo HelpManager::getElementInfo(const QString& typeId)
{
    QString key = typeId;
    if (key == "OVERCURRENT") key = "OVERCURRENT_51";
    if (const ElementSpec* spec = ElementSpecs::find(key)) key = spec->type; // also by the node's type, or another name
    if (instance()->m_catalog.contains(key)) {
        return instance()->m_catalog.value(key);
    }

    // Fallback: Generate basic info from NodeFactory if custom node
    ElementDocInfo info;
    info.typeId = typeId;
    info.displayName = typeId;
    info.category = "Custom & Board Elements";
    info.standard = "Custom";
    info.summary = QString("Element %1").arg(typeId);
    info.detailedDescription = "Custom or board-specific peripheral element.";
    info.markdownFile = "CUSTOM_NODES_GUIDE.md";
    return info;
}

QList<ElementDocInfo> HelpManager::getAllElements()
{
    QList<ElementDocInfo> list;
    QSet<QString> seen;
    for (const ElementDocInfo& info : instance()->m_catalog.values()) {
        if (!seen.contains(info.typeId) && info.typeId != "OVERCURRENT") {
            seen.insert(info.typeId);
            list.append(info);
        }
    }
    return list;
}

QStringList HelpManager::getCategories()
{
    QSet<QString> cats;
    for (const ElementDocInfo& info : instance()->m_catalog.values()) {
        cats.insert(info.category);
    }
    QStringList result = cats.values();
    result.sort();
    return result;
}

QList<ElementDocInfo> HelpManager::getElementsByCategory(const QString& category)
{
    QList<ElementDocInfo> list;
    for (const ElementDocInfo& info : instance()->m_catalog.values()) {
        if (info.category == category && info.typeId != "OVERCURRENT") {
            list.append(info);
        }
    }
    return list;
}

QString HelpManager::docsDirectory()
{
    if (!instance()->m_docsDir.isEmpty() && QDir(instance()->m_docsDir).exists()) {
        return instance()->m_docsDir;
    }

    QStringList candidates;
    // 1. Current working directory / docs
    candidates << QDir::currentPath() + "/docs";
    // 2. Application dir / docs
    candidates << QCoreApplication::applicationDirPath() + "/docs";
    // 3. Application dir / ../docs
    candidates << QCoreApplication::applicationDirPath() + "/../docs";
    candidates << QCoreApplication::applicationDirPath() + "/../../docs";
    // 4. Source root docs
    QDir d(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 4; ++i) {
        if (d.exists("docs/ELEMENTS.md")) {
            candidates << d.absoluteFilePath("docs");
            break;
        }
        d.cdUp();
    }

    for (const QString& path : candidates) {
        QFileInfo fi(path + "/ELEMENTS.md");
        if (fi.exists()) {
            instance()->m_docsDir = QDir(path).absolutePath();
            return instance()->m_docsDir;
        }
    }

    // Default to relative "docs"
    instance()->m_docsDir = QDir::currentPath() + "/docs";
    return instance()->m_docsDir;
}

QString HelpManager::getGuideFilePath(const QString& guideFileName)
{
    QString dir = docsDirectory();
    QFileInfo fi(QDir(dir).filePath(guideFileName));
    if (fi.exists()) {
        return fi.absoluteFilePath();
    }
    return QString();
}

QString HelpManager::loadMarkdownFile(const QString& guideFileName)
{
    QString path = getGuideFilePath(guideFileName);
    if (path.isEmpty()) {
        return QString("# Guide Not Found\n\nCould not find document `%1` in `%2`.").arg(guideFileName, docsDirectory());
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString("# Error Reading Guide\n\nCould not open `%1` for reading.").arg(path);
    }

    QTextStream in(&file);
    return in.readAll();
}

QStringList HelpManager::getAvailableGuides()
{
    return QStringList()
        << "GUIDED_TOUR.md"
        << "USER_MANUAL.md"
        << "SHORTCUTS.md"
        << "HDL_EDITOR.md"
        << "HDL_BLOCK_GUIDE.md"
        << "CODE_BLOCK_GUIDE.md"
        << "MODULES_AND_VARIABLES_GUIDE.md"
        << "DSP_AND_PROTECTION_GUIDE.md"
        << "ELEMENTS.md"
        << "COMPILER_GUIDE.md"
        << "PLATFORM_GUIDE.md"
        << "CUSTOM_NODES_GUIDE.md"
        << "COMMUNICATIONS_BOARD_PROFILES.md"
        << "ARCHITECTURE.md";
}

void HelpManager::openDocsFolder()
{
    QString dir = docsDirectory();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void HelpManager::openElementDoc(const QString& typeId, QWidget* parent)
{
    ElementDocDialog* dlg = new ElementDocDialog(parent ? parent : QApplication::activeWindow());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->showElement(typeId);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void HelpManager::openGuide(const QString& guideName, QWidget* parent)
{
    ElementDocDialog* dlg = new ElementDocDialog(parent ? parent : QApplication::activeWindow());
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->showGuide(guideName);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

QString HelpManager::generateRichTooltip(const QString& typeId)
{
    ElementDocInfo info = getElementInfo(typeId);
    return MarkdownRenderer::renderRichTooltip(info);
}

QString HelpManager::generateElementHtml(const ElementDocInfo& info)
{
    return MarkdownRenderer::renderElementHtml(info);
}

QString HelpManager::generateElementHtml(const ElementDocInfo& info, const ThemeColors& theme)
{
    return MarkdownRenderer::renderElementHtml(info, theme);
}

QString HelpManager::markdownToRichHtml(const QString& markdown, const ThemeColors& theme)
{
    return MarkdownRenderer::toRichHtml(markdown, theme);
}

void HelpManager::initializeCatalog()
{
    for (const ElementSpec& spec : ElementSpecs::all()) registerDoc(ElementSpecs::toDoc(spec));
    initializeCatalogProtection();
    initializeCatalogDsp();
    initializeCatalogLogic();
    initializeCatalogMemory();
    initializeCatalogMath();
    initializeCatalogComplex();
    initializeCatalogIo();
}
