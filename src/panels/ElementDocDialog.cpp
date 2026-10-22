#include "stdafx.h"
#include "ElementDocDialog.h"
#include "../nodes/NodeFactory.h"
#include "../styles/ThemeManager.h"
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QApplication>
#include <QtGui/QClipboard>
#include <QtGui/QDesktopServices>
#include <QtGui/QTextBlock>
#include <QtGui/QAbstractTextDocumentLayout>
#include <QtWidgets/QScrollBar>
#include <QtCore/QUrl>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>
#include <QtCore/QRegularExpression>

ElementDocDialog::ElementDocDialog(QWidget* parent)
    : QDialog(parent)
    , m_searchEdit(nullptr)
    , m_navTree(nullptr)
    , m_docBrowser(nullptr)
    , m_breadcrumbLabel(nullptr)
    , m_openExternalBtn(nullptr)
    , m_copyBtn(nullptr)
    , m_closeBtn(nullptr)
{
    setWindowTitle("LogicElements Documentation & Element Reference");
    resize(1000, 700);
    setupUI();
    populateNavTree();
    selectGuideInTree("USER_MANUAL.md");
}

ElementDocDialog::~ElementDocDialog()
{
}

void ElementDocDialog::setupUI()
{
    const auto& theme = ThemeManager::instance()->currentTheme();

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    // Top action bar
    QHBoxLayout* topBar = new QHBoxLayout();
    topBar->setSpacing(10);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Search elements, pins, parameters, or guides (e.g. 51, PID, LPF, timer)...");
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &ElementDocDialog::onSearchTextChanged);
    topBar->addWidget(m_searchEdit, 2);

    m_breadcrumbLabel = new QLabel("Documentation", this);
    m_breadcrumbLabel->setStyleSheet(QString("color: %1; font-size: 12px; font-weight: bold;").arg(theme.textSecondary.name()));
    topBar->addWidget(m_breadcrumbLabel, 3);

    m_openExternalBtn = new QPushButton("Open Guide Externally", this);
    m_openExternalBtn->setToolTip("Open the current markdown guide in your default system markdown viewer or browser");
    connect(m_openExternalBtn, &QPushButton::clicked, this, &ElementDocDialog::onOpenExternalClicked);
    topBar->addWidget(m_openExternalBtn);

    m_copyBtn = new QPushButton("Copy Text", this);
    m_copyBtn->setToolTip("Copy the active document text to clipboard");
    connect(m_copyBtn, &QPushButton::clicked, this, &ElementDocDialog::onCopyClicked);
    topBar->addWidget(m_copyBtn);

    m_closeBtn = new QPushButton("Close", this);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    topBar->addWidget(m_closeBtn);

    mainLayout->addLayout(topBar);

    // Main Splitter: Tree (left) + Browser (right)
    QSplitter* splitter = new QSplitter(Qt::Horizontal, this);

    m_navTree = new QTreeWidget(splitter);
    m_navTree->setHeaderHidden(true);
    m_navTree->setRootIsDecorated(true);
    m_navTree->setAnimated(true);
    connect(m_navTree, &QTreeWidget::itemSelectionChanged, this, &ElementDocDialog::onItemSelectionChanged);

    m_docBrowser = new QTextBrowser(splitter);
    m_docBrowser->setOpenExternalLinks(false);
    connect(m_docBrowser, &QTextBrowser::anchorClicked, this, &ElementDocDialog::onAnchorClicked);

    QFont docFont("Segoe UI", 10);
    docFont.setStyleHint(QFont::SansSerif);
    m_docBrowser->setFont(docFont);
    m_docBrowser->document()->setDefaultFont(docFont);

    splitter->addWidget(m_navTree);
    splitter->addWidget(m_docBrowser);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    splitter->setSizes(QList<int>() << 340 << 660);

    mainLayout->addWidget(splitter, 1);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &ElementDocDialog::applyTheme);
    applyTheme(theme);
}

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
        {"USER_MANUAL.md", "User Manual and Getting Started Guide"},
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
        {"ARCHITECTURE.md", "System Architecture"}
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

void ElementDocDialog::showElement(const QString& typeId)
{
    selectElementInTree(typeId);
}

void ElementDocDialog::showGuide(const QString& guideName)
{
    selectGuideInTree(guideName);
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

void ElementDocDialog::applyTheme(const ThemeColors& theme)
{
    // 1. Breadcrumb label
    if (m_breadcrumbLabel) {
        m_breadcrumbLabel->setStyleSheet(QString("color: %1; font-size: 12px; font-weight: bold;").arg(theme.textSecondary.name()));
    }

    // 2. Buttons
    QString btnStyle = QString(
        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; padding: 5px 12px; border-radius: 3px; font-size: 12px; }"
        "QPushButton:hover { background-color: %4; }"
    ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(), theme.surfaceVariantBg.name());

    if (m_openExternalBtn) m_openExternalBtn->setStyleSheet(btnStyle);
    if (m_copyBtn) m_copyBtn->setStyleSheet(btnStyle);
    if (m_closeBtn) m_closeBtn->setStyleSheet(btnStyle);

    // 3. Search Edit
    if (m_searchEdit) {
        m_searchEdit->setStyleSheet(QString(
            "QLineEdit { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 5px 8px; font-size: 12px; }"
            "QLineEdit:focus { border: 1px solid %4; }"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(), theme.primaryAccent.name()));
    }

    // 4. Nav Tree
    if (m_navTree) {
        m_navTree->setStyleSheet(QString(
            "QTreeWidget { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 4px; }"
            "QTreeWidget::item { padding: 4px 2px; border-radius: 3px; }"
            "QTreeWidget::item:selected { background-color: %4; color: %5; }"
            "QTreeWidget::item:hover:!selected { background-color: %6; }"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(),
              theme.primaryAccent.name(), (theme.primaryAccent.lightness() > 140) ? "#000000" : "#FFFFFF",
              theme.surfaceVariantBg.name()));

        std::function<void(QTreeWidgetItem*)> updateTreeColors = [&](QTreeWidgetItem* item) {
            QString role = item->data(0, Qt::UserRole).toString();
            if (role.isEmpty() || role == "category") {
                item->setForeground(0, theme.textPrimary);
            } else {
                item->setForeground(0, theme.textSecondary);
            }
            for (int i = 0; i < item->childCount(); ++i) {
                updateTreeColors(item->child(i));
            }
        };
        for (int i = 0; i < m_navTree->topLevelItemCount(); ++i) {
            updateTreeColors(m_navTree->topLevelItem(i));
        }
    }

    // 5. Document Browser
    if (m_docBrowser) {
        m_docBrowser->setStyleSheet(QString(
            "QTextBrowser {"
            "  background-color: %1;"
            "  color: %2;"
            "  border: 1px solid %3;"
            "  border-radius: 6px;"
            "  font-family: 'Segoe UI', -apple-system, BlinkMacSystemFont, Roboto, sans-serif;"
            "  font-size: 13.5px;"
            "  selection-background-color: %4;"
            "  selection-color: %5;"
            "}"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(),
              theme.primaryAccent.name(), (theme.primaryAccent.lightness() > 140) ? "#000000" : "#FFFFFF"));
    }

    // 6. Dialog background
    setStyleSheet(QString("QDialog { background-color: %1; color: %2; }").arg(theme.windowBg.name(), theme.textPrimary.name()));

    // 7. Re-render active document
    renderCurrentSelection();
}

void ElementDocDialog::renderCurrentSelection()
{
    const auto& theme = ThemeManager::instance()->currentTheme();
    if (!m_currentSelectedType.isEmpty()) {
        ElementDocInfo info = HelpManager::getElementInfo(m_currentSelectedType);
        m_breadcrumbLabel->setText(QString("Elements > %1 > %2").arg(info.category, info.displayName));
        m_currentMarkdownRaw = info.summary + "\n\n" + info.detailedDescription;
        m_docBrowser->setHtml(HelpManager::generateElementHtml(info, theme));
    } else if (!m_currentSelectedGuide.isEmpty()) {
        m_breadcrumbLabel->setText(QString("Guides > %1").arg(m_currentSelectedGuide));
        m_currentMarkdownRaw = HelpManager::loadMarkdownFile(m_currentSelectedGuide);
        m_docBrowser->setHtml(HelpManager::markdownToRichHtml(m_currentMarkdownRaw, theme));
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

void ElementDocDialog::onOpenExternalClicked()
{
    QString file = m_currentSelectedGuide;
    if (file.isEmpty() && !m_currentSelectedType.isEmpty()) {
        ElementDocInfo info = HelpManager::getElementInfo(m_currentSelectedType);
        file = info.markdownFile.isEmpty() ? "ELEMENTS.md" : info.markdownFile;
    }
    if (file.isEmpty()) file = "ELEMENTS.md";

    QString path = HelpManager::getGuideFilePath(file);
    if (!path.isEmpty()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
}

void ElementDocDialog::onCopyClicked()
{
    if (!m_currentMarkdownRaw.isEmpty()) {
        QApplication::clipboard()->setText(m_currentMarkdownRaw);
    } else {
        QApplication::clipboard()->setText(m_docBrowser->toPlainText());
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
