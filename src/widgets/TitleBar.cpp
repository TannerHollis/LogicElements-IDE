#include "stdafx.h"
#include "TitleBar.h"
#include "../styles/ThemeManager.h"
#include "../settings/AppSettings.h"
#include <QtCore/QAbstractNativeEventFilter>
#include <QtCore/QDataStream>
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#endif

namespace {

constexpr int kIcon = 16;
constexpr int kEdge = 5; // where the mouse resizes the window

bool nativeWindows() { return QGuiApplication::platformName() == QLatin1String("windows"); }

/// Windows of this program have no frame from the system.
bool withoutFrame() { return nativeWindows() || TitleBar::replacesLinuxFrame(); }

bool canMaximize(const QWidget* w) { return w->windowFlags().testFlag(Qt::WindowMaximizeButtonHint); }

#ifdef Q_OS_WIN
void showNative(QWidget* w, int how) { ShowWindow(reinterpret_cast<HWND>(w->winId()), how); }
#endif

} // namespace

// --- Buttons ----------------------------------------------------------------

CaptionButton::CaptionButton(Role role, QWidget* parent)
    : QAbstractButton(parent)
    , m_role(role)
{
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover);
    setFixedSize(sizeHint());
    const QString name = role == Role::Minimize ? tr("Minimize") : role == Role::Maximize ? tr("Maximize") : tr("Close");
    setAccessibleName(name);
    setToolTip(name);
}

void CaptionButton::setNativeState(bool hovered, bool pressed)
{
    if (m_hovered == hovered && m_pressed == pressed) return;
    m_hovered = hovered;
    m_pressed = pressed;
    update();
}

void CaptionButton::paintEvent(QPaintEvent*)
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    const bool over = underMouse() || m_hovered;
    const bool down = isDown() || m_pressed;
    QPainter p(this);
    QColor ink = window()->isActiveWindow() || over ? t.textPrimary : t.textSecondary;
    if (over) {
        const bool close = m_role == Role::Close;
        QColor back = close ? QColor("#C42B1C") : t.hover(); // the red that Windows uses
        if (down) back = back.darker(115);
        p.fillRect(rect().adjusted(0, 0, 0, -1), back); // the line under the bar stays
        if (close) ink = Qt::white;
    }
    p.setPen(QPen(ink, 1.0));
    const QRectF box(width() / 2 - 5 + 0.5, height() / 2 - 5 + 0.5, 9, 9);
    if (m_role == Role::Minimize) {
        p.drawLine(QPointF(box.left(), box.center().y()), QPointF(box.right(), box.center().y()));
    } else if (m_role == Role::Close) {
        p.setRenderHint(QPainter::Antialiasing);
        p.drawLine(box.topLeft(), box.bottomRight());
        p.drawLine(box.topRight(), box.bottomLeft());
    } else if (window()->isMaximized()) {
        p.drawRect(QRectF(box.left(), box.top() + 2, 7, 7));
        p.drawPolyline(QPolygonF{QPointF(box.left() + 2, box.top() + 2), QPointF(box.left() + 2, box.top()), box.topRight(),
                                 QPointF(box.right(), box.bottom() - 2), QPointF(box.right() - 2, box.bottom() - 2)});
    } else {
        p.drawRect(box);
    }
}

// --- Bar --------------------------------------------------------------------

TitleBar::TitleBar(QWidget* window, Kind kind)
    : QWidget(window)
    , m_close(new CaptionButton(CaptionButton::Role::Close, this))
{
    setFixedHeight(Height);
    auto* across = new QHBoxLayout(this);
    across->setContentsMargins(iconArea().right() + 5, 0, 0, 0);
    across->setSpacing(0);
    if (kind == Kind::Window) {
        m_menus = new QMenuBar(this);
        m_menus->setNativeMenuBar(false);
        m_menus->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        across->addWidget(m_menus, 0, Qt::AlignVCenter);
    }
    across->addStretch(1);
    if (kind == Kind::Window || canMaximize(window)) {
        m_minimize = new CaptionButton(CaptionButton::Role::Minimize, this);
        m_maximize = new CaptionButton(CaptionButton::Role::Maximize, this);
        across->addWidget(m_minimize);
        across->addWidget(m_maximize);
        connect(m_minimize, &QAbstractButton::clicked, window, &QWidget::showMinimized);
    }
    across->addWidget(m_close);
    connect(m_close, &QAbstractButton::clicked, window, &QWidget::close);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, &TitleBar::refresh);
}

void TitleBar::refresh()
{
    if (m_maximize) {
        const QString name = window()->isMaximized() ? tr("Restore") : tr("Maximize");
        m_maximize->setAccessibleName(name);
        m_maximize->setToolTip(name);
        m_maximize->setNativeState(false, false);
    }
    update();
    for (CaptionButton* button : {m_minimize, m_maximize, m_close}) {
        if (button) button->update();
    }
}

QRect TitleBar::iconArea() const { return {11, (Height - kIcon) / 2, kIcon, kIcon}; }

TitleBar::Part TitleBar::partAt(const QPoint& at) const
{
    if (iconArea().adjusted(-4, -4, 4, 4).contains(at)) return Part::Icon;
    const QWidget* child = childAt(at);
    if (!child) return Part::Empty;
    if (child == m_menus) return m_menus->actionAt(m_menus->mapFrom(this, at)) ? Part::Control : Part::Empty;
    return Part::Control;
}

void TitleBar::paintEvent(QPaintEvent*)
{
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    QPainter p(this);
    p.fillRect(rect(), t.surfaceBg);
    p.fillRect(QRect(0, height() - 1, width(), 1), t.borderColor);
    window()->windowIcon().paint(&p, iconArea());

    QString title = window()->windowTitle();
    title.replace(QLatin1String("[*]"), window()->isWindowModified() ? QStringLiteral("*") : QString());
    const bool dialog = !m_menus;
    const int from = dialog ? iconArea().right() + 9
                            : (m_menus->actions().isEmpty() ? iconArea().right() : m_menus->geometry().right()) + 14;
    const int to = (m_minimize ? m_minimize : m_close)->x() - 14;
    if (to <= from) return;
    title = p.fontMetrics().elidedText(title, Qt::ElideRight, to - from);
    const int wide = p.fontMetrics().horizontalAdvance(title);
    const int centered = (width() - wide) / 2;
    // In the middle of a window if there is room, and else in the middle of what the menus leave.
    const int x = dialog ? from : centered >= from && centered + wide <= to ? centered : from + (to - from - wide) / 2;
    p.setPen(window()->isActiveWindow() ? t.textPrimary : t.textSecondary);
    p.drawText(QRect(x, 0, wide + 2, height() - 1), Qt::AlignLeft | Qt::AlignVCenter, title);
}

bool TitleBar::replacesLinuxFrame()
{
#ifdef Q_OS_LINUX
    static const bool replaces = !AppSettings::systemTitleBar(); // the same for all windows until the next start
    return replaces;
#else
    return false;
#endif
}

void TitleBar::mousePressEvent(QMouseEvent* event)
{
    if (!replacesLinuxFrame()) return QWidget::mousePressEvent(event);
    const Part part = partAt(event->pos());
    m_mayMove = part == Part::Empty && event->button() == Qt::LeftButton;
    m_pressedAt = event->pos();
    if (part == Part::Icon || (part == Part::Empty && event->button() == Qt::RightButton)) showWindowMenu(event->globalPosition().toPoint());
}

void TitleBar::mouseMoveEvent(QMouseEvent* event)
{
    // Not at once, because the system then keeps the mouse, and there would be no double click.
    if (!m_mayMove || (event->pos() - m_pressedAt).manhattanLength() < QApplication::startDragDistance()) return;
    m_mayMove = false;
    if (QWindow* handle = window()->windowHandle()) handle->startSystemMove();
}

void TitleBar::mouseReleaseEvent(QMouseEvent*) { m_mayMove = false; }

void TitleBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    m_mayMove = false;
    if (replacesLinuxFrame() && m_maximize && event->button() == Qt::LeftButton && partAt(event->pos()) == Part::Empty) m_maximize->click();
}

void TitleBar::showWindowMenu(const QPoint& globalPos)
{
    QMenu menu(this);
    if (m_maximize) {
        connect(menu.addAction(tr("Minimize")), &QAction::triggered, m_minimize, &QAbstractButton::click);
        connect(menu.addAction(window()->isMaximized() ? tr("Restore") : tr("Maximize")), &QAction::triggered, m_maximize, &QAbstractButton::click);
        menu.addSeparator();
    }
    QAction* close = menu.addAction(tr("Close"));
    if (menu.exec(globalPos) == close) m_close->click(); // may delete the window, so it comes last
}

// --- Edges on Linux ---------------------------------------------------------

ResizeEdge::ResizeEdge(QWidget* window, Qt::Edges edges)
    : QWidget(window)
    , m_edges(edges)
{
    window->installEventFilter(this);
    place();
}

void ResizeEdge::addTo(QWidget* window)
{
    for (const Qt::Edges edges : {Qt::Edges(Qt::TopEdge), Qt::Edges(Qt::BottomEdge), Qt::Edges(Qt::LeftEdge), Qt::Edges(Qt::RightEdge),
                                  Qt::TopEdge | Qt::LeftEdge, Qt::BottomEdge | Qt::RightEdge, Qt::TopEdge | Qt::RightEdge,
                                  Qt::BottomEdge | Qt::LeftEdge}) {
        new ResizeEdge(window, edges);
    }
}

void ResizeEdge::place()
{
    constexpr int corner = 2 * kEdge;
    const QWidget* w = parentWidget();
    const bool left = m_edges & Qt::LeftEdge, right = m_edges & Qt::RightEdge, top = m_edges & Qt::TopEdge, bottom = m_edges & Qt::BottomEdge;
    const bool upright = left || right, level = top || bottom;
    if (upright && level) {
        setGeometry(left ? 0 : w->width() - corner, top ? 0 : w->height() - corner, corner, corner);
        // Only an L, so that it doesn't cover a button in the corner
        setMask(QRegion(rect()) - QRegion(left ? kEdge : 0, top ? kEdge : 0, corner - kEdge, corner - kEdge));
    } else if (upright) {
        setGeometry(left ? 0 : w->width() - kEdge, corner, kEdge, w->height() - 2 * corner);
    } else {
        setGeometry(corner, top ? 0 : w->height() - kEdge, w->width() - 2 * corner, kEdge);
    }

    const bool fixed = w->minimumSize() == w->maximumSize();
    setAttribute(Qt::WA_TransparentForMouseEvents, fixed);
    if (fixed) unsetCursor();
    else setCursor(!level ? Qt::SizeHorCursor : !upright ? Qt::SizeVerCursor : left == top ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
    setVisible(!(w->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen)));
    raise();
}

bool ResizeEdge::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::WindowStateChange:
        place();
        break;
    case QEvent::ChildAdded: // such as a panel that comes back into the window, which would cover the edge
        QTimer::singleShot(0, this, &ResizeEdge::raise);
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void ResizeEdge::paintEvent(QPaintEvent*)
{
    // The line that a frame of the system would have
    QPainter p(this);
    const QColor line = ThemeManager::instance()->currentTheme().borderColor;
    if (m_edges & Qt::TopEdge) p.fillRect(0, 0, width(), 1, line);
    if (m_edges & Qt::BottomEdge) p.fillRect(0, height() - 1, width(), 1, line);
    if (m_edges & Qt::LeftEdge) p.fillRect(0, 0, 1, height(), line);
    if (m_edges & Qt::RightEdge) p.fillRect(width() - 1, 0, 1, height(), line);
}

void ResizeEdge::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    if (QWindow* handle = window()->windowHandle()) handle->startSystemResize(m_edges);
}

// --- The window under the bar -----------------------------------------------

#ifdef Q_OS_WIN
namespace {

/// Qt counts on no frame around such a window. With these styles, Windows moves, resizes, snaps, and animates it as any other.
void keepNative(HWND handle, bool resizesToScreen)
{
    const LONG_PTR style = GetWindowLongPtrW(handle, GWL_STYLE);
    const LONG_PTR wanted = WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | (resizesToScreen ? WS_MINIMIZEBOX | WS_MAXIMIZEBOX : 0);
    SetWindowLongPtrW(handle, GWL_STYLE, (style & ~static_cast<LONG_PTR>(WS_POPUP)) | wanted);
    const MARGINS shadow{0, 0, 1, 0}; // only a window with some frame has one
    DwmExtendFrameIntoClientArea(handle, &shadow);
    SetWindowPos(handle, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

/// Answer what Windows asks about the frame of a window. `bar` may be null until the window is shown.
bool answer(const QWidget& w, TitleBar* bar, const MSG* m, qintptr* result)
{
    CaptionButton* maximize = bar ? bar->maximizeButton() : nullptr;
    const bool blocked = QApplication::activeModalWidget() && QApplication::activeModalWidget() != &w;
    switch (m->message) {
    case WM_NCCALCSIZE: {
        if (!m->wParam) break;
        // The whole window is ours. A maximized one reaches past the screen, so it ends at the taskbar.
        RECT& area = reinterpret_cast<NCCALCSIZE_PARAMS*>(m->lParam)->rgrc[0];
        if (IsZoomed(m->hwnd)) {
            MONITORINFO screen{};
            screen.cbSize = sizeof screen;
            if (GetMonitorInfoW(MonitorFromRect(&area, MONITOR_DEFAULTTONEAREST), &screen)) {
                area.left = std::max(area.left, screen.rcWork.left);
                area.top = std::max(area.top, screen.rcWork.top);
                area.right = std::min(area.right, screen.rcWork.right);
                area.bottom = std::min(area.bottom, screen.rcWork.bottom);
                // A taskbar that hides itself only comes back if the window leaves it an edge.
                APPBARDATA taskbar{};
                taskbar.cbSize = sizeof taskbar;
                if (SHAppBarMessage(ABM_GETSTATE, &taskbar) & ABS_AUTOHIDE) --area.bottom;
            }
        }
        *result = 0;
        return true;
    }
    case WM_NCHITTEST: {
        POINT native{GET_X_LPARAM(m->lParam), GET_Y_LPARAM(m->lParam)};
        ScreenToClient(m->hwnd, &native);
        const QPoint at = (QPointF(native.x, native.y) / w.devicePixelRatioF()).toPoint();
        const bool resizable = w.minimumSize() != w.maximumSize() && !IsZoomed(m->hwnd);
        if (resizable) {
            const bool left = at.x() < kEdge, right = at.x() >= w.width() - kEdge;
            const bool top = at.y() < kEdge, bottom = at.y() >= w.height() - kEdge;
            if (left || right || top || bottom) {
                *result = top      ? (left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP)
                          : bottom ? (left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM)
                          : left   ? HTLEFT
                                   : HTRIGHT;
                return true;
            }
        }
        *result = HTCLIENT;
        const QPoint inBar = bar ? bar->mapFrom(&w, at) : QPoint(-1, -1);
        if (bar && bar->rect().contains(inBar)) {
            const TitleBar::Part part = bar->partAt(inBar);
            if (maximize && maximize->geometry().contains(inBar)) *result = HTMAXBUTTON; // Windows 11 offers its layouts there
            else if (part == TitleBar::Part::Icon) *result = HTSYSMENU;
            else if (part == TitleBar::Part::Empty) *result = HTCAPTION;
        }
        return true;
    }
    case WM_NCMOUSEMOVE: {
        if (!maximize) break;
        const bool over = m->wParam == HTMAXBUTTON && !blocked;
        maximize->setNativeState(over, over && maximize->isNativePressed());
        TRACKMOUSEEVENT leave{sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, m->hwnd, 0};
        TrackMouseEvent(&leave);
        break;
    }
    case WM_NCMOUSELEAVE:
    case WM_MOUSEMOVE:
        if (maximize) maximize->setNativeState(false, false);
        break;
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
        if (!maximize || m->wParam != HTMAXBUTTON) break;
        if (!blocked) maximize->setNativeState(true, true);
        *result = 0;
        return true;
    case WM_NCLBUTTONUP:
        if (!maximize || m->wParam != HTMAXBUTTON) break;
        if (maximize->isNativePressed()) {
            maximize->setNativeState(false, false);
            maximize->click();
        }
        *result = 0;
        return true;
    default:
        break;
    }
    return false;
}

} // namespace
#endif

// --- IdeWindow -----------------------------------------------------------

IdeWindow::IdeWindow(QWidget* parent)
    : QMainWindow(parent)
{
#ifdef Q_OS_WIN
    const bool ownBar = true;
#else
    const bool ownBar = TitleBar::replacesLinuxFrame();
#endif
    if (!ownBar) {
        m_menus = QMainWindow::menuBar();
        return;
    }
    if (withoutFrame()) setWindowFlag(Qt::FramelessWindowHint);
    m_bar = new TitleBar(this, TitleBar::Kind::Window);
    m_menus = m_bar->menus();
    setMenuWidget(m_bar);
    connect(m_bar->maximizeButton(), &QAbstractButton::clicked, this, [this] { setMaximized(!isMaximized()); });
    if (TitleBar::replacesLinuxFrame()) ResizeEdge::addTo(this);
}

void IdeWindow::setMaximized(bool on)
{
#ifdef Q_OS_WIN
    if (nativeWindows()) {
        m_maximizeWhenShown = on && !isVisible();
        if (isVisible()) showNative(this, on ? SW_MAXIMIZE : SW_RESTORE);
        return;
    }
#endif
    setWindowState(on ? windowState() | Qt::WindowMaximized : windowState() & ~Qt::WindowMaximized);
}

// Behind what Qt saves for the normal place of a maximized window. Qt itself would take off a frame that this one doesn't have.
static const QByteArray kMaximizedMark = "maximized";

QByteArray IdeWindow::savePlace() const
{
#ifdef Q_OS_WIN
    if (nativeWindows() && m_normalPlace.isValid() && (isMaximized() || isMinimized())) {
        QWidget normal;
        normal.setGeometry(m_normalPlace);
        return isMaximized() ? normal.saveGeometry() + kMaximizedMark : normal.saveGeometry();
    }
#endif
    return saveGeometry();
}

/// The normal place in what saveGeometry() wrote, or nothing if it can't be read.
static QRect savedNormalPlace(const QByteArray& saved)
{
    QDataStream in(saved);
    in.setVersion(QDataStream::Qt_4_0);
    quint32 magic = 0;
    quint16 major = 0, minor = 0;
    QRect frame, normal;
    in >> magic >> major >> minor >> frame >> normal;
    return in.status() == QDataStream::Ok && magic == 0x01D9D0CB && major >= 1 ? normal : QRect();
}

bool IdeWindow::restorePlace(const QByteArray& saved)
{
    if (!restoreGeometry(saved)) return false;
    const bool maximized = isMaximized() || saved.endsWith(kMaximizedMark);
    if (isMaximized()) setWindowState(windowState() & ~Qt::WindowMaximized);

    // restoreGeometry() keeps room above the window for the title bar of the system, so a window at the top of the screen would
    // come back a title bar lower, and shorter. This one has no such bar: it goes back where it was, as long as that is on a screen.
    QRect place = savedNormalPlace(saved);
    QScreen* screen = place.isValid() ? QGuiApplication::screenAt(place.center()) : nullptr;
    if (!screen) screen = this->screen();
    if (place.isValid() && screen) {
        const QRect room = screen->availableGeometry();
        place.setSize(place.size().boundedTo(room.size()));
        place.moveLeft(std::clamp(place.left(), room.left(), room.right() + 1 - place.width()));
        place.moveTop(std::clamp(place.top(), room.top(), room.bottom() + 1 - place.height()));
        setGeometry(place);
    }

    if (maximized) setMaximized(true);
    return true;
}

bool IdeWindow::event(QEvent* event)
{
    const bool done = QMainWindow::event(event);
    switch (event->type()) {
    case QEvent::WindowTitleChange:
    case QEvent::ModifiedChange:
    case QEvent::WindowIconChange:
    case QEvent::WindowActivate:
    case QEvent::WindowDeactivate:
    case QEvent::WindowStateChange:
        if (m_bar) m_bar->refresh();
        break;
#ifdef Q_OS_WIN
    case QEvent::Move:
    case QEvent::Resize:
        if (nativeWindows() && internalWinId()) {
            const HWND handle = reinterpret_cast<HWND>(internalWinId());
            if (!IsZoomed(handle) && !IsIconic(handle)) m_normalPlace = geometry();
        }
        break;
    case QEvent::Show:
        if (m_maximizeWhenShown) {
            // Windows has to show it first. Nobody needs to see that.
            m_maximizeWhenShown = false;
            const HWND handle = reinterpret_cast<HWND>(winId());
            const auto cloak = [handle](BOOL on) { DwmSetWindowAttribute(handle, DWMWA_CLOAK, &on, sizeof on); };
            cloak(TRUE);
            QTimer::singleShot(0, this, [this, cloak] {
                setMaximized(true);
                cloak(FALSE);
            });
        }
        break;
    case QEvent::WinIdChange: // also when the canvas first needs OpenGL, which makes Qt create the window again
        if (m_bar && nativeWindows() && internalWinId()) keepNative(reinterpret_cast<HWND>(internalWinId()), true);
        break;
#endif
    default:
        break;
    }
    return done;
}

bool IdeWindow::nativeEvent(const QByteArray& type, void* message, qintptr* result)
{
#ifdef Q_OS_WIN
    const MSG* m = static_cast<MSG*>(message);
    if (m_bar && nativeWindows() && internalWinId() && m->hwnd == reinterpret_cast<HWND>(internalWinId())
        && answer(*this, m_bar, m, result)) {
        return true;
    }
#endif
    return QMainWindow::nativeEvent(type, message, result);
}

// --- Dialogs ----------------------------------------------------------------

#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
namespace {

#ifdef Q_OS_WIN
void colorFrame(const QWidget* window)
{
    if (!window->internalWinId()) return;
    const Qt::WindowType type = window->windowType();
    if (type != Qt::Window && type != Qt::Dialog && type != Qt::Tool) return;
    const ThemeColors& t = ThemeManager::instance()->currentTheme();
    const auto set = [&](DWORD attribute, const QColor& color) {
        const COLORREF value = RGB(color.red(), color.green(), color.blue());
        DwmSetWindowAttribute(reinterpret_cast<HWND>(window->internalWinId()), attribute, &value, sizeof value); // fails before Windows 11
    };
    set(DWMWA_BORDER_COLOR, t.borderColor);
    set(DWMWA_CAPTION_COLOR, t.surfaceBg);
    set(DWMWA_TEXT_COLOR, t.textPrimary);
}
#endif

TitleBar* barOf(const QWidget* dialog) { return dialog->findChild<TitleBar*>(QString(), Qt::FindDirectChildrenOnly); }

/// Watches every window of the program, because Qt makes some itself, such as message boxes.
class DialogFrames : public QObject
#ifdef Q_OS_WIN
    , public QAbstractNativeEventFilter
#endif
{
public:
    using QObject::QObject;

    bool eventFilter(QObject* object, QEvent* event) override
    {
#ifdef Q_OS_LINUX
        if (event->type() == QEvent::Expose && object->isWindowType()) {
            if (QWidget* shown = QWidget::find(static_cast<QWindow*>(object)->winId())) keepPlace(shown);
        }
#endif
        if (!object->isWidgetType()) return false;
        auto* w = static_cast<QWidget*>(object);
        if (!w->isWindow()) return false;
        const bool dialog = w->windowType() == Qt::Dialog;
        switch (event->type()) {
        case QEvent::WindowTitleChange:
            // The first time, it has no window of the system yet. It can only lose its frame then.
            if (dialog && withoutFrame() && !w->testAttribute(Qt::WA_WState_Created)) w->setWindowFlag(Qt::FramelessWindowHint);
            [[fallthrough]];
        case QEvent::WindowActivate:
        case QEvent::WindowDeactivate:
        case QEvent::WindowStateChange:
#ifdef Q_OS_LINUX
            if (event->type() == QEvent::WindowStateChange) w->setProperty(kNew, false);
            keepPlace(w);
#endif
            if (TitleBar* bar = dialog ? barOf(w) : nullptr) bar->refresh();
            break;
#ifdef Q_OS_WIN
        case QEvent::WinIdChange:
            if (dialog && ours(w) && w->internalWinId()) keepNative(reinterpret_cast<HWND>(w->internalWinId()), canMaximize(w));
            break;
#endif
        case QEvent::Polish: // before it gets its size
            if (dialog) addBar(w);
            break;
        case QEvent::Show:
            if (dialog) addBar(w);
#ifdef Q_OS_LINUX
            w->setProperty(kNew, !(w->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen)));
#endif
#ifdef Q_OS_WIN
            if (nativeWindows()) colorFrame(w);
#endif
            break;
        default:
            break;
        }
        return false;
    }

#ifdef Q_OS_WIN
    bool nativeEventFilter(const QByteArray&, void* message, qintptr* result) override
    {
        const MSG* m = static_cast<MSG*>(message);
        switch (m->message) {
        case WM_NCCALCSIZE:
        case WM_NCHITTEST:
        case WM_NCMOUSEMOVE:
        case WM_NCMOUSELEAVE:
        case WM_NCLBUTTONDOWN:
        case WM_NCLBUTTONDBLCLK:
        case WM_NCLBUTTONUP:
        case WM_MOUSEMOVE:
            break;
        default:
            return false;
        }
        const QWidget* w = QWidget::find(reinterpret_cast<WId>(m->hwnd));
        return w && w->isWindow() && w->windowType() == Qt::Dialog && ours(w) && answer(*w, barOf(w), m, result);
    }
#endif

private:
    static bool ours(const QWidget* w) { return withoutFrame() && w->windowFlags().testFlag(Qt::FramelessWindowHint); }

#ifdef Q_OS_LINUX
    /// Set from when a window is shown until it has its place.
    static constexpr const char* kNew = "leNewWindow";

    /// On X11, Qt can take a new window without a frame to be at 0, 0, wherever it is. Moving it and opening lists in it would then
    /// start from there. Only for new windows, because one that is being maximized or restored is at 0, 0 for a moment too.
    static void keepPlace(QWidget* w)
    {
        if (!w->property(kNew).toBool() || QGuiApplication::platformName() != QLatin1String("xcb") || !w->isWindow() || !ours(w)) return;
        if (w->windowType() != Qt::Dialog && w->windowType() != Qt::Window) return;
        QWindow* handle = w->windowHandle();
        if (!handle || !handle->position().isNull() || w->pos().isNull()) return;
        w->setProperty(kNew, false);
        handle->setPosition(w->pos());
    }
#endif

    static void addBar(QWidget* w)
    {
        // The dialogs for files belong to the system.
        if (!w->layout() || w->layout()->menuBar() || w->testAttribute(Qt::WA_DontShowOnScreen) || (withoutFrame() && !ours(w))) return;
        auto* bar = new TitleBar(w, TitleBar::Kind::Dialog);
        w->layout()->setMenuBar(bar);
        if (bar->maximizeButton()) {
            connect(bar->maximizeButton(), &QAbstractButton::clicked, w, [w] {
#ifdef Q_OS_WIN
                if (nativeWindows()) showNative(w, w->isMaximized() ? SW_RESTORE : SW_MAXIMIZE);
#else
                w->setWindowState(w->windowState() ^ Qt::WindowMaximized);
#endif
            });
        }
        if (TitleBar::replacesLinuxFrame()) ResizeEdge::addTo(w);
        if (w->testAttribute(Qt::WA_Resized)) w->resize(w->width(), w->height() + TitleBar::Height); // it asked for that much below the bar
    }
};

} // namespace
#endif

void TitleBar::installForDialogs()
{
#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
    static bool installed = false;
    if (installed || !qApp) return;
#ifdef Q_OS_LINUX
    if (!replacesLinuxFrame()) return;
#endif
    installed = true;
    auto* frames = new DialogFrames(qApp);
    qApp->installEventFilter(frames);
#ifdef Q_OS_WIN
    if (!nativeWindows()) return;
    qApp->installNativeEventFilter(frames);
    QObject::connect(ThemeManager::instance(), &ThemeManager::themeChanged, qApp, [] {
        for (const QWidget* w : QApplication::topLevelWidgets()) colorFrame(w);
    });
#endif
#endif
}
