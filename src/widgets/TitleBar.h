#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QEvent>
#include <QtGui/QMouseEvent>
#include <QtCore/QObject>
#include <QtGui/QPaintEvent>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtWidgets/QWidget>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QMainWindow>

class QMenuBar;

/**
 * @class CaptionButton
 * @brief Minimize, maximize, or close button, painted in the colors of the theme.
 */
class CaptionButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Role { Minimize, Maximize, Close };
    CaptionButton(Role role, QWidget* parent);

    /// Windows keeps the mouse over the maximize button to itself, so the window reports where it is.
    void setNativeState(bool hovered, bool pressed);
    bool isNativePressed() const { return m_pressed; }
    QSize sizeHint() const override { return {46, 34}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Role m_role;
    bool m_hovered{false};
    bool m_pressed{false};
};

/**
 * @class TitleBar
 * @brief The icon, menus, title, and buttons at the top of a window, in one row.
 *
 * The bar of a dialog has no menus. It can be minimized and maximized only if the dialog asks for that with its window flags.
 * Ported from Vail, by the same author.
 */
class TitleBar : public QWidget
{
    Q_OBJECT

public:
    enum class Kind { Window, Dialog };
    static constexpr int Height = 34;

    TitleBar(QWidget* window, Kind kind);

    /// Null in a dialog.
    QMenuBar* menus() const { return m_menus; }
    /// Null in a dialog that can't be maximized.
    CaptionButton* maximizeButton() const { return m_maximize; }
    /// Draw the bar again, after the window has changed.
    void refresh();

    enum class Part { Control, Icon, Empty };
    /// What is at a point of the bar. The window can be moved by its empty parts.
    Part partAt(const QPoint& at) const;

    /// Whether this program draws the frames on Linux. The options can leave that to the system, from the next start on.
    static bool replacesLinuxFrame();

    /// Give every dialog and message box such a bar from now on. Title bars that Windows still draws, as for a floating panel,
    /// get the colors of the theme, which needs Windows 11.
    static void installForDialogs();

protected:
    void paintEvent(QPaintEvent* event) override;
    // Windows handles the mouse itself. These are for Linux.
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    void showWindowMenu(const QPoint& globalPos);
    QRect iconArea() const;

    QMenuBar* m_menus{nullptr};
    CaptionButton* m_minimize{nullptr};
    CaptionButton* m_maximize{nullptr};
    CaptionButton* m_close{nullptr};
    QPoint m_pressedAt;
    bool m_mayMove{false};
};

/**
 * @class ResizeEdge
 * @brief A side or corner of a window without a frame on Linux. The system resizes the window from here.
 */
class ResizeEdge : public QWidget
{
    Q_OBJECT

public:
    /// Put edges around a window. They go away while it is maximized, and don't react if its size is fixed.
    static void addTo(QWidget* window);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    ResizeEdge(QWidget* window, Qt::Edges edges);
    void place();

    Qt::Edges m_edges;
};

/**
 * @class IdeWindow
 * @brief A main window with a TitleBar in place of the one from the system, which still moves and resizes it.
 */
class IdeWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit IdeWindow(QWidget* parent = nullptr);

    /// The menus in the title bar. This hides QMainWindow::menuBar(), which would replace the title bar with a new menu bar.
    QMenuBar* menuBar() const { return m_menus; }
    TitleBar* titleBar() const { return m_bar; }

    /// Use these instead of showMaximized() and showNormal(). Without a frame, Qt only gives the window the size of the screen,
    /// and Windows would not know that it is maximized.
    void setMaximized(bool on);
    /// Use these instead of saveGeometry() and restoreGeometry(), for the same reason.
    QByteArray savePlace() const;
    bool restorePlace(const QByteArray& saved);

protected:
    bool event(QEvent* event) override;
    bool nativeEvent(const QByteArray& type, void* message, qintptr* result) override;

private:
    TitleBar* m_bar{nullptr};
    QMenuBar* m_menus{nullptr};
    bool m_maximizeWhenShown{false};
    QRect m_normalPlace; // where it is when it isn't maximized
};
