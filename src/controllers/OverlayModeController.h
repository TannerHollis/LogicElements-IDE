#pragma once

#include <QtCore/QObject>
#include "../canvas/OverlayMode.h"

struct IdeActions;
class NodeGraphicsScene;
class NodePalettePanel;
class QComboBox;
class QLabel;
class SheetController;

/**
 * @brief The layer that every canvas shows: the circuit, or what the board records (SER, or a level of the event recorder).
 * Keeps the menu, the toolbar and all canvases on the same one, and stops editing while it isn't the circuit.
 */
class OverlayModeController : public QObject
{
    Q_OBJECT

public:
    OverlayModeController(SheetController* sheets, const IdeActions& actions, QComboBox* layerCombo, NodePalettePanel* palette,
                          QLabel* statusLabel, QObject* parent = nullptr);

    OverlayMode currentOverlayMode() const { return m_currentOverlayMode; }
    void setOverlayMode(OverlayMode mode);
    void setEventRecorderLevel(int level);
    /** For a new canvas */
    void attach(NodeGraphicsScene* scene);

private:
    static QString describe(OverlayMode mode);
    void checkAction(OverlayMode mode);

    SheetController* m_sheets;
    const IdeActions& m_actions;
    QComboBox* m_layerCombo;
    NodePalettePanel* m_palette;
    QLabel* m_statusLabel;
    OverlayMode m_currentOverlayMode = OverlayMode::Normal;
};
