#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QList>

class QWidget;
class QGraphicsItem;
class NodeBase;

/**
 * @brief Controller for launching offline user guides, contextual element documentation,
 * opening documentation directories, and showing application about dialogs.
 */
class HelpController : public QObject
{
    Q_OBJECT

public:
    explicit HelpController(QWidget* parentWidget = nullptr, QObject* parent = nullptr);
    ~HelpController() override = default;

    void openGuide(const QString& guideFileName);
    void openContextualDoc(NodeBase* currentNode, const QList<QGraphicsItem*>& selectedItems);
    void openDocsFolder();
    void showAboutDialog();

private:
    QWidget* m_parentWidget = nullptr;
};
