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

#include <QCoreApplication>
#include <QKeyEvent>
#include <QQmlContext>
#include <QQmlEngine>

#include "modularity/ioc.h"

#include "ui/qml/Muse/Ui/initialletternavigation.h"
#include "ui/qml/Muse/Ui/navigationpanel.h"
#include "ui/qml/Muse/Ui/navigationsection.h"

#include "mocks/navigationmocks.h"

using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using namespace muse::ui;

namespace {
class InitialLetterNavigationTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_ctx = std::make_shared<muse::modularity::Context>(98);
        m_navMock = std::make_shared<NiceMock<NavigationControllerMock> >();
        muse::modularity::ioc(m_ctx)->registerExport<INavigationController>("utest", m_navMock);

        m_engine = std::make_unique<QQmlEngine>();
        m_qmlIoc = std::make_unique<muse::QmlIoCContext>(m_engine.get());
        m_qmlIoc->ctx = m_ctx;
        m_engine->rootContext()->setContextProperty("ioc_context", QVariant::fromValue(m_qmlIoc.get()));

        m_iln = std::make_unique<InitialLetterNavigation>();
        QQmlEngine::setContextForObject(m_iln.get(), m_engine->rootContext());
    }

    void TearDown() override
    {
        m_iln.reset();
        m_qmlIoc.release();
        m_engine.reset();
        muse::modularity::removeIoC(m_ctx);
    }

    void attachContext(QObject* obj)
    {
        QQmlEngine::setContextForObject(obj, m_engine->rootContext());
    }

    muse::modularity::ContextPtr m_ctx;
    std::shared_ptr<NavigationControllerMock> m_navMock;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<muse::QmlIoCContext> m_qmlIoc;
    std::unique_ptr<InitialLetterNavigation> m_iln;
};
}

TEST_F(InitialLetterNavigationTests, IgnoresKeysWhenPanelInactiveOrNull)
{
    m_iln->setStringList({ QStringLiteral("Alpha"), QStringLiteral("Beta") });

    QKeyEvent ev(QEvent::ShortcutOverride, Qt::Key_B, Qt::NoModifier, QStringLiteral("b"));
    EXPECT_CALL(*m_navMock, requestActivateByIndex(::testing::_, ::testing::_, ::testing::_)).Times(0);

    QCoreApplication::sendEvent(m_iln.get(), &ev);
    EXPECT_FALSE(ev.isAccepted());

    NavigationSection section;
    NavigationPanel panel;
    attachContext(&section);
    attachContext(&panel);
    panel.setSection(&section);
    m_iln->setPanel(&panel);

    QCoreApplication::sendEvent(m_iln.get(), &ev);
    EXPECT_FALSE(ev.isAccepted());
}

TEST_F(InitialLetterNavigationTests, HandlesNegativeOrOutOfBoundsActiveRowWithoutCrash)
{
    NavigationSection section;
    attachContext(&section);
    section.setName(QStringLiteral("Sec"));
    section.setActive(true);

    NavigationPanel panel;
    attachContext(&panel);
    panel.setName(QStringLiteral("Pan"));
    panel.setSection(&section);
    panel.setActive(true);

    m_iln->setPanel(&panel);
    m_iln->setStringList({ QStringLiteral("Alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma") });

    NiceMock<NavigationControlMock> control;
    INavigation::Index negIdx;
    negIdx.row = -1;
    ON_CALL(control, panel()).WillByDefault(Return(&panel));
    ON_CALL(control, index()).WillByDefault(ReturnRef(negIdx));
    ON_CALL(*m_navMock, activeControl()).WillByDefault(Return(&control));
    ON_CALL(*m_navMock, requestActivateByIndex(::testing::_, ::testing::_, ::testing::_)).WillByDefault(Return(true));

    int requestedIndex = -1;
    QObject::connect(m_iln.get(), &InitialLetterNavigation::requestVisible, [&](int idx) {
        requestedIndex = idx;
    });

    QKeyEvent ev(QEvent::ShortcutOverride, Qt::Key_B, Qt::NoModifier, QStringLiteral("b"));
    QCoreApplication::sendEvent(m_iln.get(), &ev);
    EXPECT_EQ(requestedIndex, 1);

    INavigation::Index oobIdx;
    oobIdx.row = 99;
    ON_CALL(control, index()).WillByDefault(ReturnRef(oobIdx));
    requestedIndex = -1;

    QKeyEvent clearEv(QEvent::ShortcutOverride, Qt::Key_Tab, Qt::NoModifier);
    QCoreApplication::sendEvent(m_iln.get(), &clearEv);

    QKeyEvent ev2(QEvent::ShortcutOverride, Qt::Key_G, Qt::NoModifier, QStringLiteral("g"));
    QCoreApplication::sendEvent(m_iln.get(), &ev2);
    EXPECT_EQ(requestedIndex, 2);
}

TEST_F(InitialLetterNavigationTests, CyclesAndFiltersWhenPanelActive)
{
    NavigationSection section;
    attachContext(&section);
    section.setName(QStringLiteral("Sec"));
    section.setActive(true);

    NavigationPanel panel;
    attachContext(&panel);
    panel.setName(QStringLiteral("Pan"));
    panel.setSection(&section);
    panel.setActive(true);

    m_iln->setPanel(&panel);
    m_iln->setStringList({ QStringLiteral("Cello"), QStringLiteral("Clarinet"), QStringLiteral("Flute") });

    NiceMock<NavigationControlMock> control;
    INavigation::Index idx;
    idx.row = 0;
    ON_CALL(control, panel()).WillByDefault(Return(&panel));
    ON_CALL(control, index()).WillByDefault(ReturnRef(idx));
    ON_CALL(*m_navMock, activeControl()).WillByDefault(Return(&control));
    ON_CALL(*m_navMock, requestActivateByIndex(::testing::_, ::testing::_, ::testing::_)).WillByDefault(Return(true));

    int requestedIndex = -1;
    QObject::connect(m_iln.get(), &InitialLetterNavigation::requestVisible, [&](int i) {
        requestedIndex = i;
    });

    QKeyEvent ev(QEvent::ShortcutOverride, Qt::Key_C, Qt::NoModifier, QStringLiteral("c"));
    QCoreApplication::sendEvent(m_iln.get(), &ev);
    EXPECT_EQ(requestedIndex, 1);
}
