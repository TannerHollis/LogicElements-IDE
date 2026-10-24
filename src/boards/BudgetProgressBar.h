#pragma once

#include <QtWidgets/QProgressBar>
#include <QtCore/QString>
#include <QtGui/QPaintEvent>

enum class MeterColorMode {
    ThemeAccent,
    DefaultBlue = ThemeAccent,
    ThreeZoneRAM // Green: 0-85%, Yellow: 85-99%, Red: >100%
};

/**
 * @brief High-contrast CAD budget progress bar with three-zone RAM telemetry and drop-shadow typography.
 */
class BudgetProgressBar : public QProgressBar
{
    Q_OBJECT

public:
    explicit BudgetProgressBar(QWidget* parent = nullptr);
    ~BudgetProgressBar() override = default;

    void setColorMode(MeterColorMode mode);
    MeterColorMode colorMode() const { return m_colorMode; }

    void setCustomText(const QString& text);
    QString customText() const { return m_customText; }

    void setOverBudget(bool over);
    bool isOverBudget() const { return m_overBudget; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString m_customText;
    bool m_overBudget;
    MeterColorMode m_colorMode;
};
