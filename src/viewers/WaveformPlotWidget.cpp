#include "stdafx.h"
#include "WaveformPlotWidget.h"
#include "WaveformCanvas.h"
#include "../styles/ThemeManager.h"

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
    for (double v : values) {
        valArr.append(v);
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
        sig.values.append(v.toDouble());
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
    m_titleLabel->setProperty("role", "heading");
    headerLayout->addWidget(m_titleLabel);

    headerLayout->addStretch();

    m_closeBtn = new QPushButton("X", this);
    m_closeBtn->setFixedSize(20, 20);
    m_closeBtn->setToolTip("Remove this graph display");
    setRole(m_closeBtn, "close");
    connect(m_closeBtn, &QPushButton::clicked, this, [this]() {
        emit removePlotRequested(this);
    });
    headerLayout->addWidget(m_closeBtn);

    mainLayout->addLayout(headerLayout);

    // Legend container
    m_legendContainer = new QWidget(this);
    m_legendContainer->setObjectName("plotLegend");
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
    return PlotColors::trace(idx);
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
    return m_colors.value(address, PlotColors::trace(0));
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
    while (QLayoutItem* item = m_legendLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    if (m_activeAddresses.isEmpty()) {
        auto* empty = new QLabel("Legend: No signals plotted (Drag & drop signals here)", m_legendContainer);
        setRole(empty, "italic");
        m_legendLayout->addWidget(empty);
    } else {
        auto* title = new QLabel("Legend:", m_legendContainer);
        setRole(title, "strong");
        m_legendLayout->addWidget(title);
        for (const QString& address : m_activeAddresses) m_legendLayout->addWidget(createLegendEntry(address));
    }
    m_legendLayout->addStretch();
}

/// A signal in the legend: its color, whether it shows, its name, and a button to remove it. The style sheet knows the names.
QWidget* WaveformPlotWidget::createLegendEntry(const QString& address)
{
    const QColor color = signalColor(address);
    const bool isVisible = isSignalVisible(address);

    auto* entry = new QWidget(m_legendContainer);
    entry->setObjectName("plotTrace");
    auto* layout = new QHBoxLayout(entry);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(5);

    auto* colorBtn = new QPushButton(entry);
    colorBtn->setObjectName("plotSwatch");
    colorBtn->setFixedSize(14, 14);
    colorBtn->setToolTip("Click to choose signal trace color");
    colorBtn->setStyleSheet(QString("background-color: %1;").arg(color.name()));
    connect(colorBtn, &QPushButton::clicked, this, [this, address]() { onColorPickerClicked(address); });
    layout->addWidget(colorBtn);

    auto* showBtn = new QPushButton(isVisible ? "Visible" : "Hidden", entry);
    showBtn->setObjectName("plotShow");
    showBtn->setCheckable(true);
    showBtn->setChecked(isVisible);
    showBtn->setToolTip(isVisible ? "Click to hide signal waveform" : "Click to show signal waveform");
    connect(showBtn, &QPushButton::clicked, this, [this, address]() { onToggleVisibilityClicked(address); });
    layout->addWidget(showBtn);

    QString name = address;
    if (m_allSignals.contains(address)) {
        const EventSignalData& signal = m_allSignals[address];
        name = signal.alias.isEmpty() ? signal.address : QString("%1 (%2)").arg(signal.alias, signal.address);
    }
    auto* nameLabel = new QLabel(name, entry);
    setRole(nameLabel, "strong");
    if (isVisible) nameLabel->setStyleSheet(QString("color: %1;").arg(color.name()));
    layout->addWidget(nameLabel);

    auto* removeBtn = new QPushButton("x", entry);
    removeBtn->setFixedSize(14, 14);
    removeBtn->setToolTip("Remove signal from this graph");
    setRole(removeBtn, "close");
    connect(removeBtn, &QPushButton::clicked, this, [this, address]() { removeSignal(address); });
    layout->addWidget(removeBtn);
    return entry;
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
