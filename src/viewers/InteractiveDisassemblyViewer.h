#pragma once

#include <QtWidgets/QTextBrowser>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QList>
#include <QtCore/QUrl>
#include "../styles/ThemeManager.h"

struct DisasmHighlightRange {
    int start;
    int end;
};

class InteractiveDisassemblyViewer : public QTextBrowser
{
    Q_OBJECT

public:
    explicit InteractiveDisassemblyViewer(QWidget* parent = nullptr);
    ~InteractiveDisassemblyViewer() override = default;

    void setDisassembly(const QString& rawDisasmText, const QMap<QString, QString>& pinAliases = {});
    QString rawDisassembly() const { return m_rawText; }
    const QMap<QString, QList<DisasmHighlightRange>>& highlightRanges() const { return m_highlightRanges; }
    QString activeHoveredRegister() const { return m_activeHoveredReg; }

    void setPlainText(const QString& text);

public slots:
    void applyTheme(const ThemeColors& theme);
    void onAnchorHighlighted(const QUrl& link);

private:
    QString formatDisassemblyHtml(const QString& rawText, const ThemeColors& theme);
    void buildHighlightCache();
    QString resolveAlias(const QString& reg) const;
    void highlightRegister(const QString& reg);

    QString m_rawText;
    QMap<QString, QString> m_aliases;
    QMap<QString, QList<DisasmHighlightRange>> m_highlightRanges;
    ThemeColors m_currentTheme;
    QString m_activeHoveredReg;
};
