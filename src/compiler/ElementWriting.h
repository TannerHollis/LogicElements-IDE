#pragma once

#include "../circuit/Circuit.h"
#include <QtCore/QHash>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <QtCore/QString>
#include <QtCore/QVariant>

class BoardProfile;

/** What the elements of one circuit share while each is written into the JSON for the compiler */
struct CircuitWriting
{
    explicit CircuitWriting(const BoardProfile& board) : board(board) {}
    const BoardProfile& board;
    QHash<const CircuitElement*, QString> addresses; ///< Of the I/O and registers, for the elements that read them
    int nextDin = 0;                                 ///< The next digital input, for one without an address
    int nextDout = 0;
};

/** The data type of a constant: by name, or by number as older projects keep it, or else that of its pin */
DataType constantType(const ElementData& e, DataType ofPin);

/** The value of a variable as the compiler reads it: a number, or a text that may be a formula. Undefined if there is none */
QJsonValue compilerValue(const QVariant& value, DataType type);

/** Writes an element into the JSON for the compiler: its type and settings. Its name is already there */
void writeElement(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);

// The elements whose settings alone don't say it, for ElementSpec::write
void writeDigitalInput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeDigitalOutput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeAnalogInput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeAnalogOutput(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeBoolRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeIntRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeFloatRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeComplexRegister(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeConstant(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeTag(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
void writeCodeBlock(const CircuitElement& e, QJsonObject& el, CircuitWriting& writing);
