#pragma once

#include <QtWidgets/QToolButton>

/** The + after the last tab, drawn in the colors of the theme */
class NewTabButton : public QToolButton
{
public:
    explicit NewTabButton(QWidget* parent = nullptr);

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
};
