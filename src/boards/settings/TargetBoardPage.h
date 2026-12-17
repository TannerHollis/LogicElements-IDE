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
    QLabel* reviewLabel() const { return m_reviewLabel; }
    QPushButton* keepButton() const { return m_keepBtn; }

    /** Adds or replaces a choice for a board that isn't in the configs: "live" or "file". */
    void setExtraBoard(const QString& kind, const QString& name);
    void selectData(const QString& data);
    /** What changing to the selected board means, or nothing when it's the project's board. */
    void showReview(const QString& html, const QString& projectBoard);
    void hideReview();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void boardChanged(int index);
    void loadProfileClicked();
    void saveProfileClicked();
    void queryLiveClicked();
    void keepClicked();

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
    QWidget* m_reviewBox = nullptr;
    QLabel* m_reviewLabel = nullptr;
    QPushButton* m_keepBtn = nullptr;
};
