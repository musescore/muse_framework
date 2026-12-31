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
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>

#include "async/processevents.h"
#include "modularity/ioc.h"

#include "interactive/internal/interactive.h"

#include "mocks/interactiveuriregistermock.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace muse::interactive;

namespace muse::interactive {
class Interactive_InteractiveTests : public ::testing::Test, public async::Asyncable
{
protected:
    void SetUp() override
    {
        m_uriRegister = std::make_shared<NiceMock<InteractiveUriRegisterMock> >();
        modularity::globalIoc()->unregister<IInteractiveUriRegister>("utests");
        modularity::globalIoc()->registerExport<IInteractiveUriRegister>("utests", m_uriRegister);

        m_interactive = std::make_shared<Interactive>(modularity::globalCtx());
        m_provider = std::static_pointer_cast<Interactive>(m_interactive);
    }

    void TearDown() override
    {
        m_provider.reset();
        m_interactive.reset();
        modularity::globalIoc()->unregister<IInteractiveUriRegister>("utests");
        m_uriRegister.reset();
    }

    //! Nothing is registered, so nothing can be opened
    void givenNothingIsRegistered()
    {
        ON_CALL(*m_uriRegister, meta(_)).WillByDefault(Return(ContainerMeta()));
    }

    static void drainDeferredCalls()
    {
        for (int i = 0; i < 10; ++i) {
            async::processMessages();
        }
    }

    std::shared_ptr<InteractiveUriRegisterMock> m_uriRegister;
    std::shared_ptr<IInteractive> m_interactive;
    std::shared_ptr<Interactive> m_provider;
};

TEST_F(Interactive_InteractiveTests, Question_CannotBeOpened_IsAnsweredWithCancel)
{
    //! [GIVEN] The question cannot be opened (its dialog is not registered)
    givenNothingIsRegistered();

    //! [WHEN] Asking...
    bool resolved = false;
    bool rejected = false;
    IInteractive::Result result;

    m_interactive->question("Title", "Text", { IInteractive::Button::Yes, IInteractive::Button::No })
    .onResolve(this, [&resolved, &result](const IInteractive::Result& res) {
        resolved = true;
        result = res;
    })
    .onReject(this, [&rejected](int, const std::string&) {
        rejected = true;
    });

    drainDeferredCalls();

    //! [THEN] ...the answer is Cancel, and the failure is reported, the caller does not wait forever
    EXPECT_TRUE(resolved);
    EXPECT_EQ(result.standardButton(), IInteractive::Button::Cancel);
    EXPECT_TRUE(rejected);
}

TEST_F(Interactive_InteractiveTests, Open_CannotBeOpened_ReportsTheFailure)
{
    //! [GIVEN] The dialog cannot be opened (it is not registered)
    givenNothingIsRegistered();

    //! [WHEN] Opening it...
    bool resolved = false;
    bool rejected = false;

    m_interactive->open(UriQuery("test://a"))
    .onResolve(this, [&resolved](const Val&) {
        resolved = true;
    })
    .onReject(this, [&rejected](int, const std::string&) {
        rejected = true;
    });

    drainDeferredCalls();

    //! [THEN] ...the failure is reported, the caller does not wait forever
    EXPECT_FALSE(resolved);
    EXPECT_TRUE(rejected);
}

TEST_F(Interactive_InteractiveTests, OpenPrimaryPage_AfterMainWindowGotFocus_KeepsOpenDialog)
{
    //! [GIVEN] Each open request opens the container described below, in its own window
    struct Next {
        ContainerMeta::Type type = ContainerMeta::Undefined;
        QString objectId;
        QObject* window = nullptr;
    } next;

    ON_CALL(*m_uriRegister, meta(_)).WillByDefault([](const Uri& uri) {
        return ContainerMeta(uri == Uri("test://dialog") ? ContainerMeta::QmlDialog : ContainerMeta::PrimaryPage);
    });

    m_provider->openRequested().onReceive(this, [this, &next](QmlLaunchData* data) {
        data->setValue("ret", QVariantMap { { "errcode", static_cast<int>(Ret::Code::Ok) } });
        data->setValue("objectId", next.objectId);
        m_provider->onOpen(QVariant::fromValue(next.type), next.objectId, next.window);
    });

    auto open = [this, &next](ContainerMeta::Type type, const QString& objectId, QObject* window, const UriQuery& uri) {
        next = { type, objectId, window };
        return m_interactive->open(uri);
    };

    QWindow mainWindow;
    QWindow dialogWindow;

    //! [GIVEN] A primary page in the main window, and a non-modal dialog on top of it (like a plugin window)
    open(ContainerMeta::PrimaryPage, "home", &mainWindow, UriQuery("test://home"));

    bool dialogResolved = false;
    open(ContainerMeta::QmlDialog, "dialog", &dialogWindow, UriQuery("test://dialog"))
    .onResolve(this, [&dialogResolved](const Val&) {
        dialogResolved = true;
    });

    //! [GIVEN] The main window gets the focus while the dialog stays open
    emit qGuiApp->focusWindowChanged(&mainWindow);

    //! [WHEN] Another primary page is opened (for example, the dialog opens a score)
    open(ContainerMeta::PrimaryPage, "notation", &mainWindow, UriQuery("test://notation"));
    drainDeferredCalls();

    //! [THEN] The dialog is still open
    EXPECT_TRUE(m_interactive->isOpened(UriQuery("test://dialog")).val);

    //! [THEN] The replaced primary page is no longer open
    EXPECT_FALSE(m_interactive->isOpened(UriQuery("test://home")).val);

    //! [WHEN] The dialog is closed
    m_provider->onClose("dialog", QVariantMap { { "errcode", static_cast<int>(Ret::Code::Ok) } });
    drainDeferredCalls();

    //! [THEN] Its promise is resolved, and the current page is the new primary page
    EXPECT_TRUE(dialogResolved);
    EXPECT_EQ(m_interactive->currentUri().val, Uri("test://notation"));
}

#ifdef MUSE_MODULE_INTERACTIVE_SYNC_SUPPORTED
namespace {
const QString DIALOG_ID = "dialog";

//! NOTE Calls openSync in a frame of its own: once it returns, the frame is
//! gone, and the stack below the caller is reused by the next calls.
//! openSync is deprecated, but consumers still call it, so it is still tested
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
RetVal<Val> openSyncInOwnFrame(IInteractive* interactive, const UriQuery& q)
{
    return interactive->openSync(q);
}

QT_WARNING_POP

//! NOTE Overwrites the stack that openSyncInOwnFrame has just released, so a write
//! into that dead frame meets garbage instead of the old values (without ASan)
void scribbleOverReleasedStack()
{
    volatile char garbage[16 * 1024];
    for (size_t i = 0; i < sizeof(garbage); ++i) {
        garbage[i] = static_cast<char>(0xA5);
    }
}

//! NOTE QCoreApplication::exit() also leaves the nested event loops, and keeps any
//! later QEventLoop::exec() from running until the application loop runs again
void restoreEventLoops()
{
    QTimer::singleShot(0, qApp, []() { QCoreApplication::exit(0); });
    QCoreApplication::exec();
}
}

TEST_F(Interactive_InteractiveTests, OpenSync_AppQuitsWhileDialogIsOpen_LateCloseDoesNotTouchReturnedFrame)
{
    //! [GIVEN] A dialog that opens and stays open
    ON_CALL(*m_uriRegister, meta(_)).WillByDefault(Return(ContainerMeta(ContainerMeta::QmlDialog)));

    m_provider->openRequested().onReceive(this, [this](QmlLaunchData* data) {
        data->setValue("ret", QVariantMap { { "errcode", static_cast<int>(Ret::Code::Ok) } });
        data->setValue("objectId", DIALOG_ID);
        m_provider->onOpen(QVariant::fromValue(ContainerMeta::QmlDialog), DIALOG_ID, qApp);
    });

    //! [GIVEN] The application quits while the dialog is open, which leaves every event loop
    QTimer::singleShot(0, qApp, []() { QCoreApplication::exit(0); });

    //! [WHEN] Opening the dialog synchronously
    RetVal<Val> rv = openSyncInOwnFrame(m_interactive.get(), UriQuery("test://dialog"));
    restoreEventLoops();

    //! [THEN] openSync returns without a result
    EXPECT_FALSE(rv.ret);

    //! [WHEN] The dialog is closed later, at teardown, and the promise is rejected
    scribbleOverReleasedStack();
    m_provider->onClose(DIALOG_ID, QVariantMap { { "errcode", static_cast<int>(Ret::Code::Cancel) } });
    drainDeferredCalls();

    //! [THEN] Nothing is written into the frame of openSync, which has returned (ASan: stack-use-after-return)
}

TEST_F(Interactive_InteractiveTests, OpenSync_PrimaryPage_LateResolveDoesNotTouchReturnedFrame)
{
    //! [GIVEN] A primary page, which openSync doesn't wait for
    ON_CALL(*m_uriRegister, meta(_)).WillByDefault(Return(ContainerMeta(ContainerMeta::PrimaryPage)));

    m_provider->openRequested().onReceive(this, [this](QmlLaunchData* data) {
        data->setValue("ret", QVariantMap { { "errcode", static_cast<int>(Ret::Code::Ok) } });
        data->setValue("objectId", DIALOG_ID);
        m_provider->onOpen(QVariant::fromValue(ContainerMeta::PrimaryPage), DIALOG_ID, qApp);
    });

    //! [WHEN] Opening it synchronously
    RetVal<Val> rv = openSyncInOwnFrame(m_interactive.get(), UriQuery("test://page"));

    //! [THEN] openSync returns at once, without a result
    EXPECT_FALSE(rv.ret);

    //! [WHEN] The page resolves its promise later, from the event loop
    scribbleOverReleasedStack();
    drainDeferredCalls();

    //! [THEN] Nothing is written into the frame of openSync, which has returned (ASan: stack-use-after-return)
}
#endif // MUSE_MODULE_INTERACTIVE_SYNC_SUPPORTED
}
