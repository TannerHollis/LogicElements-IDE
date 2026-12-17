#include "stdafx.h"
#include "LogicElementsStudio.h"
#include "src/controllers/ProjectUndoController.h"
#include "src/controllers/DockLayoutManager.h"
#include "src/controllers/MenuActionManager.h"
#include "src/controllers/ToolBarManager.h"
#include "src/styles/ThemeManager.h"
#include "src/panels/ProjectTreePanel.h"
#include "src/panels/NodePalettePanel.h"
#include "src/panels/PropertiesPanel.h"
#include "src/panels/ConsolePanel.h"
#include "src/panels/ModulePanel.h"
#include "src/boards/BoardPanel.h"
#include "src/panels/VariablePanel.h"
#include "src/viewers/InteractiveDisassemblyViewer.h"
#include "src/viewers/SerViewerDialog.h"
#include "src/viewers/EventViewerDialog.h"
#include "src/canvas/PerformanceBannerWidget.h"
#include "src/canvas/NodeGraphicsScene.h"
#include "src/canvas/NodeGraphicsView.h"
#include "src/modules/ModuleManager.h"
#include "src/clipboard/ClipboardManager.h"
#include "src/variables/VariableManager.h"
#include "src/variables/VariableDefinition.h"
#include <QtWidgets/QToolBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QLabel>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QMessageBox>
#include <QtGui/QPainter>
#include <QtGui/QEnterEvent>
#include <QtGui/QActionGroup>

namespace {
class NewTabButton : public QToolButton
{
public:
    explicit NewTabButton(QWidget* parent = nullptr)
        : QToolButton(parent)
    {
        setObjectName("newTabButton");
        setToolTip("New tab (Ctrl+T)");
        setCursor(Qt::PointingHandCursor);
        setFixedSize(20, 20);
        setAttribute(Qt::WA_Hover, true);
    }

protected:
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent* event) override
    {
        QToolButton::enterEvent(event);
        update();
    }
#else
    void enterEvent(QEvent* event) override
    {
        QToolButton::enterEvent(event);
        update();
    }
#endif

    void leaveEvent(QEvent* event) override
    {
        QToolButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const auto& theme = ThemeManager::instance()->currentTheme();
        if (isDown()) {
            p.setBrush(theme.isDark ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 30));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(rect(), 3, 3);
        } else if (underMouse()) {
            p.setBrush(theme.isDark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 18));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(rect(), 3, 3);
        }

        // Draw mathematically centered '+' vector glyph with theme accent on hover
        QColor plusColor = underMouse() ? theme.primaryAccent : (theme.isDark ? QColor(204, 204, 204) : QColor(80, 80, 80));
        QPen pen(plusColor, 1.5, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);

        const qreal cx = width() / 2.0;
        const qreal cy = height() / 2.0;
        const qreal arm = 4.0; // 8px line span + round caps = 9.5px total visual span

        p.drawLine(QPointF(cx - arm, cy), QPointF(cx + arm, cy));
        p.drawLine(QPointF(cx, cy - arm), QPointF(cx, cy + arm));
    }
};
} // anonymous namespace

void LogicElementsStudio::createActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->createActions();
    }
}

void LogicElementsStudio::setupFileMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupFileMenuActions();
    }
}

void LogicElementsStudio::setupEditMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupEditMenuActions();
    }
}

void LogicElementsStudio::setupViewMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupViewMenuActions();
    }
}

void LogicElementsStudio::setupMicrocontrollerMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupMicrocontrollerMenuActions();
    }
}

void LogicElementsStudio::setupHelpMenuActions()
{
    if (m_menuActionManager) {
        m_menuActionManager->setupHelpMenuActions();
    }
}

void LogicElementsStudio::setupToolBar()
{
    if (m_toolBarManager) {
        m_toolBarManager->setupToolBar();
    }
}

void LogicElementsStudio::setupHardwareToolBar()
{
    if (m_toolBarManager) {
        m_toolBarManager->setupHardwareToolBar();
    }
}

void LogicElementsStudio::updateHardwareToolbarState(bool connected)
{
    if (m_toolBarManager) {
        m_toolBarManager->updateHardwareToolbarState(connected);
    }
}

void LogicElementsStudio::setupDockWidgets()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->setupDockWidgets();
    }

    // Central Tab Widget: Browser-Style Project Sheets with '+' button
    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);

    m_addTabButton = new NewTabButton(m_tabWidget->tabBar());
    m_addTabButton->setStyleSheet(
        "QToolButton#newTabButton {"
        "    background-color: transparent;"
        "    border: none;"
        "    padding: 0px;"
        "    margin: 0px;"
        "}"
    );
    connect(m_addTabButton, &QToolButton::clicked, this, &LogicElementsStudio::createNewGraph);

    if (m_tabWidget->tabBar()) {
        m_tabWidget->tabBar()->installEventFilter(this);
        m_tabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_tabWidget->tabBar(), &QTabBar::customContextMenuRequested, this, &LogicElementsStudio::onTabBarContextMenu);
    }
    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int) {
        updateAddTabButtonPosition();
    });

    QWidget* centralContainer = new QWidget(this);
    QVBoxLayout* centralLayout = new QVBoxLayout(centralContainer);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    m_performanceBanner = new PerformanceBannerWidget(centralContainer);
    m_performanceBanner->setVisible(false);
    connect(m_performanceBanner, &PerformanceBannerWidget::openSettingsRequested, this, [this]() {
        openApplicationOptions(2);
    });

    centralLayout->addWidget(m_performanceBanner);
    centralLayout->addWidget(m_tabWidget, 1);

    setCentralWidget(centralContainer);
    setupAutosaveTimer();
}

void LogicElementsStudio::setupPanelsMenu()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->setupPanelsMenu();
    }
}

void LogicElementsStudio::showPropertiesPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showPropertiesPanel();
    }
}

void LogicElementsStudio::showBoardPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showBoardPanel();
    }
}

void LogicElementsStudio::showVariablePanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showVariablePanel();
    }
}

void LogicElementsStudio::showNodePalette()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showNodePalette();
    }
}

void LogicElementsStudio::showConsolePanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showConsolePanel();
    }
}

void LogicElementsStudio::showDisasmPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showDisasmPanel();
    }
}

void LogicElementsStudio::showTerminalPanel()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->showTerminalPanel();
    }
}

void LogicElementsStudio::resetDockLayout()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->resetDockLayout();
    }
}

void LogicElementsStudio::updateDockActionStates()
{
    if (m_dockLayoutManager) {
        m_dockLayoutManager->updateDockActionStates();
    }
}

void LogicElementsStudio::setupStatusBar()
{
    if (m_toolBarManager) {
        m_toolBarManager->setupStatusBar();
    }
}

// Note: setupConnections() is implemented in LogicElementsStudio_Connections.cpp.
