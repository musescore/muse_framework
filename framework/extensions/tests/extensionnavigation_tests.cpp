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

#include <memory>

#include <QCoreApplication>
#include <QQuickItem>

#include "modularity/ioc.h"

#include "extensions/qml/Muse/Extensions/extensionnavigation.h"
#include "ui/qml/Muse/Ui/navigationcontrol.h"
#include "ui/qml/Muse/Ui/navigationpanel.h"
#include "ui/qml/Muse/Ui/navigationsection.h"
#include "ui/qml/Muse/Ui/qmlaccessible.h"

#include "ui/tests/mocks/navigationmocks.h"

using namespace ::testing;
using namespace muse;
using namespace muse::extensions;
using namespace muse::ui;

namespace muse::extensions {
class Extensions_NavigationTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_navigationController = std::make_shared<NiceMock<NavigationControllerMock> >();
        modularity::ioc(m_ctx)->registerExport<INavigationController>("utests", m_navigationController);

        m_section = std::make_unique<NavigationSection>(m_ctx);
        m_content = std::make_unique<QQuickItem>();
    }

    void TearDown() override
    {
        m_content.reset();
        m_section.reset();
        modularity::ioc(m_ctx)->unregister<INavigationController>("utests");
    }

    NavigationControl* makeControl(QQuickItem* parent, const QString& name)
    {
        auto item = new QQuickItem();
        auto control = new NavigationControl(m_ctx, item);
        control->setName(name);
        item->setParent(parent);
        item->setParentItem(parent);
        return control;
    }

    const modularity::ContextPtr m_ctx = std::make_shared<modularity::Context>(1);
    std::shared_ptr<NiceMock<NavigationControllerMock> > m_navigationController;
    std::unique_ptr<NavigationSection> m_section;
    std::unique_ptr<QQuickItem> m_content;
};
}

TEST_F(Extensions_NavigationTests, ControlsWithoutPanel_AreAddedInDeclarationOrder)
{
    //! [GIVEN] An extension with controls at different levels, none of which belong to a panel
    NavigationControl* first = makeControl(m_content.get(), "first");
    auto group = new QQuickItem(m_content.get());
    NavigationControl* second = makeControl(group, "second");
    NavigationControl* third = makeControl(m_content.get(), "third");

    //! [WHEN] The extension is shown in a dialog
    ExtensionNavigation navigation(m_content.get(), m_section.get());

    //! [THEN] Each control can be reached using the Tab key, in the order in which they are declared
    ASSERT_TRUE(first->panel() && second->panel() && third->panel());
    EXPECT_EQ(m_section->panels().size(), 3);
    EXPECT_LT(first->panel()->index().order(), second->panel()->index().order());
    EXPECT_LT(second->panel()->index().order(), third->panel()->index().order());
}

TEST_F(Extensions_NavigationTests, PanelOfExtension_IsKept)
{
    //! [GIVEN] An extension that has its own panel, but no section for it
    auto panel = new NavigationPanel(m_ctx, m_content.get());
    NavigationControl* first = makeControl(m_content.get(), "first");
    NavigationControl* second = makeControl(m_content.get(), "second");
    first->setPanel(panel);
    second->setPanel(panel);

    //! [WHEN] The extension is shown in a dialog
    ExtensionNavigation navigation(m_content.get(), m_section.get());

    //! [THEN] The controls are still in that panel, and it's in the section of the dialog
    EXPECT_EQ(first->panel(), panel);
    EXPECT_EQ(second->panel(), panel);
    EXPECT_EQ(panel->section(), m_section.get());
    EXPECT_EQ(m_section->panels().size(), 1);
}

TEST_F(Extensions_NavigationTests, ControlCreatedLater_IsAdded)
{
    //! [GIVEN] A shown extension
    makeControl(m_content.get(), "first");
    ExtensionNavigation navigation(m_content.get(), m_section.get());

    //! [WHEN] It creates another control
    NavigationControl* second = makeControl(m_content.get(), "second");
    QCoreApplication::processEvents();

    //! [THEN] That can be reached too
    ASSERT_TRUE(second->panel());
    EXPECT_EQ(second->panel()->section(), m_section.get());
}

TEST_F(Extensions_NavigationTests, RemovedControl_IsRemovedFromSection)
{
    //! [GIVEN] A shown extension with two controls
    makeControl(m_content.get(), "first");
    NavigationControl* second = makeControl(m_content.get(), "second");
    ExtensionNavigation navigation(m_content.get(), m_section.get());
    ASSERT_EQ(m_section->panels().size(), 2);

    //! [WHEN] It removes one
    delete second->parent();
    QCoreApplication::processEvents();

    //! [THEN] Only the other one is left
    EXPECT_EQ(m_section->panels().size(), 1);
}

TEST_F(Extensions_NavigationTests, PanelOfControl_IsVisibleToScreenReaders)
{
    //! [GIVEN] An extension with a control
    NavigationControl* control = makeControl(m_content.get(), "control");

    //! [WHEN] The extension is shown in a dialog
    ExtensionNavigation navigation(m_content.get(), m_section.get());

    //! [THEN] The panel made for it isn't disabled
    ASSERT_TRUE(control->panel_property());
    EXPECT_TRUE(control->panel_property()->accessible()->accessibleState(accessibility::IAccessible::State::Enabled));
}

TEST_F(Extensions_NavigationTests, ControlMovedOutOfExtension_IsRemovedFromSection)
{
    //! [GIVEN] A shown extension with two controls
    makeControl(m_content.get(), "first");
    NavigationControl* second = makeControl(m_content.get(), "second");
    ExtensionNavigation navigation(m_content.get(), m_section.get());
    ASSERT_EQ(m_section->panels().size(), 2);

    //! [WHEN] One is moved somewhere else
    QQuickItem otherParent;
    auto item = static_cast<QQuickItem*>(second->parent());
    item->setParentItem(&otherParent);
    QCoreApplication::processEvents();

    //! [THEN] Only the other one is left
    EXPECT_EQ(m_section->panels().size(), 1);
    EXPECT_FALSE(second->panel()->section());

    //! [WHEN] It's moved back
    item->setParentItem(m_content.get());
    QCoreApplication::processEvents();

    //! [THEN] It can be reached again
    EXPECT_EQ(m_section->panels().size(), 2);
}

TEST_F(Extensions_NavigationTests, ControlsMoveToNewSection)
{
    //! [GIVEN] A shown extension, whose own panel is already in a section
    NavigationControl* control = makeControl(m_content.get(), "control");
    NavigationControl* ownControl = makeControl(m_content.get(), "ownControl");
    auto ownPanel = new NavigationPanel(m_ctx, m_content.get());
    ownPanel->setSection(m_section.get());
    ownControl->setPanel(ownPanel);
    auto navigation = std::make_unique<ExtensionNavigation>(m_content.get(), m_section.get());

    //! [WHEN] It's shown in another section
    NavigationSection newSection(m_ctx);
    navigation.reset();
    navigation = std::make_unique<ExtensionNavigation>(m_content.get(), &newSection);

    //! [THEN] Only what belonged to the old section by itself stays there
    EXPECT_EQ(control->panel()->section(), &newSection);
    EXPECT_EQ(ownPanel->section(), m_section.get());
}

TEST_F(Extensions_NavigationTests, PanelMovedToOtherSection_StaysThere)
{
    //! [GIVEN] A shown extension with its own panel
    auto panel = new NavigationPanel(m_ctx, m_content.get());
    NavigationControl* control = makeControl(m_content.get(), "control");
    control->setPanel(panel);
    ExtensionNavigation navigation(m_content.get(), m_section.get());
    ASSERT_EQ(panel->section(), m_section.get());

    //! [WHEN] It moves the control somewhere else, and the panel to another section
    NavigationSection otherSection(m_ctx);
    QQuickItem otherParent;
    panel->setSection(&otherSection);
    static_cast<QQuickItem*>(control->parent())->setParentItem(&otherParent);
    QCoreApplication::processEvents();

    //! [THEN] The panel is still in that section
    EXPECT_EQ(panel->section(), &otherSection);
}

TEST_F(Extensions_NavigationTests, FocusedControl_IsActivatedWhenDialogOpens)
{
    //! [GIVEN] An extension that gives the focus to its second control
    makeControl(m_content.get(), "first");
    NavigationControl* second = makeControl(m_content.get(), "second");
    qobject_cast<QQuickItem*>(second->parent())->setFocus(true);

    //! [GIVEN] And a list with a current item, which doesn't have the focus
    auto list = new QQuickItem(m_content.get());
    list->setFlag(QQuickItem::ItemIsFocusScope);
    NavigationControl* current = makeControl(list, "current");
    qobject_cast<QQuickItem*>(current->parent())->setFocus(true);

    ExtensionNavigation navigation(m_content.get(), m_section.get());

    INavigationControl* requested = nullptr;
    m_section->setOnActiveRequested([&requested](INavigationSection*, INavigationPanel*, INavigationControl* control, bool,
                                                 INavigation::ActivationType) {
        requested = control;
    });

    //! [WHEN] The dialog is opened
    m_section->setActive(true);
    QCoreApplication::processEvents();

    //! [THEN] That control is activated instead of the first one
    EXPECT_EQ(requested, second);
}

TEST_F(Extensions_NavigationTests, FocusedControlCreatedLater_IsActivatedWhenDialogOpens)
{
    //! [GIVEN] An extension that creates another control and gives the focus to it
    makeControl(m_content.get(), "first");
    ExtensionNavigation navigation(m_content.get(), m_section.get());
    NavigationControl* second = makeControl(m_content.get(), "second");
    qobject_cast<QQuickItem*>(second->parent())->setFocus(true);
    QCoreApplication::processEvents();

    INavigationControl* requested = nullptr;
    m_section->setOnActiveRequested([&requested](INavigationSection*, INavigationPanel*, INavigationControl* control, bool,
                                                 INavigation::ActivationType) {
        requested = control;
    });

    //! [WHEN] The dialog is opened
    m_section->setActive(true);
    QCoreApplication::processEvents();

    //! [THEN] That control is activated
    EXPECT_EQ(requested, second);
}
