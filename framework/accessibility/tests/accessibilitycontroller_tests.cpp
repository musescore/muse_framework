/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include <map>
#include <memory>
#include <optional>
#include <string>

#include <QKeyEvent>
#include <QRect>
#include <QString>
#include <QVariant>
#include <QWindow>

#include "async/channel.h"
#include "iapplication.h"

#include "accessibility/iaccessible.h"
#include "accessibility/internal/accessibilitycontroller.h"
#include "accessibility/internal/accessibleobject.h"
#include "global/tests/mocks/applicationmock.h"

#include "modularity/ioc.h"
#include "ui/tests/mocks/mainwindowmock.h"
#include "global/tests/mocks/applicationmock.h"
#include "mocks/accessibleapprootobjectmock.h"
#include "rcommand/tests/mocks/commanddispatchermock.h"
#include "rcommand/tests/mocks/commandsregistermock.h"
#include "ui/tests/mocks/navigationmocks.h"

class QEvent;

using ::testing::_;
using ::testing::DoAll;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;
using ::testing::SaveArg;

using namespace muse;
using namespace muse::accessibility;

static const muse::modularity::ContextPtr utestCtx = std::make_shared<muse::modularity::Context>(1);

class Accessibility_ControllerTests : public ::testing::Test
{
public:

    void SetUp() override
    {
        m_controller = std::make_shared<AccessibilityController>(utestCtx);

        m_controller->setAccessibilityEnabled(true);

        m_mainWindow = std::make_shared<NiceMock<muse::ui::MainWindowMock> >();
        m_controller->mainWindow.set(m_mainWindow);

        m_application = std::make_shared<NiceMock<ApplicationMock> >();
        m_controller->application.set(m_application);

        m_appRootObject = std::make_shared<NiceMock<AccessibleAppRootObjectMock> >();
        m_controller->appRootObject.set(m_appRootObject);

        m_navigationController = std::make_shared<NiceMock<muse::ui::NavigationControllerMock> >();
        m_controller->navigationController.set(m_navigationController);

        m_commandDispatcher = std::make_shared<NiceMock<muse::rcommand::CommandDispatcherMock> >();
        m_controller->commandDispatcher.set(m_commandDispatcher);
        ON_CALL(*m_commandDispatcher, preDispatch()).WillByDefault(Return(m_preDispatchChannel));
        ON_CALL(*m_commandDispatcher, postDispatch()).WillByDefault(Return(m_postDispatchChannel));

        m_commandsRegister = std::make_shared<NiceMock<muse::rcommand::CommandsRegisterMock> >();
        m_controller->commandsRegister.set(m_commandsRegister);
        ON_CALL(*m_commandsRegister, commandInfo(_)).WillByDefault(ReturnRef(m_emptyCommandInfo));
        ON_CALL(*m_commandsRegister, commandModuleName(_)).WillByDefault(ReturnRef(m_emptyModuleName));
    }

    class AccessibleItem : public IAccessible
    {
    public:
        void setParent(IAccessible* parent) { m_parent = parent; }

        const IAccessible* accessibleParent() const override { return m_parent; }
        size_t accessibleChildCount() const override { return m_children.size(); }
        IAccessible* accessibleChild(size_t i) const override { return m_children.at(i); }
        QWindow* accessibleWindow() const override { return m_window; }
        muse::modularity::ContextPtr iocContext() const override { return muse::modularity::globalCtx(); }
        IAccessible::Role accessibleRole() const override { return m_role; }
        QString accessibleName() const override { return m_name; }
        QString accessibleDescription() const override { return m_description; }
        bool accessibleState(State st) const override
        {
            if (st == State::Enabled) {
                return m_enabled;
            }
            if (st == State::Checked) {
                return m_checked;
            }
            return true;
        }

        QRect accessibleRect() const override { return m_rect; }
        QRect accessibleVisibleRect() const override { return m_visibleRect.value_or(m_rect); }
        bool accessibleIgnored() const override { return false; }

        QVariant accessibleValue() const override { return QString(); }
        QVariant accessibleMaximumValue() const override { return QString(); }
        QVariant accessibleMinimumValue() const override { return QString(); }
        QVariant accessibleValueStepSize() const override { return QString(); }

        void accessibleSelection(int, int*, int*) const override { }
        int accessibleSelectionCount() const override { return 0; }

        int accessibleCursorPosition() const override { return 0; }

        QString accessibleText(int, int) const override { return QString(); }

        QString accessibleTextBeforeOffset(int, TextBoundaryType, int*, int*) const override { return QString(); }
        QString accessibleTextAfterOffset(int, TextBoundaryType, int*, int*) const override { return QString(); }
        QString accessibleTextAtOffset(int, TextBoundaryType, int*, int*) const override { return QString(); }
        int accessibleCharacterCount() const override { return 0; }

        int accessibleRowIndex() const override { return 0; }

        async::Channel<IAccessible::Property, Val> accessiblePropertyChanged() const override
        {
            return m_propertyChanged;
        }

        async::Channel<IAccessible::State, bool> accessibleStateChanged() const override
        {
            return m_stateChanged;
        }

        void setState(State, bool) override {}

        async::Channel<IAccessible::Property, Val> m_propertyChanged;
        async::Channel<IAccessible::State, bool> m_stateChanged;

        IAccessible* m_parent = nullptr;
        std::vector<IAccessible*> m_children;
        QWindow* m_window = nullptr;
        IAccessible::Role m_role = IAccessible::NoRole;
        QString m_name;
        QString m_description;
        QRect m_rect;
        std::optional<QRect> m_visibleRect;
        bool m_enabled = true;
        bool m_checked = false;
    };

    void TearDown() override
    {
        for (auto it = m_items.rbegin(); it != m_items.rend(); ++it) {
            m_controller->unreg(it->get());
        }
        m_items.clear();

        //! NOTE: need if tested class was created as a shared pointer
        testing::Mock::AllowLeak(m_mainWindow.get());
        testing::Mock::AllowLeak(m_application.get());
        testing::Mock::AllowLeak(m_appRootObject.get());
        testing::Mock::AllowLeak(m_navigationController.get());
        testing::Mock::AllowLeak(m_commandDispatcher.get());
        testing::Mock::AllowLeak(m_commandsRegister.get());
    }

    //! Makes an item that is owned by the test; without a parent, it is a child of the root
    AccessibleItem* makeItem(IAccessible::Role role, const QRect& rect, AccessibleItem* parent = nullptr)
    {
        auto item = std::make_unique<AccessibleItem>();
        item->m_role = role;
        item->m_rect = rect;

        if (parent) {
            item->setParent(parent);
            parent->m_children.push_back(item.get());
        } else {
            item->setParent(m_controller.get());
        }

        m_items.push_back(std::move(item));
        return m_items.back().get();
    }

    static const IAccessible* itemOf(const QAccessibleInterface* iface)
    {
        return iface ? static_cast<AccessibleObject*>(iface->object())->item() : nullptr;
    }

    const IAccessible* root() const
    {
        return m_controller.get();
    }

    AccessibleItem* makeItemWithRegisteredParent()
    {
        AccessibleItem* parent = new AccessibleItem();
        parent->setParent(m_controller.get());
        m_controller->reg(parent);

        AccessibleItem* item = new AccessibleItem();
        item->setParent(parent);

        return item;
    }

#ifdef Q_OS_LINUX
    void expectDispatchEventOnFocus(QEvent** event)
    {
        //! For Linux it needs to send spontaneous event for canceling reading the name of previous control on accessibility
        QWindow* window = new QWindow();
        EXPECT_CALL(*m_mainWindow, qWindow()).WillOnce(Return(window));
        EXPECT_CALL(*m_application, notify(window, _)).WillOnce(DoAll(SaveArg<1>(event), Return(true)));
    }

    void notExpectDispatchEventOnFocus()
    {
        //! If accessibility is active then the accessibility system should handle sended event,
        //! Otherwise, the item that is currently on focus will process the signal
        //! So, shouldn't dispatch event if accessibility is not active
        QWindow* window = new QWindow();
        EXPECT_CALL(*m_mainWindow, qWindow()).Times(0);
        EXPECT_CALL(*m_application, notify(window, _)).Times(0);
    }

    void checkDispatchEventOnFocus(const QEvent* event)
    {
        EXPECT_TRUE(event);
        EXPECT_TRUE(event->spontaneous());
    }

#else
    void expectDispatchEventOnFocus(QEvent**) {}
    void notExpectDispatchEventOnFocus() {}
    void checkDispatchEventOnFocus(const QEvent*) {}
#endif

    void activateAndFocus(AccessibleItem* item)
    {
        ON_CALL(*m_appRootObject, isAccessibilityActive()).WillByDefault(Return(true));
        ON_CALL(*m_navigationController, activeSection()).WillByDefault(
            Return(reinterpret_cast<muse::ui::INavigationSection*>(1)));
        if (!m_controller->isReg(item)) {
            m_controller->reg(item);
        }
        item->accessibleStateChanged().send(IAccessible::State::Focused, true);
    }

    void registerCommand(const rcommand::Command& command, const std::string& moduleName, const char* title)
    {
        auto [moduleIt, moduleInserted] = m_moduleNames.insert_or_assign(command, moduleName);
        UNUSED(moduleInserted);
        rcommand::CommandInfo info;
        info.command = command;
        info.title = MnemonicString("test", title);
        auto [infoIt, infoInserted] = m_commandInfos.insert_or_assign(command, std::move(info));
        UNUSED(infoInserted);

        ON_CALL(*m_commandsRegister, commandModuleName(command)).WillByDefault(ReturnRef(moduleIt->second));
        ON_CALL(*m_commandsRegister, commandInfo(command)).WillByDefault(ReturnRef(infoIt->second));
    }

    void dispatchCommand(const rcommand::Command& alias, const rcommand::Command& actual)
    {
        bool allowDispatch = true;
        m_preDispatchChannel.send(alias, actual, &allowDispatch);
        m_postDispatchChannel.send(alias, actual);
    }

    std::shared_ptr<AccessibilityController> m_controller;
    std::shared_ptr<muse::ui::MainWindowMock> m_mainWindow;
    std::shared_ptr<AccessibleAppRootObjectMock> m_appRootObject;
    std::shared_ptr<ApplicationMock> m_application;
    std::shared_ptr<muse::ui::NavigationControllerMock> m_navigationController;
    std::shared_ptr<muse::rcommand::CommandDispatcherMock> m_commandDispatcher;
    std::shared_ptr<muse::rcommand::CommandsRegisterMock> m_commandsRegister;

    async::Channel<const rcommand::Command&, const rcommand::Command&, bool*> m_preDispatchChannel;
    async::Channel<const rcommand::Command&, const rcommand::Command&> m_postDispatchChannel;
    rcommand::CommandInfo m_emptyCommandInfo;
    std::string m_emptyModuleName;
    std::map<rcommand::Command, std::string> m_moduleNames;
    std::map<rcommand::Command, rcommand::CommandInfo> m_commandInfos;

    std::vector<std::unique_ptr<AccessibleItem> > m_items;
};

TEST_F(Accessibility_ControllerTests, SendEventOnFocusChanged)
{
    //! [GIVEN] Accessibility is active
    ON_CALL(*m_appRootObject, isAccessibilityActive()).WillByDefault(Return(true));
    //! [GIVEN] Navigation has an active section (so isEnabled() returns true)
    ON_CALL(*m_navigationController, activeSection()).WillByDefault(Return(reinterpret_cast<muse::ui::INavigationSection*>(1)));

    //! [GIVEN] Two items
    AccessibleItem* item1 = makeItemWithRegisteredParent();
    AccessibleItem* item2 = makeItemWithRegisteredParent();

    //! [GIVEN] Register items
    m_controller->reg(item1);
    m_controller->reg(item2);

    //! [GIVEN] First is on focus
    item1->accessibleStateChanged().send(IAccessible::State::Focused, true);

    QEvent* event = nullptr;
    expectDispatchEventOnFocus(&event);

    //! [WHEN] Focus on second item
    item2->accessibleStateChanged().send(IAccessible::State::Focused, true);

    //! [THEN] It is expected that there will be an event dispatch when the focus is changed
    checkDispatchEventOnFocus(event);

    delete item1;
    delete item2;

    //! NOTE: need if tested class was created as a shared pointer
    testing::Mock::AllowLeak(m_mainWindow.get());
    testing::Mock::AllowLeak(m_application.get());
    testing::Mock::AllowLeak(m_appRootObject.get());
    testing::Mock::AllowLeak(m_navigationController.get());
}

TEST_F(Accessibility_ControllerTests, NotSendEventOnFocusChangedIfAccessibilityIsNotActive)
{
    //! [GIVEN] Accessibility is not active
    ON_CALL(*m_appRootObject, isAccessibilityActive()).WillByDefault(Return(false));

    //! [GIVEN] Two items
    AccessibleItem* item1 = makeItemWithRegisteredParent();
    AccessibleItem* item2 = makeItemWithRegisteredParent();

    //! [GIVEN] Register items
    m_controller->reg(item1);
    m_controller->reg(item2);

    notExpectDispatchEventOnFocus();

    //! [GIVEN] First is on focus
    item1->accessibleStateChanged().send(IAccessible::State::Focused, true);

    //! [WHEN] Focus on second item
    item2->accessibleStateChanged().send(IAccessible::State::Focused, true);

    delete item1;
    delete item2;

    //! NOTE: need if tested class was created as a shared pointer
    testing::Mock::AllowLeak(m_mainWindow.get());
    testing::Mock::AllowLeak(m_application.get());
    testing::Mock::AllowLeak(m_appRootObject.get());
    testing::Mock::AllowLeak(m_navigationController.get());
}

TEST_F(Accessibility_ControllerTests, ChildAtFindsTheMostSpecificItem)
{
    //! [GIVEN] A panel with a list item and a smaller button that overlap without being nested
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 200, 200));
    AccessibleItem* listItem = makeItem(IAccessible::ListItem, QRect(0, 0, 100, 50), panel);
    AccessibleItem* button = makeItem(IAccessible::Button, QRect(10, 10, 20, 20), panel);
    m_controller->reg(panel);

    //! [THEN] The button is found where it covers the list item, and the list item elsewhere
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 15, 15)), button);
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 80, 40)), listItem);

    //! [THEN] Nothing is found outside every item
    EXPECT_EQ(m_controller->childAt(root(), 500, 500), nullptr);
}

TEST_F(Accessibility_ControllerTests, ChildAtLooksIntoItemsWithoutGeometry)
{
    //! [GIVEN] A button inside a container that has no geometry of its own
    AccessibleItem* container = makeItem(IAccessible::Panel, QRect());
    AccessibleItem* button = makeItem(IAccessible::Button, QRect(10, 10, 20, 20), container);
    m_controller->reg(container);

    //! [THEN] The button is found
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 15, 15)), button);
}

TEST_F(Accessibility_ControllerTests, ChildAtFindsChildrenOutsideTheirParent)
{
    //! [GIVEN] A panel, with a button that sticks out of it
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* button = makeItem(IAccessible::Button, QRect(90, 10, 30, 20), panel);
    m_controller->reg(panel);

    //! [THEN] The button is found outside the panel too
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 95, 15)), button);
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 110, 15)), button);
}

TEST_F(Accessibility_ControllerTests, ChildAtSkipsWhatIsClippedAway)
{
    //! [GIVEN] A button, and a list item of a scrolled list that lies below the button but is clipped away
    AccessibleItem* toolbar = makeItem(IAccessible::Panel, QRect(0, 0, 200, 50));
    AccessibleItem* button = makeItem(IAccessible::Button, QRect(0, 0, 50, 50), toolbar);
    AccessibleItem* list = makeItem(IAccessible::Panel, QRect(0, 50, 200, 150));
    AccessibleItem* listItem = makeItem(IAccessible::ListItem, QRect(0, 20, 20, 20), list);
    listItem->m_visibleRect = QRect();
    m_controller->reg(toolbar);
    m_controller->reg(list);

    //! [THEN] The button is found, although the list item is smaller
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 10, 30)), button);
}

TEST_F(Accessibility_ControllerTests, ChildAtComparesVisibleRectsAcrossLevels)
{
    //! [GIVEN] A large button in a panel, mostly clipped away, and a smaller button outside the panel
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect());
    AccessibleItem* large = makeItem(IAccessible::Button, QRect(0, 0, 100, 100), panel);
    large->m_visibleRect = QRect(0, 0, 10, 10);
    AccessibleItem* small = makeItem(IAccessible::Button, QRect(0, 0, 20, 20));
    m_controller->reg(panel);
    m_controller->reg(small);

    //! [THEN] The large button is found: what is left of it is smaller
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 5, 5)), large);
}

TEST_F(Accessibility_ControllerTests, ChildAtSkipsWhatThePlatformIgnores)
{
    //! [GIVEN] A button, covered by a smaller item without a role and by a smaller disabled button
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 200, 200));
    AccessibleItem* button = makeItem(IAccessible::Button, QRect(0, 0, 50, 50), panel);
    makeItem(IAccessible::NoRole, QRect(0, 0, 10, 10), panel);
    AccessibleItem* disabled = makeItem(IAccessible::Button, QRect(20, 20, 10, 10), panel);
    disabled->m_enabled = false;
    m_controller->reg(panel);

    //! [THEN] The button is found under both
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 5, 5)), button);
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 25, 25)), button);
}

TEST_F(Accessibility_ControllerTests, WindowShowsOnlyItsOwnItems)
{
    QWindow window1;
    QWindow window2;

    //! [GIVEN] Overlapping items at the root: one in each window, and one whose window is not known
    AccessibleItem* item1 = makeItem(IAccessible::Button, QRect(0, 0, 50, 50));
    item1->m_window = &window1;
    AccessibleItem* item2 = makeItem(IAccessible::Button, QRect(0, 0, 10, 10));
    item2->m_window = &window2;
    AccessibleItem* unknown = makeItem(IAccessible::Button, QRect(100, 100, 50, 50));
    m_controller->reg(item1);
    m_controller->reg(item2);
    m_controller->reg(unknown);

    //! [THEN] The first window shows its own item and the one whose window is not known
    ASSERT_EQ(m_controller->childCount(root(), &window1), 2);
    EXPECT_EQ(itemOf(m_controller->child(root(), 0, &window1)), item1);
    EXPECT_EQ(itemOf(m_controller->child(root(), 1, &window1)), unknown);

    QAccessibleInterface* unknownIface = m_controller->child(root(), 1, &window1);
    EXPECT_EQ(m_controller->indexOfChild(root(), unknownIface, &window1), 1);
    EXPECT_EQ(m_controller->indexOfChild(root(), m_controller->child(root(), 1), &window1), -1);

    //! [THEN] The item of the other window is not hit in the first, although it is smaller
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 5, 5, &window1)), item1);
    EXPECT_EQ(itemOf(m_controller->childAt(root(), 5, 5, &window2)), item2);

    //! [THEN] Without a window, all items are shown
    EXPECT_EQ(m_controller->childCount(root()), 3);
}

TEST_F(Accessibility_ControllerTests, ItemLeavesTheRootWhenItGetsAParent)
{
    //! [GIVEN] A panel, and an item that is registered before it has a parent of its own
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect());
    AccessibleItem* item = makeItem(IAccessible::Button, QRect());
    m_controller->reg(panel);
    m_controller->reg(item);
    ASSERT_EQ(m_controller->childCount(root()), 2);

    //! [WHEN] The item is given the panel as its parent
    item->setParent(panel);
    panel->m_children.push_back(item);
    item->m_propertyChanged.send(IAccessible::Property::Parent, Val());

    //! [THEN] It is no longer a child of the root
    ASSERT_EQ(m_controller->childCount(root()), 1);
    EXPECT_EQ(itemOf(m_controller->child(root(), 0)), panel);

    //! [WHEN] The item is left without a parent again
    panel->m_children.clear();
    item->setParent(m_controller.get());
    item->m_propertyChanged.send(IAccessible::Property::Parent, Val());

    //! [THEN] It is a child of the root again
    EXPECT_EQ(m_controller->childCount(root()), 2);
}

TEST_F(Accessibility_ControllerTests, PostDispatchAnnouncesCommandTitleWhenNothingChanged)
{
    //! [GIVEN] A focused item and direct/redirected commands
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* item = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    m_controller->reg(panel);
    activateAndFocus(item);

    const rcommand::Command baseCmd("command://notation/toggle-articulation");
    const rcommand::Command aliasCmd("command://notation/toggle-articulation/staccato");
    registerCommand(baseCmd, "notation", "Toggle articulation");
    registerCommand(aliasCmd, "notation", "Staccato");

    //! [WHEN] A direct command completes without emitting accessibility events
    dispatchCommand(rcommand::Command(), baseCmd);

    //! [THEN] The base command title is announced
    EXPECT_EQ(m_controller->announcement(), QString("Toggle articulation"));

    //! [WHEN] A redirected alias command completes without emitting accessibility events
    dispatchCommand(aliasCmd, baseCmd);

    //! [THEN] The alias title is preferred over the base command title
    EXPECT_EQ(m_controller->announcement(), QString("Staccato"));
}

TEST_F(Accessibility_ControllerTests, PostDispatchSkipsNavigationModuleCommands)
{
    //! [GIVEN] A focused item and navigation module commands with non-empty titles
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* item = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    m_controller->reg(panel);
    activateAndFocus(item);

    const rcommand::Command rightCmd("command://navigation/right");
    const rcommand::Command triggerCmd("command://navigation/trigger-control");
    const rcommand::Command aliasCmd("command://ui/alias-right");
    registerCommand(rightCmd, "navigation", "Right");
    registerCommand(triggerCmd, "navigation", "Trigger control");
    registerCommand(aliasCmd, "ui", "Alias right");

    //! [WHEN] Direct navigation commands complete without moving focus
    dispatchCommand(rcommand::Command(), rightCmd);
    EXPECT_TRUE(m_controller->announcement().isEmpty());

    dispatchCommand(rcommand::Command(), triggerCmd);
    EXPECT_TRUE(m_controller->announcement().isEmpty());

    //! [WHEN] An alias redirecting to a navigation command completes without moving focus
    dispatchCommand(aliasCmd, rightCmd);
    EXPECT_TRUE(m_controller->announcement().isEmpty());
}

TEST_F(Accessibility_ControllerTests, PostDispatchSkipsWhenFocusedDescriptionChanged)
{
    //! [GIVEN] A focused item and a command
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* item = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    item->m_name = "Note C4";
    m_controller->reg(panel);
    activateAndFocus(item);

    const rcommand::Command cmd("command://notation/add-to-selection/next-chord");
    registerCommand(cmd, "notation", "Add next chord to selection");

    //! [WHEN] Only the focused item's description changes during dispatch
    bool allowDispatch = true;
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    item->m_description = "Selected range";
    item->m_propertyChanged.send(IAccessible::Property::Description, Val());
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] postDispatch does not interrupt with the command title
    EXPECT_TRUE(m_controller->announcement().isEmpty());
}

TEST_F(Accessibility_ControllerTests, PostDispatchSkipsWhenSameItemRefocused)
{
    //! [GIVEN] A focused item and a range selection command
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* item = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    item->m_name = "Note C4";
    m_controller->reg(panel);
    activateAndFocus(item);

    const rcommand::Command cmd("command://notation/add-to-selection/next-chord");
    registerCommand(cmd, "notation", "Add next chord to selection");

    //! [WHEN] The same focused item is refocused with an unchanged name during dispatch
    bool allowDispatch = true;
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    item->m_stateChanged.send(IAccessible::State::Focused, true);
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] postDispatch does not interrupt with the command title
    EXPECT_TRUE(m_controller->announcement().isEmpty());
}

TEST_F(Accessibility_ControllerTests, PostDispatchSkipsWhenAnnouncementClearedBySubsequentFocus)
{
    //! [GIVEN] A focused item with a sibling for revoicing
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* item = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    item->m_name = "Note C4";
    m_controller->reg(panel);
    activateAndFocus(item);

    const rcommand::Command cmd("command://notation/toggle-note-input");
    registerCommand(cmd, "notation", "Note input");

    //! [WHEN] An announcement is emitted and then cleared by refocusing the same item
    bool allowDispatch = true;
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    m_controller->announce("Note input mode");
    item->m_stateChanged.send(IAccessible::State::Focused, true);
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] postDispatch does not overwrite with the command title
    EXPECT_TRUE(m_controller->announcement().isEmpty());
}

TEST_F(Accessibility_ControllerTests, PostDispatchSkipsFocusedCheckedStateButNotBackgroundStateChange)
{
    //! [GIVEN] A focused item and a background sibling item
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* focused = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    AccessibleItem* background = makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    m_controller->reg(panel);
    activateAndFocus(focused);

    const rcommand::Command cmd("command://notation/toggle-articulation/staccato");
    registerCommand(cmd, "notation", "Staccato");

    //! [WHEN] Only a non-focused background item changes Enabled and Checked states during dispatch
    bool allowDispatch = true;
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    background->m_enabled = false;
    background->m_stateChanged.send(IAccessible::State::Enabled, false);
    background->m_checked = true;
    background->m_stateChanged.send(IAccessible::State::Checked, true);
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] The command title is still announced
    EXPECT_EQ(m_controller->announcement(), QString("Staccato"));

    //! [WHEN] The focused item changes its Checked state during dispatch
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    focused->m_checked = true;
    focused->m_stateChanged.send(IAccessible::State::Checked, true);
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] postDispatch does not announce the command title
    EXPECT_TRUE(m_controller->announcement().isEmpty());
}

TEST_F(Accessibility_ControllerTests, PostDispatchDoesNotMatchDestroyedPreDispatchFocus)
{
    //! [GIVEN] Three sibling items, with the first focused
    AccessibleItem* panel = makeItem(IAccessible::Panel, QRect(0, 0, 100, 100));
    AccessibleItem* item1 = makeItem(IAccessible::Button, QRect(0, 0, 20, 20), panel);
    AccessibleItem* item2 = makeItem(IAccessible::Button, QRect(30, 0, 20, 20), panel);
    AccessibleItem* item3 = makeItem(IAccessible::Button, QRect(60, 0, 20, 20), panel);
    m_controller->reg(panel);
    activateAndFocus(item1);

    const rcommand::Command cmd("command://notation/delete");
    registerCommand(cmd, "notation", "Delete");

    //! [WHEN] The pre-dispatch focused item is unregistered and no focus remains
    bool allowDispatch = true;
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    m_controller->unreg(item1);
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] No announcement is emitted
    EXPECT_TRUE(m_controller->announcement().isEmpty());

    //! [WHEN] Focus moves to item2, then item2 is unregistered and focus moves to item3
    activateAndFocus(item2);
    m_preDispatchChannel.send(rcommand::Command(), cmd, &allowDispatch);
    m_controller->unreg(item2);
    item3->m_stateChanged.send(IAccessible::State::Focused, true);
    m_postDispatchChannel.send(rcommand::Command(), cmd);

    //! [THEN] No announcement is emitted
    EXPECT_TRUE(m_controller->announcement().isEmpty());
}
