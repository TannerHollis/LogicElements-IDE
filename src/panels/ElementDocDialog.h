#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTextBrowser>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include "../utils/HelpManager.h"

/**
 * @brief Interactive in-app Documentation & Element Reference Browser
 */
class ElementDocDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ElementDocDialog(QWidget* parent = nullptr);
    ~ElementDocDialog();

    void showElement(const QString& typeId);
    void showGuide(const QString& guideName);

public slots:
    void applyTheme(const ThemeColors& theme);

private slots:
    void onSearchTextChanged(const QString& text);
    void onItemSelectionChanged();
    void onOpenExternalClicked();
    void onCopyClicked();
    void onAnchorClicked(const QUrl& link);

private:
    void setupUI();
    void populateNavTree();
    void selectElementInTree(const QString& typeId);
    void selectGuideInTree(const QString& guideName);
    void renderCurrentSelection();
    void scrollToHeadingOrAnchor(const QString& anchor);

    // UI elements
    QLineEdit* m_searchEdit;
    QTreeWidget* m_navTree;
    QTextBrowser* m_docBrowser;
    QLabel* m_breadcrumbLabel;
    QPushButton* m_openExternalBtn;
    QPushButton* m_copyBtn;
    QPushButton* m_closeBtn;

    // State
    QString m_currentSelectedType;
    QString m_currentSelectedGuide;
    QString m_currentMarkdownRaw;
};
