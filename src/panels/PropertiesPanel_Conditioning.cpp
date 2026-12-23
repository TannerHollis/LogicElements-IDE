#include "stdafx.h"
#include "../elements/ElementSpec.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "../elements/LogicNodes.h"
#include "DspPlotWidget.h"
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QComboBox>
#include <algorithm>
#include <cmath>

using namespace LogicElements;

namespace {
/** A number setting of a described node, or its default */
double setting(const NodeBase* node, const char* key)
{
    const ElementSpec* spec = ElementSpecs::find(node->nodeType());
    const SettingSpec* s = spec ? spec->setting(key) : nullptr;
    return s ? ElementSpecs::valueOrDefault(*s, *node).toDouble() : node->getProperty(key).toDouble();
}
}

void PropertiesPanel::addRateLimiterPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) { plot->setRateLimiterData(setting(node, "rising_rate"), setting(node, "falling_rate")); }, 130);
}

void PropertiesPanel::addDeadbandPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) { plot->setDeadbandData(setting(node, "threshold"), setting(node, "center")); }, 130);
}

void PropertiesPanel::addWashoutPlot(NodeBase* node)
{
    addSpecPlot([this, node](DspPlotWidget* plot) { plot->setWashoutStepResponse(setting(node, "alpha"), m_scanRateHz); }, 130);
}

void PropertiesPanel::addMovingAveragePlot(NodeBase* node)
{
    addSpecPlot([this, node](DspPlotWidget* plot) {
        const int size = qMax(1, int(setting(node, "window_size")));
        plot->setFirData(QVector<double>(size, 1.0 / size), m_scanRateHz);
    }, 130);
}

void PropertiesPanel::addLutPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        QVector<QPointF> points = ElementSpecs::lutPoints(node->getProperty("points", "0:0, 100:100"));
        std::sort(points.begin(), points.end(), [](const QPointF& a, const QPointF& b) { return a.x() < b.x(); });
        plot->setTransferCurveData(points);
    }, 130);
}
