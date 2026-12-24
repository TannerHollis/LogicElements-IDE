#pragma once

#include "../circuit/DataType.h"
#include <QtCore/QList>
#include <QtCore/QString>
#include <functional>

class ModuleDefinition;

/** What the user entered in the window for a module, as plain data */
struct ModuleForm
{
    struct Pin
    {
        QString name;
        DataType dataType = DataType::Boolean;
        QString nodeId; ///< The port on the module's sheet, or empty for a new pin
    };
    struct Parameter
    {
        QString name;
        DataType dataType = DataType::Float;
        QString defaultValue;
        QString description;
        QString variableId; ///< The variable that the parameter has already, or empty for a new one
    };

    QString name;
    QString description;
    QList<Pin> inputs;
    QList<Pin> outputs;
    QList<Parameter> parameters;
};

struct ModuleFormProblem
{
    enum class Part { Name, Inputs, Outputs, Parameters };
    Part part;
    QString message;
};

/** Whether something else already has the name of this parameter */
using ParameterNameTaken = std::function<bool(const ModuleForm::Parameter&)>;

/** What is wrong with a form, in the order of the window, with one problem at most for each row */
QList<ModuleFormProblem> checkModuleForm(const ModuleForm& form, const ParameterNameTaken& isTaken);

/** Changes the module, and the ports on its sheet, to what a form without problems says */
void applyModuleForm(const ModuleForm& form, ModuleDefinition& module);
