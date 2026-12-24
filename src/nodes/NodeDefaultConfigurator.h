#pragma once

#include <QtCore/QString>

class NodeBase;
class BoardProfile;
class ProjectModel;

/**
 * @brief Utility class responsible for resolving pin aliases and initializing
 * default channel addresses and aliases when new nodes are added to a project.
 */
class NodeDefaultConfigurator
{
public:
    static QString getEffectiveAlias(const QString& addr,
                                     const BoardProfile& profile,
                                     const ProjectModel* projectModel);

    static void configureNode(NodeBase* node,
                              const BoardProfile& profile,
                              const ProjectModel* projectModel);

    /** Gives the pins of the board in a project the names that the project or the board has for them */
    static void nameBoardPins(const ProjectModel* project, const BoardProfile& board);
};
