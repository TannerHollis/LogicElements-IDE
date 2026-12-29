#include "stdafx.h"
#include "ElementDocDialog.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QTextBrowser>
#include <QtWidgets/QScrollBar>
#include <QtGui/QTextDocument>
#include <QtGui/QTextBlock>
#include <QtGui/QAbstractTextDocumentLayout>
#include <QtGui/QDesktopServices>
#include <QtCore/QUrl>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>
#include <QtCore/QRegularExpression>
#include <functional>

void ElementDocDialog::populateNavTree()
{
    m_navTree->clear();

    const auto& theme = ThemeManager::instance()->currentTheme();

    struct GuideDef {
        QString file;
        QString title;
    };

    // Helper to add guide group
    auto addGuideGroup = [this, &theme](const QString& title, const QList<GuideDef>& guideList) {
        QTreeWidgetItem* root = new QTreeWidgetItem(m_navTree);
        root->setText(0, title);
        root->setFont(0, QFont("Segoe UI", 10, QFont::Bold));
        root->setForeground(0, theme.textPrimary);

        for (const auto& g : guideList) {
            QTreeWidgetItem* item = new QTreeWidgetItem(root);
            item->setText(0, g.title);
            item->setToolTip(0, g.title);
            item->setData(0, Qt::UserRole, "guide");
            item->setData(0, Qt::UserRole + 1, g.file);
            item->setForeground(0, theme.textSecondary);
        }
        return root;
    };

    // 1. User Manuals & Getting Started
    addGuideGroup("User Manuals and Getting Started", {
        {"GUIDED_TOUR.md", "Guided Tour"},
        {"USER_MANUAL.md", "User Manual and Getting Started Guide"},
        {"SHORTCUTS.md", "Keyboard Shortcuts"},
        {"HDL_EDITOR.md", "The HDL Editor"},
        {"MODULES_AND_VARIABLES_GUIDE.md", "Hierarchical Modules and Variables Guide"},
        {"HDL_BLOCK_GUIDE.md", "LogicElements HDL Block Guide"},
        {"CODE_BLOCK_GUIDE.md", "C-Style Code Block User Guide (Legacy Alias)"}
    });

    // 2. Engineering & Protection Guides
    addGuideGroup("Engineering and Protection Guides", {
        {"DSP_AND_PROTECTION_GUIDE.md", "DSP and Electrical Protection Guide"},
        {"ELEMENTS.md", "Element Reference Catalog"}
    });

    // 3. System & Hardware Specifications
    addGuideGroup("System and Platform Specifications", {
        {"COMPILER_GUIDE.md", "Compiler and Virtual Machine Guide"},
        {"PLATFORM_GUIDE.md", "Platform and Hardware Specifications"},
        {"CUSTOM_NODES_GUIDE.md", "Custom Nodes Architecture Guide"},
        {"COMMUNICATIONS_BOARD_PROFILES.md", "Board Profiles and Communications Guide"},
        {"ARCHITECTURE.md", "System Architecture"},
        {"LICENSES.md", "Licenses"}
    });

    // 4. Elements Catalog Section
    QTreeWidgetItem* elementsRoot = new QTreeWidgetItem(m_navTree);
    elementsRoot->setText(0, "Elements Catalog");
    elementsRoot->setFont(0, QFont("Segoe UI", 10, QFont::Bold));
    elementsRoot->setForeground(0, theme.textPrimary);

    QStringList categories = HelpManager::getCategories();
    for (const QString& cat : categories) {
        QList<ElementDocInfo> elems = HelpManager::getElementsByCategory(cat);
        if (elems.isEmpty()) continue;

        QTreeWidgetItem* catItem = new QTreeWidgetItem(elementsRoot);
        catItem->setText(0, QString("%1 (%2)").arg(cat).arg(elems.size()));
        catItem->setData(0, Qt::UserRole, "category");
        catItem->setFont(0, QFont("Segoe UI", 9, QFont::Bold));
        catItem->setForeground(0, theme.textPrimary);

        for (const ElementDocInfo& info : elems) {
            QTreeWidgetItem* elemItem = new QTreeWidgetItem(catItem);
            QString label = info.displayName;
            if (!info.standard.isEmpty()) {
                label = QString("%1 [%2]").arg(info.displayName, info.standard);
            }
            elemItem->setText(0, label);
            elemItem->setToolTip(0, QString("%1 (%2)\n%3").arg(info.displayName, info.typeId, info.summary));
            elemItem->setData(0, Qt::UserRole, "element");
            elemItem->setData(0, Qt::UserRole + 1, info.typeId);
            elemItem->setForeground(0, theme.textSecondary);
        }
    }

    m_navTree->expandAll();
}

void ElementDocDialog::selectElementInTree(const QString& typeId)
{
    QString lookup = typeId;
    if (lookup == "OVERCURRENT") lookup = "OVERCURRENT_51";

    std::function<bool(QTreeWidgetItem*)> search = [&](QTreeWidgetItem* item) -> bool {
        if (item->data(0, Qt::UserRole).toString() == "element" &&
            item->data(0, Qt::UserRole + 1).toString().compare(lookup, Qt::CaseInsensitive) == 0) {
            m_navTree->setCurrentItem(item);
            return true;
        }
        for (int i = 0; i < item->childCount(); ++i) {
            if (search(item->child(i))) return true;
        }
        return false;
    };

    for (int i = 0; i < m_navTree->topLevelItemCount(); ++i) {
        if (search(m_navTree->topLevelItem(i))) return;
    }

    // Fallback: render directly if not in tree
    m_currentSelectedType = lookup;
    m_currentSelectedGuide.clear();
    renderCurrentSelection();
}

void ElementDocDialog::selectGuideInTree(const QString& guideName)
{
    std::function<bool(QTreeWidgetItem*)> search = [&](QTreeWidgetItem* item) -> bool {
        if (item->data(0, Qt::UserRole).toString() == "guide" &&
            item->data(0, Qt::UserRole + 1).toString().compare(guideName, Qt::CaseInsensitive) == 0) {
            m_navTree->setCurrentItem(item);
            return true;
        }
        for (int i = 0; i < item->childCount(); ++i) {
            if (search(item->child(i))) return true;
        }
        return false;
    };

    for (int i = 0; i < m_navTree->topLevelItemCount(); ++i) {
        if (search(m_navTree->topLevelItem(i))) return;
    }

    m_currentSelectedGuide = guideName;
    m_currentSelectedType.clear();
    renderCurrentSelection();
}

void ElementDocDialog::onItemSelectionChanged()
{
    QTreeWidgetItem* item = m_navTree->currentItem();
    if (!item) return;

    QString role = item->data(0, Qt::UserRole).toString();
    if (role == "element") {
        m_currentSelectedType = item->data(0, Qt::UserRole + 1).toString();
        m_currentSelectedGuide.clear();
        renderCurrentSelection();
    } else if (role == "guide") {
        m_currentSelectedGuide = item->data(0, Qt::UserRole + 1).toString();
        m_currentSelectedType.clear();
        renderCurrentSelection();
    }
}

void ElementDocDialog::onSearchTextChanged(const QString& text)
{
    QString query = text.trimmed().toLower();

    std::function<bool(QTreeWidgetItem*)> filterItem = [&](QTreeWidgetItem* item) -> bool {
        bool anyChildVisible = false;
        for (int i = 0; i < item->childCount(); ++i) {
            if (filterItem(item->child(i))) {
                anyChildVisible = true;
            }
        }

        QString itemText = item->text(0).toLower();
        QString typeId = item->data(0, Qt::UserRole + 1).toString().toLower();
        bool selfMatches = query.isEmpty() || itemText.contains(query) || typeId.contains(query);

        bool isVisible = anyChildVisible || (item->childCount() == 0 && selfMatches);
        item->setHidden(!isVisible);
        if (isVisible && !query.isEmpty() && anyChildVisible) {
            item->setExpanded(true);
        }
        return isVisible;
    };

    for (int i = 0; i < m_navTree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* top = m_navTree->topLevelItem(i);
        filterItem(top);
    }
}

void ElementDocDialog::onAnchorClicked(const QUrl& link)
{
    QString linkStr = link.toString();
    QString scheme = link.scheme();
    QString path = link.path();
    QString fragment = link.fragment();

    // 1. External web and mail links
    if (scheme.startsWith("http") || scheme == "https" || scheme == "mailto") {
        QDesktopServices::openUrl(link);
        return;
    }

    // 2. Element reference links (e.g. doc:ADD, element:ADD)
    if (linkStr.startsWith("doc:")) {
        showElement(linkStr.mid(4));
        return;
    }
    if (linkStr.startsWith("element:")) {
        showElement(linkStr.mid(8));
        return;
    }

    // 3. Guide markdown file links (e.g. MODULES_AND_VARIABLES_GUIDE.md, ../PLATFORM_GUIDE.md#section)
    QString targetFile;
    if (!path.isEmpty()) {
        targetFile = QFileInfo(path).fileName();
    } else if (linkStr.contains(".md", Qt::CaseInsensitive)) {
        QString beforeHash = linkStr.section('#', 0, 0);
        targetFile = QFileInfo(beforeHash).fileName();
        if (fragment.isEmpty() && linkStr.contains('#')) {
            fragment = linkStr.section('#', 1);
        }
    }

    if (!targetFile.isEmpty() && targetFile.endsWith(".md", Qt::CaseInsensitive)) {
        bool switchGuide = (targetFile.compare(m_currentSelectedGuide, Qt::CaseInsensitive) != 0);
        if (switchGuide) {
            showGuide(targetFile);
        }
        if (!fragment.isEmpty()) {
            QTimer::singleShot(60, this, [this, fragment]() {
                scrollToHeadingOrAnchor(fragment);
            });
        }
        return;
    }

    // The text of a license, such as licenses/GPL-3.0.txt
    if (scheme.isEmpty() && path.endsWith(".txt")) {
        showGuide(path);
        return;
    }

    // 4. Local file links
    if (scheme == "file") {
        QDesktopServices::openUrl(link);
        return;
    }

    // 5. Document internal anchor links (e.g. #section or fragment)
    if (!fragment.isEmpty()) {
        scrollToHeadingOrAnchor(fragment);
        return;
    }

    // 6. Element type fallback
    if (HelpManager::hasElementInfo(linkStr)) {
        showElement(linkStr);
        return;
    }

    // 7. Fallback anchor
    if (!linkStr.isEmpty()) {
        QString candidate = linkStr.startsWith('#') ? linkStr.mid(1) : linkStr;
        scrollToHeadingOrAnchor(candidate);
    }
}

void ElementDocDialog::scrollToHeadingOrAnchor(const QString& rawAnchor)
{
    if (rawAnchor.isEmpty() || !m_docBrowser) return;

    QString cleanAnchor = rawAnchor;
    if (cleanAnchor.startsWith('#')) cleanAnchor = cleanAnchor.mid(1);

    // 1. Attempt Qt's native anchor scroll
    m_docBrowser->scrollToAnchor(cleanAnchor);

    // 2. Fallback heading search across blocks in document
    auto toSlug = [](const QString& text) -> QString {
        QString s = text.trimmed().toLower();
        QString res;
        for (QChar c : s) {
            if (c.isLetterOrNumber()) {
                res.append(c);
            } else if (c == ' ' || c == '-' || c == '_') {
                res.append('-');
            }
        }
        return res;
    };

    QString targetSlug = toSlug(cleanAnchor);
    QString strippedTarget = targetSlug;
    static const QRegularExpression leadNumRe(R"(^[\d\.\-]+)");
    strippedTarget.remove(leadNumRe);

    QTextDocument* doc = m_docBrowser->document();
    if (!doc) return;

    for (QTextBlock block = doc->begin(); block != doc->end(); block = block.next()) {
        QString bText = block.text().trimmed();
        if (bText.isEmpty()) continue;

        QString bSlug = toSlug(bText);
        QString bStripped = bSlug;
        bStripped.remove(leadNumRe);

        bool match = false;
        if (bSlug == targetSlug || (!strippedTarget.isEmpty() && bStripped == strippedTarget)) {
            match = true;
        } else if (!targetSlug.isEmpty() && (bSlug.contains(targetSlug) || targetSlug.contains(bSlug))) {
            match = true;
        } else if (!strippedTarget.isEmpty() && (bStripped.contains(strippedTarget) || strippedTarget.contains(bStripped))) {
            match = true;
        }

        if (match) {
            QTextCursor cursor(block);
            m_docBrowser->setTextCursor(cursor);
            int y = qRound(doc->documentLayout()->blockBoundingRect(block).top());
            m_docBrowser->verticalScrollBar()->setValue(y);
            return;
        }
    }
}
