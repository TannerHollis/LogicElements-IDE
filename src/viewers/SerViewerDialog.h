#pragma once

#include <QtWidgets/QDialog>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtCore/QTimer>
#include <QtCore/QDateTime>
#include <QtCore/QList>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <functional>
#include "../compiler/SerProgram.h"

class BoardComms;
class ProjectModel;
struct SerChange;

namespace LogicElements {

struct SerEventItem {
    quint32 sequenceId = 0;
    qint64 timestampUs = 0;
    QDateTime dateTime;
    QString address;
    QString alias;
    QString direction; // "Rising" or "Falling"
    int value = 0;     // 0 or 1
    double deltaMs = 0.0;
    bool byBoard = false; // timed by the board in step with its scans, not by this computer

    QJsonObject toJson() const;
    static SerEventItem fromJson(const QJsonObject& obj);
};

class SerViewerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SerViewerDialog(QWidget* parent = nullptr, BoardComms* comms = nullptr, ProjectModel* model = nullptr);
    ~SerViewerDialog() override;

    void addEvent(const SerEventItem& event);
    void addEvents(const QList<SerEventItem>& events);
    void clearEvents();

    int eventCount() const { return m_events.size(); }
    const QList<SerEventItem>& events() const { return m_events; }

    bool isPaused() const { return m_isPaused; }
    void setPaused(bool paused);

    int pollingIntervalMs() const;
    void setPollingIntervalMs(int ms);

    bool isOffline() const { return m_isOffline; }
    void setOffline(bool offline, const QString& sessionName = QString());

    bool exportSession(const QString& filePath);
    bool importSession(const QString& filePath);

    void setProjectModel(ProjectModel* model) { m_projectModel = model; }
    void setBoardComms(BoardComms* comms);
    /** Gives the programs that were compiled in this session. The argument asks to compile the open project first. */
    void setNameSource(std::function<QList<SerProgram>(bool compile)> source) { m_nameSource = std::move(source); }
    QString boardState() const;

    // Testing and programmatic helpers
    QTableWidget* tableWidget() const { return m_table; }
    QLineEdit* searchFilterEdit() const { return m_searchFilter; }
    QComboBox* directionFilterCombo() const { return m_directionFilter; }
    QComboBox* rateCombo() const { return m_rateCombo; }
    QPushButton* pauseButton() const { return m_pauseBtn; }
    QPushButton* clearBoardButton() const { return m_clearBoardBtn; }
    QPushButton* goLiveButton() const { return m_goLiveBtn; }
    void triggerPollNow();

signals:
    void sessionExported(const QString& filePath);
    void sessionImported(const QString& filePath);

public slots:
    void pollDevice();
    void onExportClicked();
    void onImportClicked();
    void onClearClicked();
    void onClearBoardClicked();
    void onTogglePauseClicked();
    void onRateChanged(int index);
    void applyFilters();
    void onLiveProcessImageReceived(const QByteArray& din, const QByteArray& dout = QByteArray(), const QByteArray& boolRegs = QByteArray());

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUi();
    void populateTableRow(int row, const SerEventItem& item);
    QString resolveAlias(const QString& address) const;
    void updateStatusBar();
    void onChangesRead(const QList<SerChange>& changes);
    void findNames();
    bool comparesStates() const; // true if the board has no list, so the IDE watches its state instead
    void forgetStates();

    BoardComms* m_comms = nullptr;
    ProjectModel* m_projectModel = nullptr;

    QTimer* m_pollTimer = nullptr;
    bool m_isPaused = false;
    bool m_isOffline = false;
    QString m_sessionName;

    QList<SerEventItem> m_events;
    quint32 m_nextSeq = 1;
    qint64 m_lastTimestampUs = 0;

    std::function<QList<SerProgram>(bool)> m_nameSource;
    QStringList m_names;        // of the signals that the board watches, empty if unknown
    int m_compiledFor = -1;     // program that the open project was compiled for to find names
    quint64 m_lastBoardUs = 0;  // board time of the newest change, 0 = none
    QString m_readError;

    // Previous bit states for edge detection from live process images
    QByteArray m_prevDin;
    QByteArray m_prevDout;
    QByteArray m_prevBoolRegs;
    qint64 m_sessionStartUs = 0;

    // UI Widgets
    QTableWidget* m_table = nullptr;
    QLineEdit* m_searchFilter = nullptr;
    QComboBox* m_directionFilter = nullptr;
    QComboBox* m_typeFilter = nullptr;
    QComboBox* m_rateCombo = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    QPushButton* m_pollNowBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QPushButton* m_clearBoardBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QPushButton* m_importBtn = nullptr;
    QPushButton* m_goLiveBtn = nullptr;
    QLabel* m_statusBadge = nullptr;
    QLabel* m_statsLabel = nullptr;
};

} // namespace LogicElements
