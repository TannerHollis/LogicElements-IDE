#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtWidgets/QWidget>

#include "../styles/ThemeManager.h"

/**
 * @brief Pin documentation item
 */
struct PinDocInfo
{
    QString name;
    QString type;           // "Bool", "Float", "Integer", "Complex Phasor", "Any"
    QString description;
};

/**
 * @brief Configuration parameter documentation item
 */
struct ParamDocInfo
{
    QString name;
    QString type;
    QString defaultValue;
    QString description;
};

/**
 * @brief Comprehensive element reference specification
 */
struct ElementDocInfo
{
    QString typeId;
    QString displayName;
    QString category;
    QString standard;        // e.g., "ANSI 51", "IEC 61131-3", "ANSI 87", "DSP"
    QString summary;
    QString detailedDescription;
    QString formulaOrTiming;
    QList<PinDocInfo> inputs;
    QList<PinDocInfo> outputs;
    QList<ParamDocInfo> parameters;
    QString markdownFile;    // e.g. "ELEMENTS.md"
    QString markdownAnchor;  // Heading anchor inside file
    QString exampleJson;
    QString exampleDisasm;
};

/**
 * @brief Central Help & Documentation Manager for LogicElementsStudio
 *
 * Provides:
 * - High-density, rich HTML tooltips for canvas nodes and palette items
 * - Comprehensive element reference catalog
 * - Markdown guides locator and loader
 * - Seamless integration with ElementDocDialog and external documentation viewers
 */
class HelpManager
{
public:
    static HelpManager* instance();

    // Tooltip generation
    static QString generateRichTooltip(const QString& typeId);

    // Dialog & viewer launchers
    static void openElementDoc(const QString& typeId, QWidget* parent = nullptr);
    static void openGuide(const QString& guideName, QWidget* parent = nullptr);
    static void openDocsFolder();

    // Query & metadata access
    static bool hasElementInfo(const QString& typeId);
    static ElementDocInfo getElementInfo(const QString& typeId);
    static QList<ElementDocInfo> getAllElements();
    static QStringList getCategories();
    static QList<ElementDocInfo> getElementsByCategory(const QString& category);

    // Guide and documentation file resolution
    static QString docsDirectory();
    static QString getGuideFilePath(const QString& guideFileName);
    static QString loadMarkdownFile(const QString& guideFileName);
    static QStringList getAvailableGuides();

    // Formatted element documentation page
    static QString generateElementHtml(const ElementDocInfo& info, const ThemeColors& theme);
    static QString generateElementHtml(const ElementDocInfo& info);

    // Markdown-to-HTML conversion with theme-aware styling and anchor support
    static QString markdownToRichHtml(const QString& markdown, const ThemeColors& theme);

private:
    HelpManager();
    void initializeCatalog();
    void initializeCatalogDspProt();
    void initializeCatalogProtection();
    void initializeCatalogDsp();
    void initializeCatalogLogic();
    void initializeCatalogMemory();
    void initializeCatalogMath();
    void initializeCatalogComplex();
    void initializeCatalogIo();
    void registerDoc(const ElementDocInfo& doc);

    QMap<QString, ElementDocInfo> m_catalog;
    QString m_docsDir;
};
