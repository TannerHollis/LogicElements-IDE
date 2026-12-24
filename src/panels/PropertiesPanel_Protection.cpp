#include "stdafx.h"
#include "PropertiesPanel.h"
#include "../nodes/NodeBase.h"
#include "DspPlotWidget.h"

using namespace LogicElements;

// The plots of the measurement and protection elements; their rows come from their descriptions

void PropertiesPanel::addPidPlot(NodeBase* node)
{
    const double scanSec = 1.0 / m_scanRateHz; // the PID runs in every scan
    addSpecPlot([node, scanSec](DspPlotWidget* plot) {
        plot->setPidStepResponse(node->getProperty("kp", 1.0).toDouble(), node->getProperty("ki", 0.1).toDouble(), node->getProperty("kd", 0.05).toDouble(), scanSec,
                                 node->getProperty("min_output", 0.0).toDouble(), node->getProperty("max_output", 100.0).toDouble());
    }, 140);
}

void PropertiesPanel::addOvercurrentPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        plot->setOvercurrentData(node->getProperty("pickup", 1.0).toDouble(), node->getProperty("time_dial", 1.0).toDouble(),
                                 node->getProperty("curve_type", "IEC Very Inverse").toString(), node->getProperty("param_a", 13.5).toDouble(),
                                 node->getProperty("param_b", 0.0).toDouble(), node->getProperty("param_p", 1.0).toDouble());
    }, 140);
}

void PropertiesPanel::addDifferentialPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        auto value = [node](const char* key, const char* old, double standard) { return node->getProperty(key, node->getProperty(old, standard)).toDouble(); };
        plot->setDiff87Data(value("o87p", "pickup", 0.30), value("slp1", "slope1", 0.25), value("slp2", "slope2", 0.60), node->getProperty("irs1", 1.50).toDouble(),
                            node->getProperty("u87p", 0.0).toDouble(), node->getProperty("slope_from").toString().compare("Zero", Qt::CaseInsensitive) == 0);
    }, 140);
}

void PropertiesPanel::addMhoPlot(NodeBase* node)
{
    addSpecPlot([node](DspPlotWidget* plot) {
        plot->setDist21Data(node->getProperty("reach", 10.0).toDouble(), node->getProperty("line_angle", node->getProperty("angle", 75.0)).toDouble(),
                            node->getProperty("offset", 0.0).toDouble(), node->getProperty("offset_angle", 75.0).toDouble());
    }, 140);
}

void PropertiesPanel::addSpecPlot(std::function<void(DspPlotWidget*)> draw, int height)
{
    auto* plot = new DspPlotWidget();
    draw(plot);
    // Drawn again after each change of a setting; gone with the plot when the rows are made again
    connect(this, &PropertiesPanel::propertyChanged, plot, [plot, draw]() { draw(plot); });
    addPlotTableRow(plot, height);
}

void PropertiesPanel::addDistancePlot(NodeBase* node)
{
    auto* plot = new DspPlotWidget();
    auto updatePlot = [node, plot]() {
        auto shapeOf = [node](const char* key) {
            const QString s = node->getProperty(key).toString();
            return s.compare("Quadrilateral", Qt::CaseInsensitive) == 0 ? 2 : s.compare("Both", Qt::CaseInsensitive) == 0 ? 3 : s.compare("Off", Qt::CaseInsensitive) == 0 ? 0 : 1;
        };
        DspPlotWidget::DistanceZone z;
        z.lineAngle = node->getProperty("line_angle", 84.0).toDouble();
        z.reverse = node->getProperty("direction").toString().compare("Reverse", Qt::CaseInsensitive) == 0;
        z.tilt = node->getProperty("tilt", -3.0).toDouble();
        z.shape[0] = shapeOf("shape_phase");
        z.shape[1] = shapeOf("shape_ground");
        z.reach[0] = node->getProperty("reach_phase", 6.24).toDouble();
        z.reach[1] = node->getProperty("reach_ground", 6.24).toDouble();
        z.resistance[0] = node->getProperty("resistance_phase", 6.24).toDouble();
        z.resistance[1] = node->getProperty("resistance_ground", 12.48).toDouble();
        plot->setDistanceData(z);
    };
    connect(node, &NodeBase::propertyChanged, plot, updatePlot);
    updatePlot();
    addPlotTableRow(plot, 160);
}

