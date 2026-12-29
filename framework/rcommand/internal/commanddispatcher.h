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
#pragma once

#include "../icommanddispatcher.h"

#include "global/modularity/ioc.h"
#include "../icommandsregister.h"
#include "../icommandsstate.h"

namespace muse::rcommand {
class CommandDispatcher : public ICommandDispatcher, public Contextable
{
    GlobalInject<ICommandsRegister> commandsRegister;
    ContextInject<ICommandsState> commandsState = { this };

public:
    CommandDispatcher(const modularity::ContextPtr& context)
        : Contextable(context) {}
    ~CommandDispatcher() override;

    async::Promise<Response> dispatch(const Request& request, bool maybeRedirect = true) override;
    void onRequest(Commandable* client, const Command& command, const CallBack& callback) override;
    void onRequest(Commandable* client, const Command& command, const AsyncCallBack& callback) override;
    void unreg(Commandable* client) override;

    async::Channel<const Command& /*alias*/, const Command& /*actual*/, bool* /*allow dispatch*/> preDispatch() const override;
    async::Channel<const Command& /*alias*/, const Command& /*actual*/> postDispatch() const override;
    async::Channel<const Command& /*actual*/> notRegistered() const override;

    // for utests
    Response dispatch(const Command& command, const Params& params = {});
    Response dispatch(const CommandQuery& query);

private:

    struct Client
    {
        Commandable* client = nullptr;
        CallBack callback = nullptr;
        AsyncCallBack asyncCallback = nullptr;

        Client(Commandable* client, CallBack callback)
            : client(client), callback(callback) {}

        Client(Commandable* client, AsyncCallBack asyncCallback)
            : client(client), asyncCallback(asyncCallback) {}
    };

    void reg(Commandable* client, const Command& command, std::shared_ptr<Client> c);

    std::map<Command, std::shared_ptr<Client> > m_clients;
    async::Channel<const Command& /*alias*/, const Command& /*actual*/, bool* /*allow dispatch*/> m_preDispatch;
    async::Channel<const Command& /*alias*/, const Command& /*actual*/> m_postDispatch;
    async::Channel<const Command& /*actual*/> m_notRegistered;
};
}
