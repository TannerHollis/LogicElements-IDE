#pragma once

#include <QtCore/QString>
#include <QtCore/QList>
#include <functional>

class NodeBase;
class NodeGraphicsScene;
class ProjectModel;
class ModuleDefinition;
class ModuleNode;

class SubcircuitExtractor
{
public:
    struct ExtractionResult {
        bool success = false;
        QString errorMessage;
        ModuleDefinition* moduleDefinition = nullptr;
        ModuleNode* moduleNode = nullptr;
    };

    static ExtractionResult extract(
        const QList<NodeBase*>& selectedNodes,
        const QString& moduleName,
        NodeGraphicsScene* scene,
        ProjectModel* projectModel,
        std::function<void(ModuleNode*)> setupConnectionsCallback = nullptr);
};
