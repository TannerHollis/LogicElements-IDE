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
    const int maxVal = maximum();
    const int curVal = value();
    const double pct = maxVal > 0 ? 100.0 * curVal / maxVal : 0.0;

    // The accent color, unless how full it is says something
    QColor borderColor = theme.borderColor;
    QColor fillStart = theme.primaryAccent;
    QColor fillEnd = theme.isDark ? theme.primaryAccent.darker(130) : theme.primaryAccent.lighter(115);
    const bool hasZones = m_colorMode == MeterColorMode::ThreeZoneRAM;
    if (m_overBudget || hasZones) {
        const Tone tone = m_overBudget || pct >= 100.0 ? Tone::Error : pct >= 85.0 ? Tone::Warning : Tone::Success;
        borderColor = ThemeColors::fill(tone);
        fillStart = borderColor.lighter(110);
        fillEnd = borderColor.darker(110);
    }

    // Groove background & border
    p.setPen(borderColor);
    p.setBrush(theme.surfaceBg);
    p.drawRoundedRect(r, 2.0, 2.0);

    // Fill chunk
    QRectF filled;
    if (maxVal > 0 && curVal > 0) {
        double ratio = qBound(0.0, (double)curVal / (double)maxVal, 1.0);
        qreal fillW = r.width() * ratio;
        if (fillW > 0.0) {
            filled = QRectF(r.x(), r.y(), fillW, r.height());
            QLinearGradient grad(filled.topLeft(), filled.bottomLeft());
            grad.setColorAt(0.0, fillStart);
            grad.setColorAt(1.0, fillEnd);
            p.setPen(Qt::NoPen);
            p.setBrush(grad);
            p.drawRoundedRect(filled, 2.0, 2.0);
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

    const auto write = [&](const QColor& ink, const QRect& where) {
        p.setPen(ink);
        p.drawText(where, Qt::AlignCenter, txt);
    };
    if (theme.isDark) {
        write(QColor(0, 0, 0, 190), rect().translated(1, 1)); // a shadow, for contrast over the filled part
        write(Qt::white, rect());
    } else {
        const QRegion part(filled.toRect());
        p.setClipRegion(QRegion(rect()) - part);
        write(theme.textPrimary, rect());
        p.setClipRegion(part);
        write(ThemeColors::inkOn(fillStart), rect());
    }
}
