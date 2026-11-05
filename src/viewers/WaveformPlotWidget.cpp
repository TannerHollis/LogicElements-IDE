#include "stdafx.h"
#include "WaveformPlotWidget.h"
#include "WaveformCanvas.h"

#include <QtWidgets/QColorDialog>
#include <QtWidgets/QMenu>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtCore/QMimeData>
#include <QtCore/QJsonArray>

namespace LogicElements {

QJsonObject EventSignalData::toJson() const
{
    QJsonObject obj;
    obj["name"] = name;
    obj["address"] = address;
    obj["alias"] = alias;
    obj["is_digital"] = isDigital;

    QJsonArray tsArr;
    for (qint64 t : timestampsUs) {
        tsArr.append(t);
    }
    obj["timestamps_us"] = tsArr;

    QJsonArray valArr;
    for (float v : values) {
        valArr.append(static_cast<double>(v));
    }
    obj["values"] = valArr;
    return obj;
}

EventSignalData EventSignalData::fromJson(const QJsonObject& obj)
{
    EventSignalData sig;
    sig.name = obj.value("name").toString();
    sig.address = obj.value("address").toString();
    sig.alias = obj.value("alias").toString();
    sig.isDigital = obj.value("is_digital").toBool(true);

    QJsonArray tsArr = obj.value("timestamps_us").toArray();
    for (const auto& v : tsArr) {
        sig.timestampsUs.append(v.toVariant().toLongLong());
    }

    QJsonArray valArr = obj.value("values").toArray();
    for (const auto& v : valArr) {
        sig.values.append(static_cast<float>(v.toDouble()));
    }
    return sig;
}

// =============================================================================
// WaveformPlotWidget Implementation
// =============================================================================

WaveformPlotWidget::WaveformPlotWidget(int plotIndex, QWidget* parent)
    : QWidget(parent)
    , m_plotIndex(plotIndex)
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(3);

    // Header bar (Title + Close Button)
    auto* headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(4, 2, 4, 2);

    m_titleLabel = new QLabel(QString("Graph Plot %1").arg(m_plotIndex), this);
    m_titleLabel->setStyleSheet("font-weight: bold; color: #E0E0E0; font-size: 11px;");
    headerLayout->addWidget(m_titleLabel);

    headerLayout->addStretch();

    m_closeBtn = new QPushButton("X", this);
    m_closeBtn->setFixedSize(20, 20);
    m_closeBtn->setToolTip("Remove this graph display");
    m_closeBtn->setStyleSheet(
        "QPushButton { background-color: transparent; color: #888899; border: none; font-weight: bold; font-size: 11px; }"
        "QPushButton:hover { background-color: #D32F2F; color: #FFFFFF; border-radius: 2px; }"
    );
    connect(m_closeBtn, &QPushButton::clicked, this, [this]() {
        emit removePlotRequested(this);
    });
    headerLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(headerLayout);

    // Legend container
    m_legendContainer = new QWidget(this);
    m_legendContainer->setStyleSheet("background-color: #202024; border-radius: 3px;");
    m_legendLayout = new QHBoxLayout(m_legendContainer);
    m_legendLayout->setContentsMargins(6, 3, 6, 3);
    m_legendLayout->setSpacing(8);
    mainLayout->addWidget(m_legendContainer);

    // Canvas
    m_canvas = new WaveformCanvas(this);
    connect(m_canvas, &WaveformCanvas::signalDropped, this, [this](const QString& addr) {
        addSignal(addr);
    });
    mainLayout->addWidget(m_canvas, 1);

    setStyleSheet(
        "WaveformPlotWidget { background-color: #1F1F23; border: 1px solid #33333C; border-radius: 4px; }"
    );

    updateLegend();
}

void WaveformPlotWidget::setPlotTitle(const QString& title)
{
    if (m_titleLabel) {
        m_titleLabel->setText(title);
    }
}

QString WaveformPlotWidget::plotTitle() const
{
    return m_titleLabel ? m_titleLabel->text() : QString();
}

void WaveformPlotWidget::setAvailableSignals(const QList<EventSignalData>& allSignals, qint64 triggerTimeUs)
{
    m_allSignals.clear();
    for (const auto& sig : allSignals) {
        m_allSignals.insert(sig.address, sig);
    }
    m_triggerTimeUs = triggerTimeUs;
    syncCanvas();
}

QColor WaveformPlotWidget::defaultColorForIndex(int idx) const
{
    static const QVector<QColor> palette = {
        QColor("#00E5FF"), // Cyan
        QColor("#FFEA00"), // Yellow
        QColor("#00E676"), // Emerald Green
        QColor("#FF9100"), // Orange
        QColor("#F50057"), // Magenta
        QColor("#AEEA00"), // Lime
        QColor("#D500F9"), // Purple
        QColor("#40C4FF")  // Light Blue
    };
    return palette.at(idx % palette.size());
}

void WaveformPlotWidget::addSignal(const QString& address, const QColor& color, bool visible)
{
    if (address.isEmpty() || m_activeAddresses.contains(address)) return;

    m_activeAddresses.append(address);
    m_colors[address] = color.isValid() ? color : defaultColorForIndex(m_activeAddresses.size() - 1);
    m_visibility[address] = visible;

    updateLegend();
    syncCanvas();
    emit signalAdded(address);
    emit plotStateChanged();
}

void WaveformPlotWidget::removeSignal(const QString& address)
{
    if (!m_activeAddresses.contains(address)) return;

    m_activeAddresses.removeAll(address);
    m_colors.remove(address);
    m_visibility.remove(address);

    updateLegend();
    syncCanvas();
    emit signalRemoved(address);
    emit plotStateChanged();
}

bool WaveformPlotWidget::hasSignal(const QString& address) const
{
    return m_activeAddresses.contains(address);
}

void WaveformPlotWidget::clearPlotSignals()
{
    m_activeAddresses.clear();
    m_colors.clear();
    m_visibility.clear();
    updateLegend();
    syncCanvas();
    emit plotStateChanged();
}

QColor WaveformPlotWidget::signalColor(const QString& address) const
{
    return m_colors.value(address, QColor("#00E5FF"));
}

void WaveformPlotWidget::setSignalColor(const QString& address, const QColor& color)
{
    if (m_activeAddresses.contains(address) && color.isValid()) {
        m_colors[address] = color;
        updateLegend();
        syncCanvas();
        emit plotStateChanged();
    }
}

bool WaveformPlotWidget::isSignalVisible(const QString& address) const
{
    return m_visibility.value(address, true);
}

void WaveformPlotWidget::setSignalVisible(const QString& address, bool visible)
{
    if (m_activeAddresses.contains(address)) {
        m_visibility[address] = visible;
        updateLegend();
        syncCanvas();
        emit plotStateChanged();
    }
}

void WaveformPlotWidget::syncCanvas()
{
    if (m_canvas) {
        m_canvas->setSignals(m_allSignals, m_activeAddresses, m_colors, m_visibility, m_triggerTimeUs);
    }
}

void WaveformPlotWidget::updateLegend()
{
    // Clear old legend chips
    QLayoutItem* item;
    while ((item = m_legendLayout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            delete item->widget();
        }
        delete item;
    }

    if (m_activeAddresses.isEmpty()) {
        auto* emptyLabel = new QLabel("Legend: No signals plotted (Drag & drop signals here)", m_legendContainer);
        emptyLabel->setStyleSheet("color: #7E7E8E; font-size: 10px; font-style: italic;");
        m_legendLayout->addWidget(emptyLabel);
        m_legendLayout->addStretch();
        return;
    }

    auto* legendTitle = new QLabel("Legend:", m_legendContainer);
    legendTitle->setStyleSheet("color: #A0A0B0; font-size: 10px; font-weight: bold;");
    m_legendLayout->addWidget(legendTitle);

    for (const QString& addr : m_activeAddresses) {
        QString displayName = addr;
        if (m_allSignals.contains(addr)) {
            const auto& sig = m_allSignals.value(addr);
            displayName = sig.alias.isEmpty() ? sig.address : QString("%1 (%2)").arg(sig.alias, sig.address);
        }

        QColor col = signalColor(addr);
        bool vis = isSignalVisible(addr);

        // Chip widget
        auto* chip = new QWidget(m_legendContainer);
        chip->setStyleSheet("background-color: #2B2B32; border: 1px solid #3D3D48; border-radius: 3px;");
        auto* chipLayout = new QHBoxLayout(chip);
        chipLayout->setContentsMargins(4, 2, 4, 2);
        chipLayout->setSpacing(5);

        // Color Picker Swatch Button
        auto* colorBtn = new QPushButton(chip);
        colorBtn->setFixedSize(14, 14);
        colorBtn->setToolTip("Click to choose signal trace color");
        colorBtn->setStyleSheet(QString("background-color: %1; border: 1px solid #FFFFFF; border-radius: 2px;").arg(col.name()));
        connect(colorBtn, &QPushButton::clicked, this, [this, addr]() {
            onColorPickerClicked(addr);
        });
        chipLayout->addWidget(colorBtn);

        // Visibility Toggle Button (Eye / Hide)
        auto* visBtn = new QPushButton(vis ? "Visible" : "Hidden", chip);
        visBtn->setCheckable(true);
        visBtn->setChecked(vis);
        visBtn->setToolTip(vis ? "Click to hide signal waveform" : "Click to show signal waveform");
        visBtn->setStyleSheet(
            QString("QPushButton { font-size: 9px; padding: 1px 4px; border: none; background-color: %1; color: %2; border-radius: 2px; }")
            .arg(vis ? "#0E639C" : "#454550", vis ? "#FFFFFF" : "#AAAAAA")
        );
        connect(visBtn, &QPushButton::clicked, this, [this, addr]() {
            onToggleVisibilityClicked(addr);
        });
        chipLayout->addWidget(visBtn);

        // Signal Name
        auto* nameLabel = new QLabel(displayName, chip);
        nameLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 10px;").arg(vis ? col.name() : "#777788"));
        chipLayout->addWidget(nameLabel);

        // Remove (X) Button
        auto* removeBtn = new QPushButton("x", chip);
        removeBtn->setFixedSize(14, 14);
        removeBtn->setToolTip("Remove signal from this graph");
        removeBtn->setStyleSheet(
            "QPushButton { background-color: transparent; color: #888899; border: none; font-weight: bold; font-size: 9px; }"
            "QPushButton:hover { background-color: #D32F2F; color: #FFFFFF; border-radius: 2px; }"
        );
        connect(removeBtn, &QPushButton::clicked, this, [this, addr]() {
            removeSignal(addr);
        });
        chipLayout->addWidget(removeBtn);

        m_legendLayout->addWidget(chip);
    }

    m_legendLayout->addStretch();
}

void WaveformPlotWidget::onColorPickerClicked(const QString& address)
{
    QColor curr = signalColor(address);
    QColor picked = QColorDialog::getColor(curr, this, QString("Choose Color for %1").arg(address));
    if (picked.isValid()) {
        setSignalColor(address, picked);
    }
}

void WaveformPlotWidget::onToggleVisibilityClicked(const QString& address)
{
    setSignalVisible(address, !isSignalVisible(address));
}

QJsonObject WaveformPlotWidget::saveState() const
{
    QJsonObject obj;
    obj["title"] = plotTitle();

    QJsonArray signalsArr;
    QJsonObject colorsObj;
    QJsonObject visObj;

    for (const QString& addr : m_activeAddresses) {
        signalsArr.append(addr);
        colorsObj[addr] = signalColor(addr).name();
        visObj[addr] = isSignalVisible(addr);
    }

    obj["signals"] = signalsArr;
    obj["colors"] = colorsObj;
    obj["visibility"] = visObj;
    return obj;
}

void WaveformPlotWidget::restoreState(const QJsonObject& obj)
{
    clearPlotSignals();
    setPlotTitle(obj.value("title").toString(QString("Graph Plot %1").arg(m_plotIndex)));

    QJsonObject colorsObj = obj.value("colors").toObject();
    QJsonObject visObj = obj.value("visibility").toObject();
    QJsonArray signalsArr = obj.value("signals").toArray();

    for (const auto& v : signalsArr) {
        QString addr = v.toString();
        QColor col = colorsObj.contains(addr) ? QColor(colorsObj.value(addr).toString()) : QColor();
        bool vis = visObj.contains(addr) ? visObj.value(addr).toBool(true) : true;
        addSignal(addr, col, vis);
    }
}

} // namespace LogicElements
