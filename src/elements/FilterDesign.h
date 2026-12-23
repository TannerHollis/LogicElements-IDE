#pragma once
#include <QtCore/QString>
#include <QtCore/QVector>

class ElementData;
class NodeBase;

/** The design of the filters FIR_FILTER and BIQUAD: from a shape and frequencies to coefficients */
namespace FilterDesign {

/** Windowed-sinc FIR coefficients. Highpass and bandstop get an odd number of taps (2 to 128) */
QVector<double> fir(const QString& filterType, const QString& windowType, int taps, double cutoffHz, double cutoff2Hz, double sampleRateHz);

struct Biquad { double b0, b1, b2, a1, a2; };
/** Coefficients of a second-order section (Audio EQ Cookbook), normalized to a0 = 1 */
Biquad biquad(const QString& type, double hz, double q, double gainDb, double sampleRateHz);

/** Coefficients as the property keeps them: "h0, h1, ..." */
QString text(const QVector<double>& coefficients);

// The settings of a FIR_FILTER node
int firTaps(const ElementData& node);
void setFirTaps(NodeBase& node, int taps);
/** Its coefficients, or an average over its taps if it has none */
QVector<double> firCoefficients(const ElementData& node);
/** Sets the coefficients, and the taps to their number */
void setFirCoefficients(NodeBase& node, const QVector<double>& coefficients);
/** New coefficients from its shape, window, taps and frequencies */
void designFir(NodeBase& node, double sampleRateHz);

/** New coefficients of a BIQUAD node from its shape and the designer's frequency, Q and gain. Custom: none */
void designBiquad(NodeBase& node, double sampleRateHz);

}
