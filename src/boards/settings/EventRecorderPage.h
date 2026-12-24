#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QSpinBox>
#include "../BoardProfile.h"

class ProjectModel;
class QGroupBox;
struct EventRecorderConfig;

class EventRecorderPage : public QWidget
{
    Q_OBJECT

public:
    explicit EventRecorderPage(QWidget* parent = nullptr);
    ~EventRecorderPage() override = default;

    void populateEventRecorderSettings(ProjectModel* model, const BoardProfile& profile);
    void saveEventRecorderSettings(ProjectModel* model);
    void updateMemoryBudget(ProjectModel* model, const BoardProfile& profile);

    QTableWidget* levelRegistersTable(int level) const {
        return (level >= 0 && level < 3) ? m_levelRegistersTable[level] : nullptr;
    }
    QTableWidget* triggerTable() const { return m_eventRecTriggerTable; }
    QTableWidget* serRegistersTable() const { return m_serRegistersTable; }

signals:
    void budgetChanged();

private:
    /// How many scans are between two samples of a level that the project doesn't describe
    static constexpr int kUsualRateDiv[3] = {1, 4, 8};

    void setupUI();
    QWidget* makeWaveformTab();
    QGroupBox* makeTriggerGroup();
    QWidget* makeLevelTab(int l);
    QWidget* makeSerTab();
    QWidget* makeBudgetTab();

    void showTriggers(const ProjectModel& model);
    void showLevel(int l, const EventRecorderConfig& er);

    QCheckBox* m_eventRecEnableCheck;
    QLabel* m_eventRecTriggerStatusLabel;
    QTableWidget* m_eventRecTriggerTable;
    QCheckBox* m_levelEnableCheck[3];
    QSpinBox* m_levelRateDivSpin[3];
    QSpinBox* m_levelLengthSpin[3];
    QSpinBox* m_levelPreTriggerSpin[3];
    QTableWidget* m_levelRegistersTable[3];
    QLabel* m_memoryBudgetLabel;

    QCheckBox* m_serEnableCheck;
    QSpinBox* m_serCapacitySpin;
    QTableWidget* m_serRegistersTable;
};
