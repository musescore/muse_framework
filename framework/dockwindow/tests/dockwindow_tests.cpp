/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include <gmock/gmock.h>

#include <QCoreApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>

#include "kddockwidgets/src/Config.h"
#include "kddockwidgets/src/ContextData.h"
#include "kddockwidgets/src/core/DockRegistry.h"
#include "kddockwidgets/src/core/DockWidget.h"
#include "kddockwidgets/src/core/FloatingWindow.h"
#include "kddockwidgets/src/core/Layout.h"
#include "kddockwidgets/src/core/MainWindow.h"
#include "kddockwidgets/src/core/View.h"
#include "kddockwidgets/src/qtquick/Platform.h"
#include "kddockwidgets/src/qtquick/views/View.h"

// These includes pull in kdbindings/signal.h which is incompatible with
// Qt's `emit` macro being defined. Temporarily undefine it, then restore it.
#ifdef emit
#undef emit
#include "kddockwidgets/src/core/DockWidget_p.h"
#include "kddockwidgets/src/core/Group.h"
#include "kddockwidgets/src/core/TabBar.h"
#include "kddockwidgets/src/core/layouting/Item_p.h"
#define emit
#else
#include "kddockwidgets/src/core/DockWidget_p.h"
#include "kddockwidgets/src/core/Group.h"
#include "kddockwidgets/src/core/TabBar.h"
#include "kddockwidgets/src/core/layouting/Item_p.h"
#endif

#include "kddockwidgets/src/qtquick/QmlConfig.h"
#include "kddockwidgets/src/qtquick/ViewFactory.h"

#include "dockcentralview.h"
#include "dockpageview.h"
#include "dockpanelview.h"
#include "docktoolbarview.h"
#include "dockwindow.h"
#include "internal/dockcommandsregister.h"
#include "internal/dockcommandsstate.h"
#include "internal/docktabbar.h"
#include "internal/dockwindowprovider.h"
#include "internal/dropcontroller.h"

#include "rcommand/internal/commandsregister.h"
#include "rcommand/internal/commandsstate.h"

#include "shortcuts/tests/mocks/commandshortcutsregistermock.h"
#include "ui/tests/mocks/uistatemock.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using namespace muse;
using namespace muse::dock;

using ShortcutsRegisterMock = muse::shortcuts::CommandShortcutsRegisterMock;

static const modularity::ContextPtr iocCtx = std::make_shared<modularity::Context>(1);
static const std::string MODULE_NAME = "utests";

static constexpr int WINDOW_HEIGHT = 400;
static constexpr int NARROW_WINDOW_WIDTH = 300;
static constexpr int WIDE_WINDOW_WIDTH = 600;

//! NOTE: The panel has a fixed width that depends on the window width
static constexpr int PANEL_SWITCH_WINDOW_WIDTH = 450;
static constexpr int NARROW_PANEL_WIDTH = 30;
static constexpr int WIDE_PANEL_WIDTH = 120;

static constexpr int TOOLBAR_WIDTH = 100;
static constexpr int TOOLBAR_HEIGHT = 20;

static constexpr int LAYOUT_SIZE_DELTA = 50;

//! NOTE: See Group.qml of KDDockWidgets
static constexpr int GROUP_CONTENTS_MARGIN = 1;

class Dock_DockWindowTests : public ::testing::Test
{
public:
    void SetUp() override
    {
        m_uiState = std::make_shared<NiceMock<ui::UiStateMock> >();
        ON_CALL(*m_uiState, pageState(_)).WillByDefault(Return(ValNt<QByteArray>()));

        modularity::ioc(iocCtx)->registerExport<ui::IUiState>(MODULE_NAME, m_uiState);
        modularity::ioc(iocCtx)->registerExport<IDockWindowProvider>(MODULE_NAME, std::make_shared<DockWindowProvider>());

        //! NOTE: The panel context menu needs the dock commands
        auto commandsRegister = std::make_shared<rcommand::CommandsRegister>();
        commandsRegister->reg(std::make_shared<DockCommandsRegister>());
        modularity::globalIoc()->registerExport<rcommand::ICommandsRegister>(MODULE_NAME, commandsRegister);

        auto commandsState = std::make_shared<rcommand::CommandsState>();
        commandsState->reg(std::make_shared<DockCommandsState>(iocCtx));
        modularity::ioc(iocCtx)->registerExport<rcommand::ICommandsState>(MODULE_NAME, commandsState);

        m_shortcutsRegister = std::make_shared<NiceMock<ShortcutsRegisterMock> >();
        ON_CALL(*m_shortcutsRegister, shortcut(_)).WillByDefault(ReturnRef(m_shortcut));
        modularity::globalIoc()->registerExport<shortcuts::ICommandShortcutsRegister>(MODULE_NAME, m_shortcutsRegister);

        m_engine = new QQmlEngine();

        auto qmlIoc = new QmlIoCContext(m_engine);
        qmlIoc->ctx = iocCtx;
        m_engine->rootContext()->setContextProperty("ioc_context", QVariant::fromValue(qmlIoc));

        setUpKDDockWidgets();

        m_window = new QQuickWindow();
    }

    void TearDown() override
    {
        m_dockWindow->setParentItem(nullptr);
        delete m_dockWindow;
        delete m_window;

        KDDockWidgets::ContextData::destroyContext(iocCtx->id);

        delete m_engine;

        modularity::removeIoC(iocCtx);
        modularity::globalIoc()->unregister<rcommand::ICommandsRegister>(MODULE_NAME);
        modularity::globalIoc()->unregister<shortcuts::ICommandShortcutsRegister>(MODULE_NAME);
    }

    void setUpKDDockWidgets()
    {
        const int ctx = iocCtx->id;

        KDDockWidgets::ContextData::context(ctx);

        KDDockWidgets::Config& config = KDDockWidgets::Config::self(ctx);
        config.setViewFactory(new KDDockWidgets::QtQuick::ViewFactory(ctx));

        KDDockWidgets::setCtxForEngine(m_engine, ctx);
        KDDockWidgets::QtQuick::Platform::instance()->setQmlEngine(m_engine);

        config.setAbsoluteWidgetMinSize(QSize(10, 10));
        config.setSeparatorThickness(1);
    }

    template<typename T>
    T* beginItem(QObject* owner)
    {
        T* item = new T();
        item->setParent(owner);

        QQmlEngine::setContextForObject(item, m_engine->rootContext());
        static_cast<QQmlParserStatus*>(item)->classBegin();

        return item;
    }

    void completeItem(QQuickItem* item)
    {
        static_cast<QQmlParserStatus*>(item)->componentComplete();
    }

    template<typename T>
    T* createDock(const QString& name, QObject* owner, QQuickItem** content = nullptr)
    {
        T* dock = beginItem<T>(owner);
        dock->setObjectName(name);

        QQuickItem* dockContent = new QQuickItem(dock);
        if (content) {
            *content = dockContent;
        }

        completeItem(dock);

        return dock;
    }

    DockToolBarView* createToolBar(const QString& name, DockToolBarAlignment::Type alignment, QObject* owner,
                                   QQuickItem** content)
    {
        DockToolBarView* toolBar = beginItem<DockToolBarView>(owner);
        toolBar->setObjectName(name);
        toolBar->setAlignment(static_cast<int>(alignment));
        toolBar->setContentWidth(TOOLBAR_WIDTH);
        toolBar->setContentHeight(TOOLBAR_HEIGHT);
        toolBar->setMinimumHeight(TOOLBAR_HEIGHT);
        toolBar->setMaximumHeight(TOOLBAR_HEIGHT);

        *content = new QQuickItem(toolBar);

        completeItem(toolBar);

        return toolBar;
    }

    //! NOTE: Emulates the QML bindings of the panel width to the window width
    void updatePanelWidth()
    {
        const int width = m_dockWindow->width() < PANEL_SWITCH_WINDOW_WIDTH ? NARROW_PANEL_WIDTH : WIDE_PANEL_WIDTH;

        m_panel->setWidth(width);
        m_panel->setMinimumWidth(width);
        m_panel->setMaximumWidth(width);
    }

    void openWindow(int width, const QList<DockPanelView*>& extraPanels = {})
    {
        m_window->resize(width, WINDOW_HEIGHT);

        m_dockWindow = beginItem<DockWindow>(nullptr);
        m_dockWindow->setParentItem(m_window->contentItem());
        m_dockWindow->setSize(QSizeF(width, WINDOW_HEIGHT));

        m_page = beginItem<DockPageView>(m_dockWindow);
        m_page->setObjectName("a");
        m_page->setUri("test://a");
        m_page->setCentralDock(createDock<DockCentralView>("a_central", m_page));

        m_panel = createDock<DockPanelView>("a_panel", m_page, &m_panelContent);
        updatePanelWidth();

        QQmlListProperty<DockPanelView> panels = m_page->panelsProperty();
        panels.append(&panels, m_panel);
        for (DockPanelView* extraPanel : extraPanels) {
            extraPanel->setParent(m_page);
            panels.append(&panels, extraPanel);
        }

        //! NOTE: The left toolbar absorbs the free space of the toolbars row
        DockToolBarView* leftToolBar = createToolBar("a_left", DockToolBarAlignment::Left, m_dockWindow, &m_leftToolBarContent);
        QQmlListProperty<DockToolBarView> windowToolBars = m_dockWindow->toolBarsProperty();
        windowToolBars.append(&windowToolBars, leftToolBar);

        m_rightToolBar = createToolBar("a_right", DockToolBarAlignment::Right, m_page, &m_rightToolBarContent);
        QQmlListProperty<DockToolBarView> pageToolBars = m_page->mainToolBarsProperty();
        pageToolBars.append(&pageToolBars, m_rightToolBar);

        completeItem(m_page);

        QQmlListProperty<DockPageView> pages = m_dockWindow->pagesProperty();
        pages.append(&pages, m_page);

        completeItem(m_dockWindow);

        QObject::connect(m_dockWindow, &QQuickItem::widthChanged, m_dockWindow, [this]() {
            updatePanelWidth();
        });

        m_dockWindow->loadPage("test://a", {});

        processLayout();
    }

    //! NOTE: Resizes the window in a single step, like maximizing does.
    //! The panel constraints may change after the window relayout has already been done,
    //! so the layout must follow them without waiting for the next relayout
    void resizeWindow(int width)
    {
        m_window->resize(width, WINDOW_HEIGHT);
        m_dockWindow->setWidth(width);

        QCoreApplication::processEvents();
    }

    void processLayout()
    {
        QCoreApplication::processEvents();
        m_dockWindow->ensurePolished();
        QCoreApplication::processEvents();
    }

    static int widthInLayout(const QQuickItem* content)
    {
        //! NOTE: The content fills the dock widget inside the group
        return content->width() + 2 * GROUP_CONTENTS_MARGIN;
    }

    KDDockWidgets::Core::DockWidget* panelDockWidget() const
    {
        return KDDockWidgets::DockRegistry::self(iocCtx->id)->dockByName(m_panel->objectName());
    }

    int panelWidthInLayout() const
    {
        return widthInLayout(m_panelContent);
    }

    DropDestination resolveFloatingDrop(const DropController& controller, const DockBase* draggedDock, const QPoint& localPos) const
    {
        return controller.resolveFloatingDropDestination(draggedDock, localPos);
    }

    DropDestination resolveMainDrop(const DropController& controller, const DockBase* draggedDock, const QPoint& localPos) const
    {
        return controller.resolveDropDestination(draggedDock, localPos);
    }

    std::shared_ptr<NiceMock<ui::UiStateMock> > m_uiState;
    std::shared_ptr<NiceMock<ShortcutsRegisterMock> > m_shortcutsRegister;
    shortcuts::Shortcut m_shortcut;
    QQmlEngine* m_engine = nullptr;
    QQuickWindow* m_window = nullptr;
    DockWindow* m_dockWindow = nullptr;
    DockPageView* m_page = nullptr;
    DockPanelView* m_panel = nullptr;
    QQuickItem* m_panelContent = nullptr;
    DockToolBarView* m_rightToolBar = nullptr;
    QQuickItem* m_leftToolBarContent = nullptr;
    QQuickItem* m_rightToolBarContent = nullptr;
};

TEST_F(Dock_DockWindowTests, PanelGrowsWhenWindowBecomesWide)
{
    //! [GIVEN] A narrow window with the narrow panel
    openWindow(NARROW_WINDOW_WIDTH);
    ASSERT_EQ(panelWidthInLayout(), NARROW_PANEL_WIDTH);

    //! [WHEN] The window becomes wide in a single step
    resizeWindow(WIDE_WINDOW_WIDTH);

    //! [THEN] The panel takes the wide width in the layout
    EXPECT_EQ(panelWidthInLayout(), WIDE_PANEL_WIDTH);
}

TEST_F(Dock_DockWindowTests, PanelShrinksWhenWindowBecomesNarrow)
{
    //! [GIVEN] A wide window with the wide panel
    openWindow(WIDE_WINDOW_WIDTH);
    ASSERT_EQ(panelWidthInLayout(), WIDE_PANEL_WIDTH);

    //! [WHEN] The window becomes narrow in a single step
    resizeWindow(NARROW_WINDOW_WIDTH);

    //! [THEN] The panel takes the narrow width in the layout
    EXPECT_EQ(panelWidthInLayout(), NARROW_PANEL_WIDTH);
}

TEST_F(Dock_DockWindowTests, TopToolBarShrinksWhenItsMaximumWidthDecreases)
{
    //! [GIVEN] A window with the left and right toolbars on top
    openWindow(WIDE_WINDOW_WIDTH);
    ASSERT_EQ(widthInLayout(m_rightToolBarContent), TOOLBAR_WIDTH);

    //! [WHEN] The maximum width of the right toolbar decreases
    const int newWidth = TOOLBAR_WIDTH / 2;
    const int leftToolBarWidth = widthInLayout(m_leftToolBarContent);

    m_rightToolBar->setMinimumWidth(newWidth);
    m_rightToolBar->setMaximumWidth(newWidth);

    QCoreApplication::processEvents();

    //! [THEN] The right toolbar takes the new width, and the left one takes the free space
    EXPECT_EQ(widthInLayout(m_rightToolBarContent), newWidth);
    EXPECT_EQ(widthInLayout(m_leftToolBarContent), leftToolBarWidth + TOOLBAR_WIDTH - newWidth);
}

TEST_F(Dock_DockWindowTests, FloatingWindowLayoutFollowsWindowSizeOnInit)
{
    //! [GIVEN] A panel in a floating window
    openWindow(WIDE_WINDOW_WIDTH);

    m_panel->setFloating(true);
    processLayout();

    KDDockWidgets::Core::FloatingWindow* floatingWindow = panelDockWidget()->floatingWindow();
    ASSERT_TRUE(floatingWindow);

    KDDockWidgets::Core::Layout* layout = floatingWindow->layout();
    ASSERT_TRUE(layout);
    ASSERT_TRUE(layout->view());

    //! [GIVEN] The layout has not followed the window size, as it happens when the layout is restored
    const KDDockWidgets::Size windowSize = layout->view()->size();
    layout->rootItem()->setSize_recursive(KDDockWidgets::Size(windowSize.width() + LAYOUT_SIZE_DELTA,
                                                              windowSize.height() + LAYOUT_SIZE_DELTA));
    ASSERT_NE(layout->layoutSize(), layout->view()->size());

    //! [WHEN] The panel is initialized
    m_panel->init();

    //! [THEN] The layout takes the size of the window
    EXPECT_EQ(layout->layoutSize(), layout->view()->size());
}

TEST_F(Dock_DockWindowTests, FloatingPanelAllowsTabForDropWithMatchingGroupName)
{
    //! [GIVEN] Two panels in the same group and one panel in a different group
    DockPanelView* macroPanel = createDock<DockPanelView>("macro_panel", nullptr);
    macroPanel->setGroupName("TOOL_PANELS");
    macroPanel->setLocation(static_cast<int>(Location::Right));

    DockPanelView* historyPanel = createDock<DockPanelView>("history_panel", nullptr);
    historyPanel->setGroupName("TOOL_PANELS");
    historyPanel->setLocation(static_cast<int>(Location::Right));
    historyPanel->setVisible(false);

    DockPanelView* otherPanel = createDock<DockPanelView>("other_panel", nullptr);
    otherPanel->setGroupName("OTHER_PANELS");
    otherPanel->setLocation(static_cast<int>(Location::Right));

    openWindow(WIDE_WINDOW_WIDTH, { macroPanel, historyPanel, otherPanel });

    //! [WHEN] The macro panel is undocked (floating) and history is opened
    macroPanel->setFloating(true);
    processLayout();
    ASSERT_TRUE(macroPanel->floating());

    historyPanel->open();
    processLayout();
    ASSERT_TRUE(historyPanel->isOpen());

    //! [THEN] Auto-tabbing still skips floating panels, while drop-tabbing allows matching groupName
    EXPECT_FALSE(macroPanel->isTabAllowed(historyPanel));
    EXPECT_TRUE(macroPanel->isTabAllowedForDrop(historyPanel));
    EXPECT_FALSE(macroPanel->isTabAllowedForDrop(otherPanel));
    EXPECT_FALSE(macroPanel->isTabAllowedForDrop(m_panel));

    EXPECT_EQ(m_page->findPanelForTab(historyPanel), nullptr);
    EXPECT_TRUE(m_page->findPanelsForDropping(historyPanel).contains(macroPanel));
}

TEST_F(Dock_DockWindowTests, DropControllerResolvesFloatingPanelTabDrop)
{
    //! [GIVEN] Floating macro and history panels in the same group, plus an unrelated panel
    DockPanelView* macroPanel = createDock<DockPanelView>("macro_panel", nullptr);
    macroPanel->setGroupName("TOOL_PANELS");
    macroPanel->setLocation(static_cast<int>(Location::Right));
    macroPanel->setWidth(120);

    DockPanelView* historyPanel = createDock<DockPanelView>("history_panel", nullptr);
    historyPanel->setGroupName("TOOL_PANELS");
    historyPanel->setLocation(static_cast<int>(Location::Right));
    historyPanel->setVisible(false);

    DockPanelView* otherPanel = createDock<DockPanelView>("other_panel", nullptr);
    otherPanel->setGroupName("OTHER_PANELS");
    otherPanel->setLocation(static_cast<int>(Location::Right));

    openWindow(WIDE_WINDOW_WIDTH, { macroPanel, historyPanel, otherPanel });

    auto dockWindowProvider = modularity::ioc(iocCtx)->resolve<IDockWindowProvider>(MODULE_NAME);
    ASSERT_TRUE(dockWindowProvider);
    dockWindowProvider->init(m_dockWindow);

    macroPanel->setFloating(true);
    processLayout();

    historyPanel->open();
    historyPanel->setFloating(true);
    processLayout();

    KDDockWidgets::Core::DockWidget* macroDw = KDDockWidgets::DockRegistry::self(iocCtx->id)->dockByName(macroPanel->objectName());
    ASSERT_TRUE(macroDw);
    KDDockWidgets::Core::FloatingWindow* macroFw = macroDw->floatingWindow();
    ASSERT_TRUE(macroFw);
    ASSERT_TRUE(macroFw->layout());
    ASSERT_TRUE(macroFw->layout()->view());

    const QPoint macroCenter = macroPanel->frameGeometry().center();
    ASSERT_FALSE(macroCenter.isNull());

    //! [WHEN] Resolving drop over the floating macro panel's DropArea
    DropController floatingDropController(nullptr, macroFw->layout()->view(), iocCtx);
    const DropDestination tabDest = resolveFloatingDrop(floatingDropController, historyPanel, macroCenter);

    //! [THEN] History panel is accepted as a Center (tab) drop onto the floating macro panel
    EXPECT_EQ(tabDest.dock, macroPanel);
    EXPECT_EQ(tabDest.dropLocation, Location::Center);

    //! [AND] Mismatched groupName panels and toolbars are rejected in the floating DropArea
    EXPECT_FALSE(resolveFloatingDrop(floatingDropController, otherPanel, macroCenter).isValid());
    EXPECT_FALSE(resolveFloatingDrop(floatingDropController, m_rightToolBar, macroCenter).isValid());

    //! [AND] Main window drop resolution does not match the floating macro panel
    auto mainWindows = KDDockWidgets::DockRegistry::self(iocCtx->id)->mainwindows();
    ASSERT_FALSE(mainWindows.isEmpty());
    DropController mainDropController(nullptr, mainWindows.first()->layout()->view(), iocCtx);
    const DropDestination mainDest = resolveMainDrop(mainDropController, historyPanel, macroCenter);
    EXPECT_NE(mainDest.dock, macroPanel);
}

TEST_F(Dock_DockWindowTests, TabbedFloatingWindowPreservesPositionAndCanDockViaSetFloating)
{
    //! [GIVEN] A floating macro panel positioned away from (0, 0) and a docked history panel
    DockPanelView* macroPanel = createDock<DockPanelView>("macro_panel", nullptr);
    macroPanel->setGroupName("TOOL_PANELS");
    macroPanel->setLocation(static_cast<int>(Location::Right));
    macroPanel->setWidth(120);

    DockPanelView* historyPanel = createDock<DockPanelView>("history_panel", nullptr);
    historyPanel->setGroupName("TOOL_PANELS");
    historyPanel->setLocation(static_cast<int>(Location::Right));
    historyPanel->setVisible(false);

    openWindow(WIDE_WINDOW_WIDTH, { macroPanel, historyPanel });

    auto dockWindowProvider = modularity::ioc(iocCtx)->resolve<IDockWindowProvider>(MODULE_NAME);
    ASSERT_TRUE(dockWindowProvider);
    dockWindowProvider->init(m_dockWindow);

    macroPanel->setFloating(true);
    processLayout();

    KDDockWidgets::Core::DockWidget* macroDw = KDDockWidgets::DockRegistry::self(iocCtx->id)->dockByName(macroPanel->objectName());
    KDDockWidgets::Core::DockWidget* historyDw = KDDockWidgets::DockRegistry::self(iocCtx->id)->dockByName(historyPanel->objectName());
    ASSERT_TRUE(macroDw);
    ASSERT_TRUE(historyDw);

    KDDockWidgets::Core::FloatingWindow* macroFw = macroDw->floatingWindow();
    ASSERT_TRUE(macroFw);

    const QPoint expectedPos(500, 205);
    const QSize initialSize = macroFw->view()->geometry().size();
    macroFw->view()->setGeometry(QRect(expectedPos, initialSize));
    processLayout();
    ASSERT_EQ(macroFw->view()->geometry().topLeft(), expectedPos);

    historyPanel->open();
    historyPanel->setFloating(true);
    processLayout();

    //! [WHEN] Merging history as a tab into the floating macro window
    macroDw->addDockWidgetAsTab(historyDw);
    processLayout();

    //! [THEN] Both panels share the floating frame and the window preserves its position
    EXPECT_TRUE(macroPanel->isInSameFrame(historyPanel));
    EXPECT_TRUE(macroPanel->floating());
    EXPECT_TRUE(historyPanel->floating());
    EXPECT_EQ(macroFw->view()->geometry().topLeft(), expectedPos);

    //! [WHEN] Clicking Dock on a tabbed floating panel (setFloating(false))
    historyPanel->setFloating(false);
    processLayout();

    //! [THEN] Only that panel docks back to the main window while the other remains floating
    EXPECT_FALSE(historyPanel->floating());
    EXPECT_TRUE(historyPanel->isOpen());
    EXPECT_TRUE(macroPanel->floating());
}

TEST_F(Dock_DockWindowTests, DoubleClickingEmptyTabBarSpaceFloatsOnlySinglePanel)
{
    class DockTabBarViewFactory : public KDDockWidgets::QtQuick::ViewFactory
    {
    public:
        using KDDockWidgets::QtQuick::ViewFactory::ViewFactory;

        KDDockWidgets::Core::View* createTabBar(KDDockWidgets::Core::TabBar* controller,
                                                KDDockWidgets::Core::View* parent = nullptr) const override
        {
            return new DockTabBar(controller, KDDockWidgets::QtQuick::asQQuickItem(parent));
        }
    };

    KDDockWidgets::Config::self(iocCtx->id).setViewFactory(new DockTabBarViewFactory(iocCtx->id));

    //! [GIVEN] A single docked horizontal panel and another panel that can share tabs with it
    DockPanelView* macroPanel = createDock<DockPanelView>("macro_panel", nullptr);
    macroPanel->setGroupName("TOOL_PANELS");
    macroPanel->setLocation(static_cast<int>(Location::Bottom));
    macroPanel->setWidth(120);

    DockPanelView* historyPanel = createDock<DockPanelView>("history_panel", nullptr);
    historyPanel->setGroupName("TOOL_PANELS");
    historyPanel->setLocation(static_cast<int>(Location::Bottom));
    historyPanel->setVisible(false);

    openWindow(WIDE_WINDOW_WIDTH, { macroPanel, historyPanel });

    historyPanel->close();
    processLayout();

    KDDockWidgets::Core::DockWidget* macroDw = KDDockWidgets::DockRegistry::self(iocCtx->id)->dockByName(macroPanel->objectName());
    KDDockWidgets::Core::DockWidget* historyDw = KDDockWidgets::DockRegistry::self(iocCtx->id)->dockByName(historyPanel->objectName());
    ASSERT_TRUE(macroDw);
    ASSERT_TRUE(historyDw);

    ASSERT_TRUE(macroDw->dptr()->group());
    ASSERT_TRUE(macroDw->dptr()->group()->tabBar());
    ASSERT_TRUE(macroDw->dptr()->group()->tabBar()->hasSingleDockWidget());

    QQmlComponent tabBarQmlComponent(m_engine);
    tabBarQmlComponent.setData(
        "import QtQuick\nItem { function getTabIndexAtPosition(globalPoint) { return -1 } }\n",
        QUrl());
    std::unique_ptr<QObject> backgroundTabBarObj(tabBarQmlComponent.create());
    auto* backgroundTabBarItem = qobject_cast<QQuickItem*>(backgroundTabBarObj.get());
    ASSERT_TRUE(backgroundTabBarItem);

    auto doubleClickBackground = [&]() {
        ASSERT_TRUE(macroDw->dptr()->group());
        ASSERT_TRUE(macroDw->dptr()->group()->tabBar());
        DockTabBar* tabBar = dynamic_cast<DockTabBar*>(macroDw->dptr()->group()->tabBar()->view());
        ASSERT_TRUE(tabBar);
        tabBar->setTabBarQmlItem(backgroundTabBarItem);
        ASSERT_EQ(tabBar->tabAt(QPoint(500, 10)), -1);
        tabBar->doubleClicked(QPoint(500, 10));
        processLayout();
    };

    //! [WHEN] Double-clicking empty tab-bar space on a single-panel group
    doubleClickBackground();

    //! [THEN] The single panel toggles to floating
    EXPECT_TRUE(macroPanel->floating());

    //! [WHEN] Double-clicking empty tab-bar space while floating with a single panel
    doubleClickBackground();

    //! [THEN] The single panel toggles back to docked
    EXPECT_FALSE(macroPanel->floating());

    //! [WHEN] Another panel is added as a tab and empty tab-bar space is double-clicked
    historyPanel->open();
    processLayout();
    ASSERT_TRUE(macroPanel->isInSameFrame(historyPanel));
    ASSERT_FALSE(macroDw->dptr()->group()->tabBar()->hasSingleDockWidget());

    doubleClickBackground();

    //! [THEN] Double-clicking empty space does not float a multi-tab group
    EXPECT_FALSE(macroPanel->floating());
    EXPECT_FALSE(historyPanel->floating());
}
