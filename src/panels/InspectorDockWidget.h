#pragma once

#include <QtWidgets/QDockWidget>
#include <QtWidgets/QTabWidget>
#include <QtGui/QResizeEvent>

/**
 * InspectorTabWidget maintains a stable sizeHint matching the user's chosen panel width.
 * Switching between tabs (Properties, Target Board, Variables) will never cause the
 * layout system to resize or jump the containing dock widget.
 */
class InspectorTabWidget : public QTabWidget
{
public:
    explicit InspectorTabWidget(QWidget* parent = nullptr)
        : QTabWidget(parent)
        , m_userWidth(340)
    {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    }

    QSize sizeHint() const override
    {
        int w = (m_userWidth >= 180) ? m_userWidth : 340;
        return QSize(w, 600);
    }

    QSize minimumSizeHint() const override
    {
        return QSize(180, 100);
    }

    void setUserWidth(int w)
    {
        if (w >= 180) {
            m_userWidth = w;
        }
    }

    int userWidth() const { return m_userWidth; }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QTabWidget::resizeEvent(event);
        if (width() >= 180) {
            m_userWidth = width();
        }
    }

private:
    int m_userWidth;
};

/**
 * InspectorDockWidget hosts the right inspector column. It tracks the user-adjusted width
 * from the splitter/divider and returns that exact width as its sizeHint.
 * It strictly prevents automatic growing or shrinking when child contents or tabs change.
 */
class InspectorDockWidget : public QDockWidget
{
public:
    explicit InspectorDockWidget(const QString& title, QWidget* parent = nullptr)
        : QDockWidget(title, parent)
        , m_userWidth(340)
    {
    }

    QSize sizeHint() const override
    {
        int w = (m_userWidth >= 180) ? m_userWidth : 340;
        return QSize(w, QDockWidget::sizeHint().height());
    }

    QSize minimumSizeHint() const override
    {
        return QSize(180, 100);
    }

    void setUserWidth(int w)
    {
        if (w >= 180) {
            m_userWidth = w;
        }
    }

    int userWidth() const { return m_userWidth; }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QDockWidget::resizeEvent(event);
        if (!isFloating() && isVisible() && width() >= 180) {
            m_userWidth = width();
        }
    }

private:
    int m_userWidth;
};
