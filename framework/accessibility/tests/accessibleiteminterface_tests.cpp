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
#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <memory>
#include <unordered_map>

#include <QAccessible>
#include <QCoreApplication>
#include <QWindow>

#include "async/processevents.h"

#include "accessibility/iaccessible.h"
#include "accessibility/internal/accessibilitycontroller.h"
#include "accessibility/internal/accessibleapprootobject.h"
#include "accessibility/internal/accessibleiteminterface.h"
#include "accessibility/internal/accessibleobject.h"
#include "accessibility/internal/accessiblewindowinterface.h"

#include "global/tests/mocks/applicationmock.h"
#include "rcommand/tests/mocks/commanddispatchermock.h"
#include "rcommand/tests/mocks/commandsregistermock.h"
#include "ui/tests/mocks/mainwindowmock.h"
#include "ui/tests/mocks/navigationmocks.h"
#include "mocks/accessibleapprootobjectmock.h"

using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using namespace muse;
using namespace muse::accessibility;

namespace {
class StubAccessibleItem : public IAccessible
{
public:
    IAccessible* m_parent = nullptr;
    IAccessible::Role m_role = IAccessible::Role::NoRole;
    QString m_name;
    QString m_description;
    QString m_text;
    std::vector<IAccessible*> m_children;
    std::unordered_map<IAccessible::State, bool> m_states;
    async::Channel<IAccessible::Property, Val> m_propertyChanged;
    async::Channel<IAccessible::State, bool> m_stateChanged;

    const IAccessible* accessibleParent() const override { return m_parent; }
    size_t accessibleChildCount() const override { return m_children.size(); }
    IAccessible* accessibleChild(size_t i) const override { return i < m_children.size() ? m_children[i] : nullptr; }
    QWindow* accessibleWindow() const override { return nullptr; }
    muse::modularity::ContextPtr iocContext() const override { return muse::modularity::globalCtx(); }

    IAccessible::Role accessibleRole() const override { return m_role; }
    QString accessibleName() const override { return m_name; }
    QString accessibleDescription() const override { return m_description; }
    bool accessibleState(State st) const override
    {
        auto it = m_states.find(st);
        return it != m_states.end() ? it->second : false;
    }

    QRect accessibleRect() const override { return QRect(); }
    bool accessibleIgnored() const override { return false; }

    QVariant accessibleValue() const override { return QVariant(); }
    QVariant accessibleMaximumValue() const override { return QVariant(); }
    QVariant accessibleMinimumValue() const override { return QVariant(); }
    QVariant accessibleValueStepSize() const override { return QVariant(); }

    bool m_textEditable = false;
    void accessibleSelection(int, int*, int*) const override {}
    int accessibleSelectionCount() const override { return 0; }
    bool accessibleTextEditable() const override { return m_textEditable; }
    int accessibleCursorPosition() const override { return 0; }
    QString accessibleText(int start, int end) const override { return m_text.mid(start, end - start); }
    QString accessibleTextBeforeOffset(int, TextBoundaryType, int*, int*) const override { return QString(); }
    QString accessibleTextAfterOffset(int, TextBoundaryType, int*, int*) const override { return QString(); }
    QString accessibleTextAtOffset(int, TextBoundaryType, int*, int*) const override { return QString(); }
    int accessibleCharacterCount() const override { return static_cast<int>(m_text.size()); }
    int accessibleRowIndex() const override { return 0; }

    async::Channel<IAccessible::Property, Val> accessiblePropertyChanged() const override { return m_propertyChanged; }
    async::Channel<IAccessible::State, bool> accessibleStateChanged() const override { return m_stateChanged; }
    void setState(State st, bool arg) override { m_states[st] = arg; }
};

class AccessibleItemInterfaceTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_ctx = std::make_shared<muse::modularity::Context>(42);
        m_controller = std::make_shared<AccessibilityController>(m_ctx);
        m_controller->setAccessibilityEnabled(true);

        m_mainWindow = std::make_shared<NiceMock<muse::ui::MainWindowMock> >();
        m_app = std::make_shared<NiceMock<ApplicationMock> >();
        m_appRoot = std::make_shared<NiceMock<AccessibleAppRootObjectMock> >();
        m_nav = std::make_shared<NiceMock<muse::ui::NavigationControllerMock> >();
        m_cmdDispatcher = std::make_shared<NiceMock<muse::rcommand::CommandDispatcherMock> >();
        m_cmdRegister = std::make_shared<NiceMock<muse::rcommand::CommandsRegisterMock> >();

        ON_CALL(*m_appRoot, isAccessibilityActive()).WillByDefault(Return(true));
        ON_CALL(*m_nav, activeSection()).WillByDefault(Return(reinterpret_cast<muse::ui::INavigationSection*>(1)));
        ON_CALL(*m_cmdDispatcher, preDispatch()).WillByDefault(Return(m_preDispatch));
        ON_CALL(*m_cmdDispatcher, postDispatch()).WillByDefault(Return(m_postDispatch));

        m_controller->mainWindow.set(m_mainWindow);
        m_controller->application.set(m_app);
        m_controller->appRootObject.set(m_appRoot);
        m_controller->navigationController.set(m_nav);
        m_controller->commandDispatcher.set(m_cmdDispatcher);
        m_controller->commandsRegister.set(m_cmdRegister);
    }

    void TearDown() override
    {
        m_controller->deinit();
        testing::Mock::AllowLeak(m_mainWindow.get());
        testing::Mock::AllowLeak(m_app.get());
        testing::Mock::AllowLeak(m_appRoot.get());
        testing::Mock::AllowLeak(m_nav.get());
        testing::Mock::AllowLeak(m_cmdDispatcher.get());
        testing::Mock::AllowLeak(m_cmdRegister.get());
    }

    void initControllerTree()
    {
        m_controller->reg(m_controller.get());
        muse::async::processMessages();
        QCoreApplication::processEvents();
    }

    muse::modularity::ContextPtr m_ctx;
    std::shared_ptr<AccessibilityController> m_controller;
    std::shared_ptr<muse::ui::MainWindowMock> m_mainWindow;
    std::shared_ptr<ApplicationMock> m_app;
    std::shared_ptr<AccessibleAppRootObjectMock> m_appRoot;
    std::shared_ptr<muse::ui::NavigationControllerMock> m_nav;
    std::shared_ptr<muse::rcommand::CommandDispatcherMock> m_cmdDispatcher;
    std::shared_ptr<muse::rcommand::CommandsRegisterMock> m_cmdRegister;
    async::Channel<const muse::rcommand::Command&, const muse::rcommand::Command&, bool*> m_preDispatch;
    async::Channel<const muse::rcommand::Command&, const muse::rcommand::Command&> m_postDispatch;
};
}

TEST_F(AccessibleItemInterfaceTests, InterfaceCast_UsesMuRoleAndPreservesActionAndTableChecks)
{
    StubAccessibleItem parent;
    parent.m_parent = m_controller.get();
    parent.m_role = IAccessible::Role::List;
    parent.m_states[IAccessible::State::Enabled] = true;
    m_controller->reg(&parent);

    StubAccessibleItem item;
    item.m_states[IAccessible::State::Enabled] = true;
    m_controller->reg(&item);

    AccessibleObject obj(&item);
    obj.setController(m_controller);
    AccessibleItemInterface iface(&obj);
    QAccessibleInterface& qIface = iface;

    item.m_role = IAccessible::Role::ListItem;
    EXPECT_EQ(qIface.interface_cast(QAccessible::TableCellInterface), nullptr);

    item.m_parent = &parent;
    EXPECT_NE(qIface.interface_cast(QAccessible::TableCellInterface), nullptr);
    EXPECT_NE(qIface.interface_cast(QAccessible::ActionInterface), nullptr);

    item.m_role = IAccessible::Role::SilentRole;
    EXPECT_EQ(qIface.interface_cast(QAccessible::TableCellInterface), nullptr);

    item.m_role = IAccessible::Role::Range;
    EXPECT_NE(qIface.interface_cast(QAccessible::ValueInterface), nullptr);

    item.m_role = IAccessible::Role::SpinBox;
    EXPECT_NE(qIface.interface_cast(QAccessible::ValueInterface), nullptr);
    EXPECT_NE(qIface.interface_cast(QAccessible::TextInterface), nullptr);

    item.m_role = IAccessible::Role::EditableText;
    EXPECT_NE(qIface.interface_cast(QAccessible::TextInterface), nullptr);

    m_controller->unreg(&item);
    m_controller->unreg(&parent);
}

TEST_F(AccessibleItemInterfaceTests, DisabledState_NotInvisibleAndPreservesCheckedSelected)
{
    StubAccessibleItem checkBox;
    checkBox.m_role = IAccessible::Role::CheckBox;
    checkBox.m_states[IAccessible::State::Enabled] = false;
    checkBox.m_states[IAccessible::State::Checked] = true;
    checkBox.m_states[IAccessible::State::Focused] = true;

    AccessibleObject cbObj(&checkBox);
    cbObj.setController(m_controller);
    AccessibleItemInterface cbIface(&cbObj);
    const QAccessible::State cbState = cbIface.state();
    EXPECT_TRUE(cbState.disabled);
    EXPECT_FALSE(cbState.invisible);
    EXPECT_FALSE(cbState.focusable);
    EXPECT_FALSE(cbState.focused);
    EXPECT_TRUE(cbState.checkable);
    EXPECT_TRUE(cbState.checked);

    StubAccessibleItem listItem;
    listItem.m_role = IAccessible::Role::ListItem;
    listItem.m_states[IAccessible::State::Enabled] = false;
    listItem.m_states[IAccessible::State::Selected] = true;

    AccessibleObject liObj(&listItem);
    liObj.setController(m_controller);
    AccessibleItemInterface liIface(&liObj);
    const QAccessible::State liState = liIface.state();
    EXPECT_TRUE(liState.disabled);
    EXPECT_FALSE(liState.invisible);
    EXPECT_TRUE(liState.selectable);
    EXPECT_TRUE(liState.selected);

    StubAccessibleItem editItem;
    editItem.m_role = IAccessible::Role::EditableText;
    editItem.m_states[IAccessible::State::Enabled] = false;
    editItem.m_textEditable = true;

    AccessibleObject editObj(&editItem);
    editObj.setController(m_controller);
    AccessibleItemInterface editIface(&editObj);
    EXPECT_TRUE(editIface.state().disabled);
    EXPECT_FALSE(editIface.state().editable);
}

TEST_F(AccessibleItemInterfaceTests, ButtonAndMenuItem_CheckableState)
{
    for (IAccessible::Role role : { IAccessible::Role::Button, IAccessible::Role::MenuItem }) {
        StubAccessibleItem item;
        item.m_role = role;
        item.m_states[IAccessible::State::Enabled] = true;
        AccessibleObject obj(&item);
        obj.setController(m_controller);
        AccessibleItemInterface iface(&obj);

        EXPECT_FALSE(iface.state().checkable);
        EXPECT_FALSE(iface.state().checked);

        item.m_states[IAccessible::State::Checkable] = true;
        EXPECT_TRUE(iface.state().checkable);
        EXPECT_FALSE(iface.state().checked);

        item.m_states[IAccessible::State::Checked] = true;
        EXPECT_TRUE(iface.state().checkable);
        EXPECT_TRUE(iface.state().checked);
    }
}

TEST_F(AccessibleItemInterfaceTests, ExpiredController_DoesNotCrash)
{
    std::shared_ptr<AccessibilityController> tempController = std::make_shared<AccessibilityController>(m_ctx);
    StubAccessibleItem item;
    item.m_role = IAccessible::Role::Button;
    item.m_states[IAccessible::State::Enabled] = true;

    AccessibleObject obj(&item);
    obj.setController(tempController);
    AccessibleItemInterface iface(&obj);

    tempController.reset();

    EXPECT_EQ(iface.parent(), nullptr);
    EXPECT_EQ(iface.childCount(), 0);
    EXPECT_EQ(iface.child(0), nullptr);
    EXPECT_EQ(iface.indexOfChild(nullptr), -1);
    EXPECT_EQ(iface.childAt(0, 0), nullptr);
    EXPECT_EQ(iface.focusChild(), nullptr);
    EXPECT_FALSE(iface.state().invalid);
}

TEST_F(AccessibleItemInterfaceTests, PropertyChanged_TextInsertAndTextRemoveUseRangeText)
{
    initControllerTree();

    StubAccessibleItem panel;
    panel.m_parent = m_controller.get();
    panel.m_role = IAccessible::Role::Panel;
    panel.m_states[IAccessible::State::Enabled] = true;
    m_controller->reg(&panel);

    StubAccessibleItem textItem;
    textItem.m_parent = &panel;
    textItem.m_role = IAccessible::Role::EditableText;
    textItem.m_text = QStringLiteral("stale");
    textItem.m_states[IAccessible::State::Enabled] = true;
    m_controller->reg(&textItem);

    QString removedText;
    QString insertedText;
    m_controller->eventSent().onReceive(m_controller.get(), [&](QAccessibleEvent* ev) {
        if (ev->type() == QAccessible::TextRemoved) {
            removedText = static_cast<QAccessibleTextRemoveEvent*>(ev)->textRemoved();
        } else if (ev->type() == QAccessible::TextInserted) {
            insertedText = static_cast<QAccessibleTextInsertEvent*>(ev)->textInserted();
        }
    });

    IAccessible::TextRange removeRange(1, 5, QStringLiteral("gone"));
    textItem.m_propertyChanged.send(IAccessible::Property::TextRemove, Val::fromQVariant(removeRange.toMap()));
    EXPECT_EQ(removedText, QStringLiteral("gone"));

    IAccessible::TextRange insertRange(0, 4, QStringLiteral("init"));
    textItem.m_propertyChanged.send(IAccessible::Property::TextInsert, Val::fromQVariant(insertRange.toMap()));
    EXPECT_EQ(insertedText, QStringLiteral("init"));

    m_controller->unreg(&textItem);
    m_controller->unreg(&panel);
}

TEST_F(AccessibleItemInterfaceTests, FocusChange_PanelNameAvailableSynchronouslyDuringFocusEvent)
{
    initControllerTree();

    StubAccessibleItem panel;
    panel.m_parent = m_controller.get();
    panel.m_role = IAccessible::Role::Panel;
    panel.m_name = QStringLiteral("Inspector");
    panel.m_states[IAccessible::State::Enabled] = true;
    m_controller->reg(&panel);

    StubAccessibleItem button;
    button.m_parent = &panel;
    button.m_role = IAccessible::Role::Button;
    button.m_name = QStringLiteral("Apply");
    button.m_states[IAccessible::State::Enabled] = true;
    m_controller->reg(&button);

    QString nameDuringFocus;
    m_controller->eventSent().onReceive(m_controller.get(), [&](QAccessibleEvent* ev) {
        if (ev->type() == QAccessible::Focus && ev->accessibleInterface()) {
            nameDuringFocus = ev->accessibleInterface()->text(QAccessible::Name);
        }
    });

    button.m_states[IAccessible::State::Focused] = true;
    button.m_stateChanged.send(IAccessible::State::Focused, true);

    EXPECT_TRUE(nameDuringFocus.contains(QStringLiteral("Inspector")));
    EXPECT_TRUE(nameDuringFocus.contains(QStringLiteral("Apply")));

    m_controller->unreg(&button);
    m_controller->unreg(&panel);
}

TEST(AccessibleWindowInterfaceTests, StateAndTextReflectWindow)
{
    QWindow window;
    window.setTitle(QStringLiteral("Score Editor"));
    AccessibleWindowInterface iface(&window);

    EXPECT_EQ(iface.text(QAccessible::Name), QStringLiteral("Score Editor"));
    EXPECT_TRUE(iface.text(QAccessible::Description).isEmpty());
    EXPECT_TRUE(iface.text(QAccessible::Accelerator).isEmpty());
    EXPECT_EQ(iface.state().active, window.isActive());
    EXPECT_EQ(iface.state().invisible, !window.isVisible());
}

TEST(AccessibleAppRootObjectTests, DestructorRemovesActivationObserver)
{
    {
        AccessibleAppRootObject root;
    }

    QAccessible::setActive(true);
    QAccessible::setActive(false);
    SUCCEED();
}
