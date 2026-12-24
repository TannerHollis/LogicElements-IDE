#include "stdafx.h"
#include "NewTabButton.h"
#include "../styles/ThemeManager.h"
#include <QtGui/QEnterEvent>
#include <QtGui/QPainter>

NewTabButton::NewTabButton(QWidget* parent)
    : QToolButton(parent)
{
    setObjectName("newTabButton");
    setToolTip("New tab (Ctrl+T)");
    setCursor(Qt::PointingHandCursor);
    setFixedSize(20, 20);
    setAttribute(Qt::WA_Hover, true);
    setStyleSheet(
        "QToolButton#newTabButton {"
        "    background-color: transparent;"
        "    border: none;"
        "    padding: 0px;"
        "    margin: 0px;"
        "}"
    );
}

void NewTabButton::enterEvent(QEnterEvent* event)
{
    QToolButton::enterEvent(event);
    update();
}

void NewTabButton::leaveEvent(QEvent* event)
{
    QToolButton::leaveEvent(event);
    update();
}

void NewTabButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const auto& theme = ThemeManager::instance()->currentTheme();
    if (isDown()) {
        p.setBrush(theme.isDark ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 30));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(rect(), 3, 3);
    } else if (underMouse()) {
        p.setBrush(theme.isDark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 18));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(rect(), 3, 3);
    }

    // Draw mathematically centered '+' vector glyph with theme accent on hover
    QColor plusColor = underMouse() ? theme.primaryAccent : (theme.isDark ? QColor(204, 204, 204) : QColor(80, 80, 80));
    p.setPen(QPen(plusColor, 1.5, Qt::SolidLine, Qt::RoundCap));

    const qreal cx = width() / 2.0;
    const qreal cy = height() / 2.0;
    const qreal arm = 4.0; // 8px line span + round caps = 9.5px total visual span

    p.drawLine(QPointF(cx - arm, cy), QPointF(cx + arm, cy));
    p.drawLine(QPointF(cx, cy - arm), QPointF(cx, cy + arm));
}
