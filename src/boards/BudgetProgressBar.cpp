#include "stdafx.h"
#include "BudgetProgressBar.h"
#include "../styles/ThemeManager.h"
#include <QtGui/QPainter>
#include <QtGui/QLinearGradient>

BudgetProgressBar::BudgetProgressBar(QWidget* parent)
    : QProgressBar(parent)
    , m_overBudget(false)
    , m_colorMode(MeterColorMode::ThemeAccent)
{
    setTextVisible(false);
    setFixedHeight(16);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void BudgetProgressBar::setColorMode(MeterColorMode mode)
{
    if (m_colorMode != mode) {
        m_colorMode = mode;
        update();
    }
}

void BudgetProgressBar::setCustomText(const QString& text)
{
    if (m_customText != text) {
        m_customText = text;
        update();
    }
}

void BudgetProgressBar::setOverBudget(bool over)
{
    if (m_overBudget != over) {
        m_overBudget = over;
        update();
    }
}

void BudgetProgressBar::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const auto& theme = ThemeManager::instance()->currentTheme();

    QRectF r(0.5, 0.5, width() - 1.0, height() - 1.0);
    QColor bgColor = theme.surfaceBg;
    QColor borderColor = m_overBudget ? QColor(0xd3, 0x2f, 0x2f) : theme.borderColor;
    QColor fillStart = m_overBudget ? QColor(0xd3, 0x2f, 0x2f) : theme.primaryAccent;
    QColor fillEnd = m_overBudget ? QColor(0xb7, 0x1c, 0x1c) : (theme.isDark ? theme.primaryAccent.darker(130) : theme.primaryAccent.lighter(115));

    int maxVal = maximum();
    int curVal = value();
    double pct = (maxVal > 0) ? (((double)curVal / (double)maxVal) * 100.0) : 0.0;

    if (m_colorMode == MeterColorMode::ThreeZoneRAM) {
        if (m_overBudget || pct >= 100.0) {
            borderColor = QColor(0xd3, 0x2f, 0x2f);
            fillStart   = QColor(0xd3, 0x2f, 0x2f);
            fillEnd     = QColor(0xb7, 0x1c, 0x1c);
        } else if (pct >= 85.0) {
            borderColor = QColor(0xff, 0xb3, 0x00);
            fillStart   = QColor(0xff, 0xb3, 0x00);
            fillEnd     = QColor(0xf5, 0x7f, 0x17);
        } else {
            borderColor = QColor(0x38, 0x8e, 0x3c);
            fillStart   = QColor(0x43, 0xa0, 0x47);
            fillEnd     = QColor(0x2e, 0x7d, 0x32);
        }
    }

    // Groove background & border
    p.setPen(borderColor);
    p.setBrush(bgColor);
    p.drawRoundedRect(r, 2.0, 2.0);

    // Fill chunk
    if (maxVal > 0 && curVal > 0) {
        double ratio = qBound(0.0, (double)curVal / (double)maxVal, 1.0);
        qreal fillW = r.width() * ratio;
        if (fillW > 0.0) {
            QRectF fillRect(r.x(), r.y(), fillW, r.height());
            QLinearGradient grad(fillRect.topLeft(), fillRect.bottomLeft());
            grad.setColorAt(0.0, fillStart);
            grad.setColorAt(1.0, fillEnd);
            p.setPen(Qt::NoPen);
            p.setBrush(grad);
            p.drawRoundedRect(fillRect, 2.0, 2.0);
        }
    }

    // Draw usage and budget text centered inside the bar
    QString txt = m_customText;
    if (txt.isEmpty()) {
        txt = QString("%1 / %2").arg(curVal).arg(maxVal);
    }

    QFont font = p.font();
    font.setFamily("Consolas");
    font.setStyleHint(QFont::Monospace);
    font.setPixelSize(10);
    font.setBold(true);
    p.setFont(font);

    QRect textRect = rect();
    // Drop shadow for contrast over both filled and empty portions of the bar
    p.setPen(QColor(0, 0, 0, 190));
    p.drawText(textRect.translated(1, 1), Qt::AlignCenter, txt);

    // Foreground text
    p.setPen(m_overBudget ? QColor(0xff, 0xcc, 0xcc) : (theme.isDark ? QColor(0xff, 0xff, 0xff) : theme.textPrimary));
    p.drawText(textRect, Qt::AlignCenter, txt);
}
