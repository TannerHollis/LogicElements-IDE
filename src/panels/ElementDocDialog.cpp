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
#include <QtCore/QUrl>
#include <QtCore/QFileInfo>

namespace {

// Scales the pictures of the guides smoothly; the text layout alone would drop pixels.
class GuideBrowser : public QTextBrowser
{
public:
    using QTextBrowser::QTextBrowser;

protected:
    QVariant loadResource(int type, const QUrl& name) override
    {
        const QVariant data = QTextBrowser::loadResource(type, name);
        if (type != QTextDocument::ImageResource) return data;
        QImage image = data.typeId() == QMetaType::QByteArray ? QImage::fromData(data.toByteArray()) : data.value<QImage>();
        const int width = qRound(640 * devicePixelRatioF());
        return image.width() > width ? QVariant(image.scaledToWidth(width, Qt::SmoothTransformation)) : data;
    }
};

} // namespace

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

    // Splitter between Navigation tree and Markdown browser
    QSplitter* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(4);

    // Navigation Tree
    m_navTree = new QTreeWidget(splitter);
    m_navTree->setHeaderHidden(true);
    m_navTree->setIndentation(16);
    m_navTree->setRootIsDecorated(true);
    m_navTree->setAnimated(true);
    connect(m_navTree, &QTreeWidget::itemSelectionChanged, this, &ElementDocDialog::onItemSelectionChanged);

    // Markdown Text Browser
    m_docBrowser = new GuideBrowser(splitter);
    m_docBrowser->setOpenExternalLinks(false);
    m_docBrowser->setOpenLinks(false);
    m_docBrowser->setSearchPaths({HelpManager::docsDirectory()}); // for the pictures in the guides
    connect(m_docBrowser, &QTextBrowser::anchorClicked, this, &ElementDocDialog::onAnchorClicked);

    splitter->addWidget(m_navTree);
    splitter->addWidget(m_docBrowser);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    splitter->setSizes(QList<int>() << 280 << 720);

    mainLayout->addWidget(splitter, 1);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &ElementDocDialog::applyTheme);
    applyTheme(theme);
}

void ElementDocDialog::showElement(const QString& typeId)
{
    selectElementInTree(typeId);
}

void ElementDocDialog::showGuide(const QString& guideName)
{
    selectGuideInTree(guideName);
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
            "QTreeWidget::item:hover { background-color: %4; }"
            "QTreeWidget::item:selected { background-color: %5; color: #FFFFFF; font-weight: bold; }"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(), theme.surfaceVariantBg.name(), theme.primaryAccent.name()));
    }

    // 5. Doc Browser
    if (m_docBrowser) {
        m_docBrowser->setStyleSheet(QString(
            "QTextBrowser { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; selection-background-color: %4; selection-color: #FFFFFF; }"
        ).arg(theme.surfaceBg.name(), theme.textPrimary.name(), theme.borderColor.name(), theme.selectionBg.name()));
    }

    // Refresh active content styling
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
