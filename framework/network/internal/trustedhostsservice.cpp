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
#include "trustedhostsservice.h"

#include <algorithm>

#include <QBuffer>
#include <QUrl>

#include "global/serialization/json.h"
#include "global/types/bytearray.h"
#include "global/types/string.h"

#include "log.h"

using namespace muse;
using namespace muse::network;
using muse::async::Promise;

//! NOTE A bare host name in the ACE form (xn--...), so that its Unicode and ACE forms match; empty if it isn't one.
//! setHost in strict mode rejects a scheme, path, port or user info, and a single label (e.g. localhost) is not a host of a website
static std::string toAceHostName(const std::string& host)
{
    const QString name = String::fromStdString(host).trimmed().toLower().toQString();

    QUrl url;
    url.setHost(name, QUrl::StrictMode);
    if (!url.isValid()) {
        return std::string();
    }

    const QString ace = url.host(QUrl::FullyEncoded).toLower();
    if (QString::fromLatin1(QUrl::toAce(name)) != ace || !ace.contains(u'.')) {
        return std::string();
    }

    return ace.toStdString();
}

static std::optional<std::vector<std::string> > parseHosts(const ByteArray& json)
{
    std::string error;
    const JsonDocument doc = JsonDocument::fromJson(json, &error);
    if (!error.empty()) {
        LOGW() << "failed to parse trusted hosts: " << error;
        return std::nullopt;
    }

    if (!doc.isObject()) {
        return std::nullopt;
    }

    const JsonValue hostsValue = doc.rootObject().value("hosts");
    if (!hostsValue.isArray()) {
        return std::nullopt;
    }

    //! NOTE An empty list is valid: it lets the server turn off trusting any host
    const JsonArray hostsArray = hostsValue.toArray();
    std::vector<std::string> hosts;
    hosts.reserve(hostsArray.size());
    for (size_t i = 0; i < hostsArray.size(); ++i) {
        const JsonValue value = hostsArray.at(i);
        if (!value.isString()) {
            return std::nullopt;
        }

        const std::string host = toAceHostName(value.toStdString());
        if (host.empty()) {
            return std::nullopt;
        }

        hosts.push_back(host);
    }

    return hosts;
}

static bool isTrustableUrl(const QUrl& url)
{
    return url.isValid()
           && url.scheme() == "https"
           && url.userInfo().isEmpty()
           && (url.port() == -1 || url.port() == 443)
           && !url.host().isEmpty();
}

Promise<bool> TrustedHostsService::isTrustedUrl(const std::string& urlStr)
{
    return async::make_promise<bool>([this, urlStr](auto resolve) {
        const QUrl url(QString::fromStdString(urlStr), QUrl::StrictMode);
        if (!isTrustableUrl(url)) {
            return resolve(false);
        }

        const std::string host = String::fromQString(url.host(QUrl::FullyEncoded)).toLower().toStdString();

        trustedHosts().onResolve(this, [host, resolve](const std::vector<std::string>& hosts) {
            (void)resolve(std::find(hosts.cbegin(), hosts.cend(), host) != hosts.cend());
        });

        return Promise<bool>::dummy_result();
    });
}

Promise<std::vector<std::string> > TrustedHostsService::trustedHosts()
{
    return async::make_promise<std::vector<std::string> >([this](auto resolve) {
        if (m_serverHosts) {
            return resolve(m_serverHosts.value());
        }

        std::vector<std::string> localHosts;
        for (const std::string& host : configuration()->trustedHosts()) {
            const std::string aceHost = toAceHostName(host);
            if (aceHost.empty()) {
                LOGW() << "invalid local trusted host is skipped: " << host;
                continue;
            }

            localHosts.push_back(aceHost);
        }

        const std::string serverUrl = configuration()->trustedHostsUrl();
        if (serverUrl.empty()) {
            return resolve(localHosts);
        }

        if (!m_networkManager) {
            m_networkManager = networkManagerCreator()->makeNetworkManager();
        }

        RequestHeaders headers = configuration()->defaultHeaders();
        headers.rawHeaders["Accept"] = "application/json";

        auto data = std::make_shared<QBuffer>();
        RetVal<Progress> progress = m_networkManager->get(QUrl(QString::fromStdString(serverUrl)), data, headers);
        if (!progress.ret) {
            LOGW() << "failed to request trusted hosts, the local ones are used: " << progress.ret.toString();
            return resolve(localHosts);
        }

        progress.val.finished().onReceive(this, [this, data, localHosts, resolve](const ProgressResult& res) {
            //! NOTE Another check may have got a valid list from the server meanwhile: it's kept and preferred
            auto resolveFallback = [this, localHosts, resolve]() {
                (void)resolve(m_serverHosts ? m_serverHosts.value() : localHosts);
            };

            const int status = res.ret.data<int>("status", -1);
            if (!res.ret || status != 200) {
                LOGW() << "failed to download trusted hosts, status: " << status;
                resolveFallback();
                return;
            }

            const std::optional<std::vector<std::string> > serverHosts = parseHosts(ByteArray::fromQByteArrayNoCopy(data->data()));
            if (!serverHosts) {
                LOGW() << "invalid trusted hosts from the server";
                resolveFallback();
                return;
            }

            //! NOTE A list accepted by another check meanwhile is kept, so all checks of the session use the same list
            if (!m_serverHosts) {
                m_serverHosts = serverHosts;
            }

            (void)resolve(m_serverHosts.value());
        });

        return Promise<std::vector<std::string> >::dummy_result();
    });
}
