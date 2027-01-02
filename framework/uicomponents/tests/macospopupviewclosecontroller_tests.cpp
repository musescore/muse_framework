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

#include <QQuickItem>
#include <QWindow>

#include "modularity/ioc.h"
#include "ui/tests/mocks/mainwindowmock.h"
#include "uicomponents/qml/Muse/UiComponents/internal/platform/macos/macospopupviewclosecontroller.h"

using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace muse::uicomponents;

static const modularity::ContextPtr popupCloseCtx = std::make_shared<modularity::Context>(1);

class UiComponents_MacOSPopupViewCloseControllerTests : public ::testing::Test
{
public:
    void SetUp() override
    {
        m_mainWindow = std::make_shared<NiceMock<ui::MainWindowMock> >();
        modularity::ioc(popupCloseCtx)->registerExport<ui::IMainWindow>("utests", m_mainWindow);
    }

    void TearDown() override
    {
        modularity::ioc(popupCloseCtx)->unregister<ui::IMainWindow>("utests");
    }

    std::shared_ptr<ui::MainWindowMock> m_mainWindow;
};

TEST_F(UiComponents_MacOSPopupViewCloseControllerTests, Open_ParentItemWithoutWindow_UsesMainWindow)
{
    //! [GIVEN] The popup's parent item is not in any window (QQuickItem::window() is null)
    QQuickItem parentItem;
    ASSERT_EQ(parentItem.window(), nullptr);

    //! [GIVEN] The app has a main window
    QWindow mainWindow;
    ON_CALL(*m_mainWindow, qWindow()).WillByDefault(Return(&mainWindow));

    MacOSPopupViewCloseController controller(popupCloseCtx);
    controller.setParentItem(&parentItem);

    //! [WHEN] The popup opens
    controller.setActive(true);

    //! [THEN] It doesn't crash, and closing it works
    EXPECT_TRUE(controller.active());
    controller.setActive(false);
    EXPECT_FALSE(controller.active());
}

TEST_F(UiComponents_MacOSPopupViewCloseControllerTests, Open_NoParentWindowAndNoMainWindow_DoesNotCrash)
{
    //! [GIVEN] Neither the parent item nor the app has a window
    QQuickItem parentItem;
    ON_CALL(*m_mainWindow, qWindow()).WillByDefault(Return(nullptr));

    MacOSPopupViewCloseController controller(popupCloseCtx);
    controller.setParentItem(&parentItem);

    //! [WHEN] The popup opens and closes
    controller.setActive(true);
    controller.setActive(false);

    //! [THEN] It doesn't crash
    EXPECT_FALSE(controller.active());
}
