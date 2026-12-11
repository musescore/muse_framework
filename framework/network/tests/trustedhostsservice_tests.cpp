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
#include <QIODevice>
#include <QUrl>

#include "async/async.h"
#include "async/processevents.h"

#include "network/internal/trustedhostsservice.h"

#include "mocks/networkconfigurationmock.h"
#include "mocks/networkmanagercreatormock.h"
#include "mocks/networkmanagermock.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace muse::network;

class Network_TrustedHostsServiceTests : public ::testing::Test, public async::Asyncable
{
protected:
    static constexpr const char* SERVER_URL = "https://example.net/trusted_hosts.json";

    void SetUp() override
    {
        m_service = std::make_shared<TrustedHostsService>(modularity::globalCtx());
        m_configuration = std::make_shared<NiceMock<NetworkConfigurationMock> >();
        m_networkManagerCreator = std::make_shared<NiceMock<NetworkManagerCreatorMock> >();
        m_networkManager = std::make_shared<NiceMock<NetworkManagerMock> >();

        m_service->configuration.set(m_configuration);
        m_service->networkManagerCreator.set(m_networkManagerCreator);

        ON_CALL(*m_configuration, trustedHosts())
        .WillByDefault(Return(std::vector<std::string> { "www.example.com", "Example.ORG" }));
        ON_CALL(*m_configuration, trustedHostsUrl()).WillByDefault(Return(std::string()));
        ON_CALL(*m_networkManagerCreator, makeNetworkManager()).WillByDefault(Return(m_networkManager));
    }

    //! An answer of the server to one request of the list, from a deferred call
    static auto serverAnswer(const QByteArray& body, bool ok = true)
    {
        return [body, ok](const QUrl&, IncomingDevicePtr device, const RequestHeaders&) {
            Progress progress;
            async::Async::call(nullptr, [progress, device, body, ok]() mutable {
                device->open(QIODevice::WriteOnly);
                device->write(body);

                ProgressResult res;
                res.ret = ok ? make_ok() : make_ret(Ret::Code::UnknownError);
                res.ret.setData("status", ok ? 200 : 503);
                progress.finish(res);
            });
            return RetVal<Progress>::make_ok(progress);
        };
    }

    //! The server answers the request of the list with `body`, or fails if `ok` is false
    void givenServerAnswers(const QByteArray& body, bool ok = true)
    {
        ON_CALL(*m_configuration, trustedHostsUrl()).WillByDefault(Return(std::string(SERVER_URL)));
        ON_CALL(*m_networkManager, get(_, _, _)).WillByDefault(serverAnswer(body, ok));
    }

    //! Starts a check; the result is there once the messages are processed
    std::shared_ptr<std::optional<bool> > startCheck(const QString& url)
    {
        auto result = std::make_shared<std::optional<bool> >();
        m_service->isTrustedUrl(url.toStdString()).onResolve(this, [result](bool trusted) {
            *result = trusted;
        });
        return result;
    }

    static void processMessages()
    {
        for (int i = 0; i < 10; ++i) {
            async::processMessages();
            QCoreApplication::processEvents();
        }
    }

    bool isTrusted(const QString& url)
    {
        auto result = startCheck(url);
        processMessages();

        EXPECT_TRUE(result->has_value()) << "the check did not resolve";
        return result->value_or(false);
    }

    std::shared_ptr<TrustedHostsService> m_service;
    std::shared_ptr<NetworkConfigurationMock> m_configuration;
    std::shared_ptr<NetworkManagerCreatorMock> m_networkManagerCreator;
    std::shared_ptr<NetworkManagerMock> m_networkManager;
};

// ─── The url itself ──────────────────────────────────────────────────────────

TEST_F(Network_TrustedHostsServiceTests, TrustedHost_IsTrusted)
{
    EXPECT_TRUE(isTrusted("https://www.example.com/api/file?id=1"));
    EXPECT_TRUE(isTrusted("https://example.org/file.gp"));
    EXPECT_TRUE(isTrusted("https://WWW.Example.COM/file"));
    EXPECT_TRUE(isTrusted("https://www.example.com:443/file"));
}

TEST_F(Network_TrustedHostsServiceTests, NotHttps_IsNotTrusted)
{
    EXPECT_FALSE(isTrusted("http://www.example.com/file"));
    EXPECT_FALSE(isTrusted("ftp://www.example.com/file"));
    EXPECT_FALSE(isTrusted("file:///www.example.com/file"));
}

TEST_F(Network_TrustedHostsServiceTests, OtherHost_IsNotTrusted)
{
    //! NOTE Only exact hosts: no subdomains, no lookalikes
    EXPECT_FALSE(isTrusted("https://example.com/file"));
    EXPECT_FALSE(isTrusted("https://www.example.org/file"));
    EXPECT_FALSE(isTrusted("https://evil.www.example.com/file"));
    EXPECT_FALSE(isTrusted("https://www.example.com.evil.com/file"));
    EXPECT_FALSE(isTrusted("https://evil.com/www.example.com"));
    EXPECT_FALSE(isTrusted("https://evil.com/?u=https://www.example.com"));
}

TEST_F(Network_TrustedHostsServiceTests, UserInfoOrPort_IsNotTrusted)
{
    EXPECT_FALSE(isTrusted("https://www.example.com@evil.com/file"));
    EXPECT_FALSE(isTrusted("https://user:pass@www.example.com/file"));
    EXPECT_FALSE(isTrusted("https://www.example.com:8443/file"));
}

TEST_F(Network_TrustedHostsServiceTests, InvalidUrl_IsNotTrusted)
{
    EXPECT_FALSE(isTrusted(""));
    EXPECT_FALSE(isTrusted("not a url"));
    EXPECT_FALSE(isTrusted("https://"));
}

// ─── The list from the server ────────────────────────────────────────────────

TEST_F(Network_TrustedHostsServiceTests, ServerList_ReplacesTheLocalOne)
{
    //! [GIVEN] The server lists other hosts...
    givenServerAnswers(R"({"hosts": ["new.example.com"]})");

    //! [THEN] Only the server's hosts are trusted
    EXPECT_TRUE(isTrusted("https://new.example.com/file"));
    EXPECT_FALSE(isTrusted("https://www.example.com/file"));
}

TEST_F(Network_TrustedHostsServiceTests, ServerList_IsDownloadedOnce)
{
    //! [GIVEN] The server gives a valid list...
    givenServerAnswers(R"({"hosts": ["www.example.com"]})");

    //! [THEN] It is downloaded on the first check only
    EXPECT_CALL(*m_networkManager, get(QUrl(SERVER_URL), _, _)).Times(1);

    //! [WHEN] Checking twice...
    EXPECT_TRUE(isTrusted("https://www.example.com/a"));
    EXPECT_TRUE(isTrusted("https://www.example.com/b"));
}

TEST_F(Network_TrustedHostsServiceTests, ServerList_IsNotRequestedForAnUntrustableUrl)
{
    //! [GIVEN] A url that can't be trusted whatever the list...
    givenServerAnswers(R"({"hosts": ["www.example.com"]})");

    //! [THEN] Nothing is downloaded
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(0);

    EXPECT_FALSE(isTrusted("http://www.example.com/file"));
}

TEST_F(Network_TrustedHostsServiceTests, ServerEmptyList_TrustsNothing)
{
    //! [GIVEN] The server turns trusting off...
    givenServerAnswers(R"({"hosts": []})");

    EXPECT_FALSE(isTrusted("https://www.example.com/file"));
}

TEST_F(Network_TrustedHostsServiceTests, ServerUnavailable_UsesTheLocalListAndAsksAgainNextTime)
{
    //! [GIVEN] The server can't be reached...
    givenServerAnswers(QByteArray(), false);

    //! [THEN] The local list is used, and the server is asked again on the next check
    EXPECT_CALL(*m_networkManager, get(QUrl(SERVER_URL), _, _)).Times(2);

    EXPECT_TRUE(isTrusted("https://www.example.com/a"));
    EXPECT_TRUE(isTrusted("https://www.example.com/b"));
}

TEST_F(Network_TrustedHostsServiceTests, ServerList_UnicodeAndAceFormsOfAHostMatch)
{
    //! [GIVEN] The server lists a host in Unicode or in ACE form...
    for (const char* body : {
        R"({"hosts": ["bücher.example"]})",
        R"({"hosts": ["xn--bcher-kva.example"]})" }) {
        SetUp();
        givenServerAnswers(body);

        //! [THEN] Both forms of the url host are trusted
        EXPECT_TRUE(isTrusted("https://bücher.example/file")) << body;
        EXPECT_TRUE(isTrusted("https://xn--bcher-kva.example/file")) << body;
    }
}

TEST_F(Network_TrustedHostsServiceTests, ServerInvalidListAfterAValidOne_KeepsTheValidOne)
{
    //! [GIVEN] Two checks ask for the list at once: the first answer is valid, the second one is not...
    ON_CALL(*m_configuration, trustedHostsUrl()).WillByDefault(Return(std::string(SERVER_URL)));
    EXPECT_CALL(*m_networkManager, get(QUrl(SERVER_URL), _, _))
    .WillOnce(serverAnswer(R"({"hosts": ["new.example.com"]})"))
    .WillOnce(serverAnswer("<html>Access Denied</html>"));

    auto first = startCheck("https://new.example.com/a");
    auto second = startCheck("https://new.example.com/b");
    processMessages();

    //! [THEN] Both use the valid list, and it stays for the next checks without downloading again
    EXPECT_EQ(first->value_or(false), true);
    EXPECT_EQ(second->value_or(false), true);
    EXPECT_TRUE(isTrusted("https://new.example.com/c"));
    EXPECT_FALSE(isTrusted("https://www.example.com/file"));
}

TEST_F(Network_TrustedHostsServiceTests, ServerInvalidList_UsesTheLocalList)
{
    //! [GIVEN] The server answers with something that is not a valid list...
    for (const char* body : {
        "<html>Access Denied</html>",
        R"(["new.example.com"])",
        R"({"hosts": "new.example.com"})",
        R"({"hosts": ["new.example.com", 42]})",
        R"({"hosts": ["https://new.example.com"]})",
        R"({"hosts": ["new.example.com/path"]})",
        R"({"hosts": ["new.example.com:8443"]})",
        R"({"hosts": ["user@new.example.com"]})",
        R"({"hosts": ["localhost"]})",
        R"({"hosts": [""]})" }) {
        SetUp();
        givenServerAnswers(body);

        //! [THEN] The whole list is rejected, and the local one is used
        EXPECT_TRUE(isTrusted("https://www.example.com/file")) << body;
        EXPECT_FALSE(isTrusted("https://new.example.com/file")) << body;
    }
}
