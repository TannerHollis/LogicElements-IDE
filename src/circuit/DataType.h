#pragma once

#include <QtCore/QString>

// What a pin is, and what it carries

enum class PinType
{
    Input,
    Output
};
using PinDirection = PinType;

enum class DataType
{
    Boolean,
    Integer,
    Float,
    String,
    Signal,
    Complex
};

inline QString dataTypeToString(DataType dt)
{
    switch (dt) {
        case DataType::Boolean: return "Bool";
        case DataType::Integer: return "Int";
        case DataType::Float:   return "Float";
        case DataType::String:  return "String";
        case DataType::Signal:  return "Signal";
        case DataType::Complex: return "Complex";
        default:                return "Unknown";
    }
}
