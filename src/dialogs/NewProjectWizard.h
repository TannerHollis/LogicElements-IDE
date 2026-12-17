#pragma once

#include "../boards/BoardProfile.h"
#include <QtWidgets/QDialog>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QStackedWidget;

/** Everything that the wizard asks for a new project. */
struct NewProjectSpec
{
    enum class Start { Blank, Example, Copy };

    BoardProfile board;
    QString boardFile;          // the .leconfig it came from, if one was loaded
    bool keepBoard = false;     // put that file into the user's configs

    QString name;
    QString description;
    QString author;
    QString site;               // customer or site
    QString version = "1.0.0";
    QString folder;

    int scanRateHz = 0;         // 0 runs as fast as it can

    Start start = Start::Blank;
    QString templatePath;       // the example or project to start from

    /** Where the project is saved: the folder, and the name as a file name. */
    QString filePath() const;
    static QString fileNameFor(const QString& name);
};

/**
 * New project: the board, what the project is, how often it runs, and what it starts from.
 * A project made this way knows its board from the start, so the pins are right from the first element.
 */
class NewProjectWizard : public QDialog
{
    Q_OBJECT

public:
    enum Page { BoardPage, ProjectPage, TimingPage, StartPage, SummaryPage, PageCount };

    explicit NewProjectWizard(const QString& folder, QWidget* parent = nullptr);

    NewProjectSpec spec() const;

    /** The examples that come with the IDE */
    static QStringList exampleProjects();

    // For tests
    int page() const;
    bool selectBoard(const QString& name);
    bool addBoardFile(const QString& path); // what Load .leconfig... does after its file dialog
    QListWidget* boardList() const { return m_boardList; }
    QLineEdit* boardSearch() const { return m_boardSearch; }
    QLabel* boardDetails() const { return m_boardDetails; }
    QLineEdit* nameEdit() const { return m_nameEdit; }
    QLineEdit* authorEdit() const { return m_authorEdit; }
    QLineEdit* siteEdit() const { return m_siteEdit; }
    QPlainTextEdit* descriptionEdit() const { return m_descriptionEdit; }
    QLineEdit* folderEdit() const { return m_folderEdit; }
    QLabel* pathLabel() const { return m_pathLabel; }
    QRadioButton* mainsRateButton() const { return m_mainsRate; }
    QComboBox* mainsCombo() const { return m_mains; }
    QSpinBox* samplesSpin() const { return m_samples; }
    QLabel* rateLabel() const { return m_rateLabel; }
    QRadioButton* exampleButton() const { return m_fromExample; }
    QComboBox* exampleCombo() const { return m_examples; }
    QLabel* summaryLabel() const { return m_summary; }
    QPushButton* nextButton() const { return m_next; }
    QPushButton* backButton() const { return m_back; }

public slots:
    void next();
    void back();

private:
    QWidget* makeBoardPage();
    QWidget* makeProjectPage();
    QWidget* makeTimingPage();
    QWidget* makeStartPage();
    QWidget* makeSummaryPage();
    void showPage(int page);
    void addBoard(const BoardProfile& board, const QString& source, const QString& file, bool atTop = false);
    void filterBoards(const QString& text);
    void showBoard();
    void updateProject();
    void updateRate();
    void updateSummary();
    bool pageIsComplete() const;
    const BoardProfile* currentBoard() const;

    struct Entry {
        BoardProfile board;
        QString source; // built in, your configs, or a file
        QString file;
    };
    QList<Entry> m_entries;

    QStackedWidget* m_pages = nullptr;
    QLabel* m_heading = nullptr;
    QLabel* m_steps = nullptr;

    QLineEdit* m_boardSearch = nullptr;
    QListWidget* m_boardList = nullptr;
    QLabel* m_boardDetails = nullptr;
    QCheckBox* m_keepBoard = nullptr;

    QLineEdit* m_nameEdit = nullptr;
    QPlainTextEdit* m_descriptionEdit = nullptr;
    QLineEdit* m_authorEdit = nullptr;
    QLineEdit* m_siteEdit = nullptr;
    QLineEdit* m_versionEdit = nullptr;
    QLineEdit* m_folderEdit = nullptr;
    QLabel* m_pathLabel = nullptr;

    QRadioButton* m_freeRunning = nullptr;
    QRadioButton* m_mainsRate = nullptr;
    QRadioButton* m_fixedRate = nullptr;
    QComboBox* m_mains = nullptr;
    QSpinBox* m_samples = nullptr;
    QSpinBox* m_fixedHz = nullptr;
    QLabel* m_rateLabel = nullptr;

    QRadioButton* m_blank = nullptr;
    QRadioButton* m_fromExample = nullptr;
    QRadioButton* m_fromCopy = nullptr;
    QComboBox* m_examples = nullptr;
    QLineEdit* m_copyEdit = nullptr;

    QLabel* m_summary = nullptr;
    QPushButton* m_back = nullptr;
    QPushButton* m_next = nullptr;
};
