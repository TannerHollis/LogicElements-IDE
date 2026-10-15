#pragma once

#include "../Common.h"

class ModuleDefinition;
class NodeGraphicsScene;
class QListWidget;

class ModuleCreationDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ModuleCreationDialog(QList<NodeBase*> selectedNodes, NodeGraphicsScene* scene, QWidget* parent = nullptr);
    ~ModuleCreationDialog();

    ModuleDefinition* getModuleDefinition() const { return m_moduleDefinition; }

private slots:
    void onOkClicked();
    void onCancelClicked();
    void onInputPinNameChanged(const QString& text);
    void onOutputPinNameChanged(const QString& text);

private:
    void setupUI();
    void detectBoundaryPins();
    void updatePinLists();
    QJsonObject serializeInternalGraph() const;
    QPointF calculateSelectionCenter() const;
    
    QList<NodeBase*> m_selectedNodes;
    NodeGraphicsScene* m_scene;
    ModuleDefinition* m_moduleDefinition;
    
    // UI elements
    QLineEdit* m_nameEdit;
    QTextEdit* m_descriptionEdit;
    QListWidget* m_inputPinsList;
    QListWidget* m_outputPinsList;
    QPushButton* m_okButton;
    QPushButton* m_cancelButton;
    
    // Detected boundary pins
    QList<QPair<NodeBase*, NodePin*>> m_detectedInputPins;
    QList<QPair<NodeBase*, NodePin*>> m_detectedOutputPins;
};
