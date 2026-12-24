#include "stdafx.h"
#include "NewProjectWizard.h"
#include "../utils/FormatBytes.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QVBoxLayout>

namespace {

/// A row of the board list: the name, and under it what the board has. The style sized these rows for less than their two
/// lines, so that a row covered half of the one above it, and nothing separated one board from the next.
class BoardRow : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        const int lines = static_cast<int>(index.data().toString().count('\n')) + 1;
        size.setHeight(std::max(size.height(), lines * QFontMetrics(option.font, option.widget).lineSpacing() + 2 * kAbove));
        return size;
    }

private:
    static constexpr int kAbove = 8; // room above and below the text of a row
};
const char* const kLastBoard = "newProject/board";

QLabel* muted(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "muted");
    label->setWordWrap(true);
    return label;
}

QString plural(int count, const QString& one, const QString& many)
{
    return QString("%1 %2").arg(count).arg(count == 1 ? one : many);
}

} // namespace

QString NewProjectSpec::fileNameFor(const QString& name)
{
    QString file = name.trimmed();
    file.replace(QRegularExpression(R"([<>:"/\\|?*\x00-\x1F])"), "_");
    while (file.endsWith('.') || file.endsWith(' ')) file.chop(1); // Windows drops them
    return file.isEmpty() ? QString() : file + ".lep";
}

QString NewProjectSpec::filePath() const
{
    const QString file = fileNameFor(name);
    return file.isEmpty() || folder.trimmed().isEmpty() ? QString() : QDir(folder.trimmed()).filePath(file);
}

QStringList NewProjectWizard::exampleProjects()
{
    // Next to the program when it is installed, in the repository when it is built there
    const QString app = QCoreApplication::applicationDirPath();
    QStringList found;
    for (const QString& dir : {app + "/examples", app + "/../examples", app + "/../../examples", QDir::currentPath() + "/examples"}) {
        const QDir examples(dir);
        if (!examples.exists()) continue;
        for (const QFileInfo& file : examples.entryInfoList({"*.lep"}, QDir::Files, QDir::Name)) found << file.canonicalFilePath();
        if (!found.isEmpty()) break;
    }
    return found;
}

NewProjectWizard::NewProjectWizard(const QString& folder, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("New Project"));
    setObjectName("newProjectWizard");
    resize(780, 560);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(10);

    m_steps = muted(QString(), this);
    layout->addWidget(m_steps);
    m_heading = new QLabel(this);
    m_heading->setStyleSheet("font-size: 17px; font-weight: bold;");
    layout->addWidget(m_heading);

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(makeBoardPage());
    m_pages->addWidget(makeProjectPage());
    m_pages->addWidget(makeTimingPage());
    m_pages->addWidget(makeStartPage());
    m_pages->addWidget(makeSummaryPage());
    layout->addWidget(m_pages, 1);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* cancel = new QPushButton(tr("Cancel"), this);
    m_back = new QPushButton(tr("Back"), this);
    m_next = new QPushButton(tr("Next"), this);
    m_next->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(m_back);
    buttons->addWidget(m_next);
    layout->addLayout(buttons);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_back, &QPushButton::clicked, this, &NewProjectWizard::back);
    connect(m_next, &QPushButton::clicked, this, &NewProjectWizard::next);

    m_folderEdit->setText(QDir::toNativeSeparators(folder));
    showPage(BoardPage);
}

// --- Board ---------------------------------------------------------------------------------------------------------

QWidget* NewProjectWizard::makeBoardPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(muted(tr("The board decides which pins, how much memory, and which elements the project has. "
                               "Choose the one that it will run on. Changing it later is possible, but the circuit may not fit."), page));

    auto* row = new QHBoxLayout;
    auto* left = new QVBoxLayout;
    m_boardSearch = new QLineEdit(page);
    m_boardSearch->setPlaceholderText(tr("Search boards"));
    m_boardSearch->setClearButtonEnabled(true);
    left->addWidget(m_boardSearch);
    m_boardList = new QListWidget(page);
    m_boardList->setObjectName("wizardBoardList");
    m_boardList->setItemDelegate(new BoardRow(m_boardList));
    left->addWidget(m_boardList, 1);
    auto* load = new QPushButton(tr("Load .leconfig..."), page);
    load->setToolTip(tr("A config file that came with the board"));
    left->addWidget(load);
    row->addLayout(left, 2);

    auto* right = new QVBoxLayout;
    m_boardDetails = new QLabel(page);
    m_boardDetails->setObjectName("wizardBoardDetails");
    m_boardDetails->setWordWrap(true);
    m_boardDetails->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_boardDetails->setTextFormat(Qt::RichText);
    right->addWidget(m_boardDetails, 1);
    m_keepBoard = new QCheckBox(tr("Keep this board in my configs"), page);
    m_keepBoard->setChecked(true);
    right->addWidget(m_keepBoard);
    row->addLayout(right, 3);
    layout->addLayout(row, 1);

    QSet<QString> names;
    const auto user = BoardProfile::loadUserConfigs();
    for (auto it = user.begin(); it != user.end(); ++it) {
        if (names.contains(it.value().name())) continue;
        names.insert(it.value().name());
        addBoard(it.value(), tr("Your configs"), QString());
    }
    const auto builtin = BoardProfile::builtinProfiles();
    for (auto it = builtin.begin(); it != builtin.end(); ++it) {
        if (names.contains(it.value().name())) continue;
        names.insert(it.value().name());
        addBoard(it.value(), tr("Built in"), QString());
    }

    connect(m_boardSearch, &QLineEdit::textChanged, this, &NewProjectWizard::filterBoards);
    connect(m_boardList, &QListWidget::currentRowChanged, this, &NewProjectWizard::showBoard);
    connect(m_boardList, &QListWidget::itemDoubleClicked, this, &NewProjectWizard::next);
    connect(load, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Load Board Config"), QString(), tr("Board configs (*.leconfig *.json)"));
        if (!path.isEmpty() && !addBoardFile(path)) {
            QMessageBox::warning(this, tr("Load Board Config"), tr("%1 isn't a board config that the IDE can read.").arg(QDir::toNativeSeparators(path)));
        }
    });

    if (!selectBoard(QSettings("LogicElements", "LogicElementsIDE").value(kLastBoard).toString())) m_boardList->setCurrentRow(0);
    return page;
}

void NewProjectWizard::addBoard(const BoardProfile& board, const QString& source, const QString& file, bool atTop)
{
    const int index = static_cast<int>(m_entries.size());
    m_entries.append({board, source, file});
    const BoardLimits limits = board.limits();
    auto* item = new QListWidgetItem(QString("%1\n%2").arg(board.name(), tr("%1 · %2 in, %3 out · %4")
        .arg(source).arg(limits.digitalInputs + limits.analogInputs).arg(limits.digitalOutputs + limits.analogOutputs)
        .arg(plural(limits.configSlots, tr("slot"), tr("slots")))));
    item->setData(Qt::UserRole, index);
    if (atTop) m_boardList->insertItem(0, item);
    else m_boardList->addItem(item);
}

bool NewProjectWizard::addBoardFile(const QString& path)
{
    BoardProfile board;
    if (!board.loadFromFile(path) || board.name().trimmed().isEmpty()) return false;
    m_boardSearch->clear();
    addBoard(board, QFileInfo(path).fileName(), path, true);
    m_boardList->setCurrentRow(0);
    return true;
}

bool NewProjectWizard::selectBoard(const QString& name)
{
    if (name.isEmpty()) return false;
    for (int row = 0; row < m_boardList->count(); ++row) {
        const int index = m_boardList->item(row)->data(Qt::UserRole).toInt();
        if (m_entries[index].board.name() == name && !m_boardList->item(row)->isHidden()) {
            m_boardList->setCurrentRow(row);
            return true;
        }
    }
    return false;
}

void NewProjectWizard::filterBoards(const QString& text)
{
    for (int row = 0; row < m_boardList->count(); ++row) {
        QListWidgetItem* item = m_boardList->item(row);
        item->setHidden(!item->text().contains(text.trimmed(), Qt::CaseInsensitive));
    }
    QListWidgetItem* current = m_boardList->currentItem();
    if (!current || current->isHidden()) {
        m_boardList->setCurrentRow(-1);
        for (int row = 0; row < m_boardList->count(); ++row) {
            if (!m_boardList->item(row)->isHidden()) {
                m_boardList->setCurrentRow(row);
                break;
            }
        }
    }
    showBoard();
}

const BoardProfile* NewProjectWizard::currentBoard() const
{
    const QListWidgetItem* item = m_boardList ? m_boardList->currentItem() : nullptr;
    if (!item || item->isHidden()) return nullptr;
    return &m_entries[item->data(Qt::UserRole).toInt()].board;
}

void NewProjectWizard::showBoard()
{
    const BoardProfile* board = currentBoard();
    const QListWidgetItem* item = m_boardList->currentItem();
    const Entry* entry = board ? &m_entries[item->data(Qt::UserRole).toInt()] : nullptr;
    m_keepBoard->setVisible(entry && !entry->file.isEmpty());
    if (!board) {
        m_boardDetails->setText(tr("No board matches."));
        if (m_next) m_next->setEnabled(false);
        return;
    }
    const BoardLimits l = board->limits();
    const BoardFeatures f = board->features();
    QStringList features;
    if (f.analog) features << tr("analog");
    if (f.dsp) features << tr("filters");
    if (f.protection) features << tr("protection relays");
    if (f.complex) features << tr("phasors");
    if (f.serialBus) features << tr("I2C and SPI");
    if (f.eventRecorder) features << tr("event recorder");
    if (f.safeOutputs) features << tr("safe outputs");

    QString html = QString("<p style='font-size:15px'><b>%1</b></p>").arg(board->name().toHtmlEscaped());
    html += "<table cellspacing='0' cellpadding='3'>";
    const auto line = [&](const QString& what, const QString& value) {
        html += QString("<tr><td style='padding-right:14px'>%1</td><td>%2</td></tr>").arg(what, value);
    };
    line(tr("Digital"), tr("%1 inputs, %2 outputs").arg(l.digitalInputs).arg(l.digitalOutputs));
    line(tr("Analog"), tr("%1 inputs, %2 outputs").arg(l.analogInputs).arg(l.analogOutputs));
    line(tr("Programs"), tr("%1 of %2").arg(plural(l.configSlots, tr("slot"), tr("slots")), LogicElements::formatBytes(l.slotSizeBytes)));
    line(tr("Memory"), tr("%1 for registers and element state").arg(LogicElements::formatBytes(l.workspaceBytes)));
    if (l.nsPerAbstractCycle > 0) line(tr("Speed"), tr("%1 ns per step").arg(l.nsPerAbstractCycle));
    line(tr("Firmware has"), features.isEmpty() ? tr("logic only") : features.join(", "));
    if (!board->customNodes().isEmpty()) line(tr("Own elements"), QString::number(board->customNodes().size()));
    line(tr("From"), (entry->file.isEmpty() ? entry->source : QDir::toNativeSeparators(entry->file)).toHtmlEscaped());
    html += "</table>";
    m_boardDetails->setText(html);
    if (m_next) m_next->setEnabled(pageIsComplete());
}

// --- Project -------------------------------------------------------------------------------------------------------

QWidget* NewProjectWizard::makeProjectPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(muted(tr("Whoever commissions the board later sees this, so say what the project is for and who made it."), page));

    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_nameEdit = new QLineEdit(page);
    m_nameEdit->setPlaceholderText(tr("Pump station 3, feeder protection, ..."));
    form->addRow(tr("Name:"), m_nameEdit);
    m_descriptionEdit = new QPlainTextEdit(page);
    m_descriptionEdit->setPlaceholderText(tr("What it does, and where"));
    m_descriptionEdit->setFixedHeight(70);
    form->addRow(tr("Description:"), m_descriptionEdit);
    m_authorEdit = new QLineEdit(page);
    m_authorEdit->setText(QSettings("LogicElements", "LogicElementsIDE").value("newProject/author").toString());
    form->addRow(tr("Author:"), m_authorEdit);
    m_siteEdit = new QLineEdit(page);
    m_siteEdit->setPlaceholderText(tr("Customer or site"));
    form->addRow(tr("For:"), m_siteEdit);
    m_versionEdit = new QLineEdit("1.0.0", page);
    form->addRow(tr("Version:"), m_versionEdit);

    auto* folderRow = new QHBoxLayout;
    m_folderEdit = new QLineEdit(page);
    auto* browse = new QPushButton(tr("Browse..."), page);
    folderRow->addWidget(m_folderEdit, 1);
    folderRow->addWidget(browse);
    form->addRow(tr("Folder:"), folderRow);
    layout->addLayout(form);
    m_pathLabel = muted(QString(), page);
    layout->addWidget(m_pathLabel);
    layout->addStretch();

    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Folder for the Project"), m_folderEdit->text());
        if (!dir.isEmpty()) m_folderEdit->setText(QDir::toNativeSeparators(dir));
    });
    connect(m_nameEdit, &QLineEdit::textChanged, this, &NewProjectWizard::updateProject);
    connect(m_folderEdit, &QLineEdit::textChanged, this, &NewProjectWizard::updateProject);
    return page;
}

void NewProjectWizard::updateProject()
{
    const QString path = spec().filePath();
    if (m_nameEdit->text().trimmed().isEmpty()) {
        m_pathLabel->setText(tr("The project needs a name."));
    } else if (path.isEmpty()) {
        m_pathLabel->setText(tr("Choose a folder."));
    } else if (QFileInfo::exists(path)) {
        m_pathLabel->setText(tr("%1 is already there. Choose another name or folder.").arg(QDir::toNativeSeparators(path)));
    } else {
        m_pathLabel->setText(tr("Saved as %1").arg(QDir::toNativeSeparators(path)));
    }
    if (m_next) m_next->setEnabled(pageIsComplete());
}

// --- Timing --------------------------------------------------------------------------------------------------------

QWidget* NewProjectWizard::makeTimingPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(muted(tr("How often the board runs the circuit. Filters, phasors, and timers depend on a fixed rate. "
                               "You can change this later in Project Settings."), page));

    auto* group = new QButtonGroup(page);
    m_freeRunning = new QRadioButton(tr("As often as it can"), page);
    m_mainsRate = new QRadioButton(tr("In step with the mains"), page);
    m_fixedRate = new QRadioButton(tr("At a fixed rate"), page);
    for (QRadioButton* button : {m_freeRunning, m_mainsRate, m_fixedRate}) group->addButton(button);
    m_freeRunning->setChecked(true);

    layout->addWidget(m_freeRunning);
    layout->addWidget(muted(tr("    The time between scans changes with the work. Fine for plain logic."), page));

    layout->addWidget(m_mainsRate);
    auto* mainsRow = new QHBoxLayout;
    mainsRow->addSpacing(24);
    m_mains = new QComboBox(page);
    m_mains->addItem("50 Hz", 50);
    m_mains->addItem("60 Hz", 60);
    m_samples = new QSpinBox(page);
    m_samples->setRange(4, 256);
    m_samples->setValue(16);
    mainsRow->addWidget(m_mains);
    mainsRow->addWidget(new QLabel(tr("with"), page));
    mainsRow->addWidget(m_samples);
    mainsRow->addWidget(new QLabel(tr("samples per cycle"), page));
    mainsRow->addStretch();
    layout->addLayout(mainsRow);

    layout->addWidget(m_fixedRate);
    auto* fixedRow = new QHBoxLayout;
    fixedRow->addSpacing(24);
    m_fixedHz = new QSpinBox(page);
    m_fixedHz->setRange(1, 100000);
    m_fixedHz->setValue(1000);
    m_fixedHz->setSuffix(" Hz");
    fixedRow->addWidget(m_fixedHz);
    fixedRow->addStretch();
    layout->addLayout(fixedRow);

    m_rateLabel = new QLabel(page);
    m_rateLabel->setStyleSheet("font-weight: bold;");
    layout->addSpacing(8);
    layout->addWidget(m_rateLabel);
    layout->addStretch();

    for (QRadioButton* button : {m_freeRunning, m_mainsRate, m_fixedRate}) connect(button, &QRadioButton::toggled, this, &NewProjectWizard::updateRate);
    connect(m_mains, &QComboBox::currentIndexChanged, this, &NewProjectWizard::updateRate);
    connect(m_samples, &QSpinBox::valueChanged, this, &NewProjectWizard::updateRate);
    connect(m_fixedHz, &QSpinBox::valueChanged, this, &NewProjectWizard::updateRate);
    updateRate();
    return page;
}

void NewProjectWizard::updateRate()
{
    m_mains->setEnabled(m_mainsRate->isChecked());
    m_samples->setEnabled(m_mainsRate->isChecked());
    m_fixedHz->setEnabled(m_fixedRate->isChecked());
    const int hz = spec().scanRateHz;
    m_rateLabel->setText(hz > 0 ? tr("%1 scans a second, one every %2 µs").arg(hz).arg(1000000.0 / hz, 0, 'f', 1)
                                : tr("No fixed rate"));
}

// --- Start ---------------------------------------------------------------------------------------------------------

QWidget* NewProjectWizard::makeStartPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(muted(tr("Start with an empty sheet, or with a copy of a circuit. A copy gets the board, the name, "
                               "and the timing from this wizard, and keeps its sheets, modules, and variables."), page));

    auto* group = new QButtonGroup(page);
    m_blank = new QRadioButton(tr("An empty sheet"), page);
    m_fromExample = new QRadioButton(tr("An example"), page);
    m_fromCopy = new QRadioButton(tr("Another project"), page);
    for (QRadioButton* button : {m_blank, m_fromExample, m_fromCopy}) group->addButton(button);
    m_blank->setChecked(true);
    layout->addWidget(m_blank);

    layout->addWidget(m_fromExample);
    auto* exampleRow = new QHBoxLayout;
    exampleRow->addSpacing(24);
    m_examples = new QComboBox(page);
    for (const QString& path : exampleProjects()) m_examples->addItem(QFileInfo(path).completeBaseName().replace('_', ' '), path);
    exampleRow->addWidget(m_examples, 1);
    layout->addLayout(exampleRow);
    m_fromExample->setEnabled(m_examples->count() > 0);

    layout->addWidget(m_fromCopy);
    auto* copyRow = new QHBoxLayout;
    copyRow->addSpacing(24);
    m_copyEdit = new QLineEdit(page);
    m_copyEdit->setPlaceholderText(tr("A .lep file"));
    auto* browse = new QPushButton(tr("Browse..."), page);
    copyRow->addWidget(m_copyEdit, 1);
    copyRow->addWidget(browse);
    layout->addLayout(copyRow);
    layout->addStretch();

    const auto update = [this] {
        m_examples->setEnabled(m_fromExample->isChecked());
        m_copyEdit->setEnabled(m_fromCopy->isChecked());
        if (m_next) m_next->setEnabled(pageIsComplete());
    };
    for (QRadioButton* button : {m_blank, m_fromExample, m_fromCopy}) connect(button, &QRadioButton::toggled, this, update);
    connect(m_copyEdit, &QLineEdit::textChanged, this, update);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Start from a Project"), QString(), tr("LogicElements projects (*.lep)"));
        if (path.isEmpty()) return;
        m_fromCopy->setChecked(true);
        m_copyEdit->setText(QDir::toNativeSeparators(path));
    });
    update();
    return page;
}

// --- Summary -------------------------------------------------------------------------------------------------------

QWidget* NewProjectWizard::makeSummaryPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    m_summary = new QLabel(page);
    m_summary->setObjectName("wizardSummary");
    m_summary->setWordWrap(true);
    m_summary->setTextFormat(Qt::RichText);
    m_summary->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    layout->addWidget(m_summary, 1);
    return page;
}

void NewProjectWizard::updateSummary()
{
    const NewProjectSpec s = spec();
    QString html = "<table cellspacing='0' cellpadding='4'>";
    const auto line = [&](const QString& what, const QString& value) {
        if (!value.trimmed().isEmpty()) html += QString("<tr><td style='padding-right:16px'><b>%1</b></td><td>%2</td></tr>").arg(what, value.toHtmlEscaped());
    };
    line(tr("Board"), s.board.name());
    if (!s.boardFile.isEmpty()) line(QString(), s.keepBoard ? tr("Kept in your configs") : tr("Only in this project"));
    line(tr("Name"), s.name);
    line(tr("Description"), s.description);
    line(tr("Author"), s.author);
    line(tr("For"), s.site);
    line(tr("Version"), s.version);
    line(tr("Rate"), m_rateLabel->text());
    line(tr("Starts with"), s.start == NewProjectSpec::Start::Blank ? tr("An empty sheet") : QFileInfo(s.templatePath).fileName());
    line(tr("File"), QDir::toNativeSeparators(s.filePath()));
    html += "</table>";
    m_summary->setText(html);
}

// --- Pages ---------------------------------------------------------------------------------------------------------

bool NewProjectWizard::pageIsComplete() const
{
    switch (page()) {
        case BoardPage: return currentBoard() != nullptr;
        case ProjectPage: {
            const QString path = spec().filePath();
            return !path.isEmpty() && !QFileInfo::exists(path);
        }
        case StartPage:
            return m_blank->isChecked() || (m_fromExample->isChecked() && m_examples->count() > 0)
                || (m_fromCopy->isChecked() && QFileInfo(m_copyEdit->text().trimmed()).isFile());
        default: return true;
    }
}

int NewProjectWizard::page() const
{
    return m_pages ? m_pages->currentIndex() : 0;
}

void NewProjectWizard::showPage(int page)
{
    static const char* const headings[] = {
        QT_TR_NOOP("Which board will it run on?"), QT_TR_NOOP("What is the project?"),
        QT_TR_NOOP("How often does it run?"), QT_TR_NOOP("What does it start with?"), QT_TR_NOOP("Ready")};
    m_pages->setCurrentIndex(page);
    m_heading->setText(tr(headings[page]));
    m_steps->setText(tr("Step %1 of %2").arg(page + 1).arg(int(PageCount)));
    m_back->setEnabled(page > 0);
    m_next->setText(page == SummaryPage ? tr("Create") : tr("Next"));
    if (page == ProjectPage) {
        updateProject();
        m_nameEdit->setFocus();
    }
    if (page == SummaryPage) updateSummary();
    m_next->setEnabled(pageIsComplete());
}

void NewProjectWizard::next()
{
    if (!pageIsComplete()) return;
    if (page() < SummaryPage) {
        showPage(page() + 1);
        return;
    }
    QSettings settings("LogicElements", "LogicElementsIDE");
    settings.setValue(kLastBoard, spec().board.name());
    settings.setValue("newProject/author", m_authorEdit->text().trimmed());
    accept();
}

void NewProjectWizard::back()
{
    if (page() > 0) showPage(page() - 1);
}

NewProjectSpec NewProjectWizard::spec() const
{
    NewProjectSpec s;
    if (const BoardProfile* board = currentBoard()) {
        s.board = *board;
        const Entry& entry = m_entries[m_boardList->currentItem()->data(Qt::UserRole).toInt()];
        s.boardFile = entry.file;
        s.keepBoard = !entry.file.isEmpty() && m_keepBoard->isChecked();
    }
    s.name = m_nameEdit ? m_nameEdit->text().trimmed() : QString();
    s.description = m_descriptionEdit ? m_descriptionEdit->toPlainText().trimmed() : QString();
    s.author = m_authorEdit ? m_authorEdit->text().trimmed() : QString();
    s.site = m_siteEdit ? m_siteEdit->text().trimmed() : QString();
    s.version = m_versionEdit && !m_versionEdit->text().trimmed().isEmpty() ? m_versionEdit->text().trimmed() : QString("1.0.0");
    s.folder = m_folderEdit ? m_folderEdit->text().trimmed() : QString();
    if (m_mainsRate && m_mainsRate->isChecked()) s.scanRateHz = m_mains->currentData().toInt() * m_samples->value();
    else if (m_fixedRate && m_fixedRate->isChecked()) s.scanRateHz = m_fixedHz->value();
    if (m_fromExample && m_fromExample->isChecked()) {
        s.start = NewProjectSpec::Start::Example;
        s.templatePath = m_examples->currentData().toString();
    } else if (m_fromCopy && m_fromCopy->isChecked()) {
        s.start = NewProjectSpec::Start::Copy;
        s.templatePath = QDir::fromNativeSeparators(m_copyEdit->text().trimmed());
    }
    return s;
}
