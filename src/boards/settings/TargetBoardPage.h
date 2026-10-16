#pragma once

#include <QtWidgets/QWidget>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include "../BoardProfile.h"

class TargetBoardPage : public QWidget
{
    Q_OBJECT

public:
    explicit TargetBoardPage(const BoardProfile& currentProfile, QWidget* parent = nullptr);
    ~TargetBoardPage() override = default;

    void initProfiles(const BoardProfile& currentProfile);
    void updateSpecsPreview(const BoardProfile& profile);

    QComboBox* boardCombo() const { return m_boardCombo; }
    QPushButton* loadButton() const { return m_loadBtn; }
    QPushButton* saveButton() const { return m_saveBtn; }
    QPushButton* queryLiveButton() const { return m_queryLiveBtn; }

signals:
    void boardChanged(int index);
    void loadProfileClicked();
    void saveProfileClicked();
    void queryLiveClicked();

private:
    void setupUI();

    QComboBox* m_boardCombo;
    QPushButton* m_loadBtn;
    QPushButton* m_saveBtn;
    QPushButton* m_queryLiveBtn;

    QLabel* m_archLabel;
    QLabel* m_timingCostLabel;
    QLabel* m_slotLabel;
    QLabel* m_dinLabel;
    QLabel* m_ainLabel;
    QLabel* m_registersLabel;
    QLabel* m_timersLabel;
    QLabel* m_featuresLabel;
};
