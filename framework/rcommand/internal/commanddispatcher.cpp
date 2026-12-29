/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore/Audacity CLA applies
 *
 * Copyright (C) 2026 MuseScore/Audacity and others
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
#include "commanddispatcher.h"

#include "async/promise.h"

#include "../commandable.h"
#include "../commandtypes.h"

#include "muse_framework_config.h"
#if MUSE_MODULE_RCOMMAND_HANDLER_AUTOUNBLOCK
#include "async/unblock.h"
#endif

#include "log.h"

using namespace muse;
using namespace muse::rcommand;

CommandDispatcher::~CommandDispatcher()
{
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
        Commandable* client = it->second->client;
        if (client) {
            client->setDispatcher(nullptr);
        }
    }

    m_clients.clear();
}

async::Promise<Response> CommandDispatcher::dispatch(const Request& request, bool maybeRedirect)
{
    if (maybeRedirect) {
        auto redirect = commandsRegister()->commandInfo(request.command).redirect;
        if (redirect) {
            Request redirectRequest = request;
            redirectRequest.command = redirect->first;
            redirectRequest.params = redirect->second;
            redirectRequest.alias = request.command;
            return dispatch(redirectRequest, false);
        }
    }

    if (request.command == NONE_COMMAND) {
        return async::make_promise<Response>([request](auto resolve) {
            return resolve(make_response(request, make_ret(Ret::Code::Ok)));
        });
    }

    auto it = m_clients.find(request.command);
    if (it == m_clients.end()) {
        LOGW() << "command not registered: " << request.command;
        m_notRegistered.send(request.command);
        return async::make_promise<Response>([request](auto resolve) {
            return resolve(make_response(request, make_ret(Ret::Code::UnknownError)));
        });
    }

    LOGI() << "try call command: " << request.command << ", params: " << request.params;

    std::weak_ptr<Client> weakClient = it->second;

    return async::make_promise<Response>([this, request, weakClient](auto resolve) {
        if (weakClient.expired()) {
            return resolve(make_response(request, make_ret(Ret::Code::Cancel)));
        }

        auto client = weakClient.lock();

        if (client->asyncCallback) {
            bool allowDispatch = true;
            m_preDispatch.send(request.alias, request.command, &allowDispatch);
            if (!allowDispatch) {
                return resolve(make_response(request, make_ret(Ret::Code::Cancel)));
            }

            auto state = commandsState()->commandState(request.command);
            if (!state.ret) {
                return resolve(make_response(request, state.ret));
            }

#if MUSE_MODULE_RCOMMAND_HANDLER_AUTOUNBLOCK
            async::Unblock::call(nullptr, [this, request, weakClient, resolve]() {
                if (weakClient.expired()) {
                    (void)resolve(make_response(request, make_ret(Ret::Code::Cancel)));
                    return;
                }

                auto client = weakClient.lock();
                client->asyncCallback(request, [this, request, resolve](const Response& response) {
                    (void)resolve(response);
                    m_postDispatch.send(request.alias, request.command);
                });
            });
#else

            client->asyncCallback(request, [this, request, resolve](const Response& response) {
                (void)resolve(response);
                m_postDispatch.send(request.alias, request.command);
            });
#endif

            return async::Promise<Response>::dummy_result();
        }

        if (client->callback) {
            bool allowDispatch = true;
            m_preDispatch.send(request.alias, request.command, &allowDispatch);
            if (!allowDispatch) {
                return resolve(make_response(request, make_ret(Ret::Code::Cancel)));
            }

            auto state = commandsState()->commandState(request.command);
            if (!state.ret) {
                return resolve(make_response(request, state.ret));
            }

            Response responce;
#if MUSE_MODULE_RCOMMAND_HANDLER_AUTOUNBLOCK
            async::Unblock::call(nullptr, [this, request, weakClient, resolve]() {
                if (weakClient.expired()) {
                    (void)resolve(make_response(request, make_ret(Ret::Code::Cancel)));
                    return;
                }
                auto client = weakClient.lock();
                auto res = client->callback(request);
                (void)resolve(res);
                m_postDispatch.send(request.alias, request.command);
            });
            return async::Promise<Response>::dummy_result();
#else
            auto res = resolve(client->callback(request));
            m_postDispatch.send(request.alias, request.command);
            return res;
#endif
        }

        UNREACHABLE;
        return resolve(make_response(request, make_ret(Ret::Code::UnknownError)));
    });
}

Response CommandDispatcher::dispatch(const Command& command, const Params& params)
{
    Request request = make_request(command, params);

    auto it = m_clients.find(command);
    if (it == m_clients.end()) {
        LOGW() << "command not registered: " << command;
        m_notRegistered.send(command);
        return make_response(request, make_ret(Ret::Code::UnknownError));
    }

    LOGI() << "try call command: " << command << " with params: " << params;

    CallBack callback = it->second->callback;

    IF_ASSERT_FAILED(callback) {
        return make_response(request, make_ret(Ret::Code::NotSupported));
    }

    return callback(request);
}

Response CommandDispatcher::dispatch(const CommandQuery& query)
{
    return dispatch(query.uri(), query.params());
}

void CommandDispatcher::onRequest(Commandable* client, const Command& command, const CallBack& callback)
{
    reg(client, command, std::make_shared<Client>(client, callback));
}

void CommandDispatcher::onRequest(Commandable* client, const Command& command, const AsyncCallBack& callback)
{
    reg(client, command, std::make_shared<Client>(client, callback));
}

void CommandDispatcher::reg(Commandable* client, const Command& command, std::shared_ptr<Client> c)
{
    if (m_clients.find(command) != m_clients.end()) {
        LOGW() << "command already registered: " << command;
        return;
    }

    m_clients[command] = c;
    client->setDispatcher(this);
}

void CommandDispatcher::unreg(Commandable* client)
{
    if (!client || !client->isDispatcher(this)) {
        return;
    }

    for (auto it = m_clients.begin(); it != m_clients.end();) {
        if (it->second->client == client) {
            it = m_clients.erase(it);
            continue;
        }
        ++it;
    }

    client->setDispatcher(nullptr);
}

async::Channel<const Command& /*alias*/, const Command& /*actual*/, bool*> CommandDispatcher::preDispatch() const
{
    return m_preDispatch;
}

async::Channel<const Command& /*alias*/, const Command& /*actual*/> CommandDispatcher::postDispatch() const
{
    return m_postDispatch;
}

async::Channel<const Command& /*actual*/> CommandDispatcher::notRegistered() const
{
    return m_notRegistered;
}
