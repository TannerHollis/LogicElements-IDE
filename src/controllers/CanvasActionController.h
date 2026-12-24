#pragma once

#include <QtCore/QObject>
#include "../canvas/NodeGraphicsScene.h"
#include "../settings/AppSettings.h"

struct IdeActions;
class NodeGraphicsView;
class PerformanceBannerWidget;
class SheetController;
class QWidget;

/**
 * @brief Zooms, aligns and draws the grid of the canvas in front, gives every canvas the settings of the user,
 * and offers the graphics card when drawing is slow.
 */
class CanvasActionController : public QObject
{
    Q_OBJECT

public:
    CanvasActionController(QWidget* window, SheetController* sheets, const IdeActions& actions, QObject* parent = nullptr);

    /** For a new canvas */
    void attach(NodeGraphicsView* view);
    /** Goes above the canvas, and shows itself when drawing is slow */
    PerformanceBannerWidget* performanceBanner() const { return m_performanceBanner; }

    void zoomIn();
    void zoomOut();
    void zoomFit();
    void align(NodeGraphicsScene::AlignType how);
    void distribute(NodeGraphicsScene::DistributeType how);
    void snapSelectedToGrid();

    /** Show Grid and Snap to Grid, as the menu has them now */
    void applyGridVisible();
    void applySnapToGrid();
    void setGridStyle(AppSettings::GridStyle style);
    void applyGridSettings();
    void applyHardwareAcceleration();
    void onLowFpsDetected(double fps);

private:
    void applyGridSettings(NodeGraphicsScene* scene) const;

    SheetController* m_sheets;
    const IdeActions& m_actions;
    PerformanceBannerWidget* m_performanceBanner;
};
