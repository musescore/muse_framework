/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore/Audacity CLA applies
 *
 * Copyright (C) MuseScore/Audacity and others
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

#include <memory>

#include "modularity/imoduleinterface.h"

#include "global/async/promise.h"
#include "global/async/channel.h"
#include "global/types/ret.h"
#include "global/types/retval.h"
#include "commandtypes.h"
#include "typedcommand.h"

#include "muse_framework_config.h"

namespace muse::rcommand {
class Commandable;
class ICommandDispatcher : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(ICommandDispatcher)
public:
    virtual ~ICommandDispatcher() = default;

    using OnResponse = std::function<void (const Response& response)>;

    using CallBack = std::function<Response (const Request& request)>;
    using AsyncCallBack = std::function<void (const Request& request, OnResponse onResponse)>;

    using CallBackRet = std::function<Ret ()>;
    using CallBackParamsRet = std::function<Ret (const Params& params)>;
    using CallBackParamsPromiseRet = std::function<async::Promise<Ret>(const Params& params)>;

    virtual async::Promise<Response> dispatch(const Request& request, bool maybeRedirect = true) = 0;
    virtual void onRequest(Commandable* client, const Command& command, RequestType type, const AsyncCallBack& callback) = 0;
    virtual void unreg(Commandable* client) = 0;

    virtual async::Channel<const Command& /*alias*/, const Command& /*actual*/, bool* /*allow dispatch*/> preDispatch() const = 0;
    virtual async::Channel<const Command& /*alias*/, const Command& /*actual*/> postDispatch() const = 0;
    virtual async::Channel<const Command& /*actual*/> notRegistered() const = 0;

    // Helpers for convenience
    async::Promise<Response> dispatch(const Command& command, RequestType type = RequestType::API)
    {
        return dispatch(make_request(command, {}, type));
    }

    async::Promise<Response> dispatch(const Command& command, const Params& params, RequestType type = RequestType::API)
    {
        return dispatch(make_request(command, params, type));
    }

    async::Promise<Response> dispatch(const CommandQuery& query, RequestType type = RequestType::API)
    {
        return dispatch(make_request(query.uri(), query.params(), type));
    }

#ifdef MUSE_MODULE_RCOMMAND_SUPPORT_LEGACY_REGONREQUEST
    void onRequest(Commandable* client, const Command& command, const CallBack& callback)
    {
        onRequest(client, command, RequestType::API, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            onResponse(callback(request));
        }));
    }

    void onRequest(Commandable* client, const Command& command, const CallBackRet& callback)
    {
        onRequest(client, command, [callback](const Request& request) {
            return make_response(request, callback());
        });
    }

    void onRequest(Commandable* client, const Command& command, const CallBackParamsRet& callback)
    {
        onRequest(client, command, [callback](const Request& request) {
            return make_response(request, callback(request.params));
        });
    }

    void onRequest(Commandable* client, const Command& command, const CallBackParamsPromiseRet& callback)
    {
        onRequest(client, command, RequestType::API, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            answerWhenResolved(request, callback(request.params), onResponse);
        }));
    }

#endif //MUSE_MODULE_RCOMMAND_SUPPORT_LEGACY_REGONREQUEST

    // Typed commands
    template<TypedCommand C>
    async::Promise<Response> dispatch(const C& command, RequestType type = RequestType::API)
    {
        if constexpr (HasRedirect<C>) {
            return dispatch(C::redirect, type);
        } else {
            Params params;
            if constexpr (HasInput<C>) {
                params = toInputParams(command);
            }
            return dispatch(make_request(command.id, params, type), false);
        }
    }

#ifdef MUSE_MODULE_RCOMMAND_SUPPORT_LEGACY_REGONREQUEST

    template<TypedCommand C>
    requires NoOutput<C> && HasInput<C>
    void onRequest(Commandable* client, std::function<Ret(const C&)> callback)
    {
        onRequest(client, C::id, CallBack([callback](const Request& request) {
            C command;
            ConvertParamsResult res = fromInputParams(request.params, command);
            if (!res) {
                return make_response(request, res.ret);
            }
            return make_response(request, callback(command));
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && HasInput<C>
    void onRequest(Commandable* client, std::function<async::Promise<Ret>(const C&)> callback)
    {
        onRequest(client, C::id, RequestType::API, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            C command;
            ConvertParamsResult res = fromInputParams(request.params, command);
            if (!res) {
                onResponse(make_response(request, res.ret));
                return;
            }

            answerWhenResolved(request, callback(command), onResponse);
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && NoInput<C>
    void onRequest(Commandable* client, std::function<Ret()> callback)
    {
        onRequest(client, C::id, CallBack([callback](const Request& request) {
            return make_response(request, callback());
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && NoInput<C>
    void onRequest(Commandable* client, std::function<async::Promise<Ret>()> callback)
    {
        onRequest(client, C::id, RequestType::API, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            answerWhenResolved(request, callback(), onResponse);
        }));
    }

    template<TypedCommand C>
    requires HasOutput<C> && HasInput<C>
    void onRequest(Commandable* client, std::function<RetVal<typename C::Output>(const C&)> callback)
    {
        onRequest(client, C::id, CallBack([callback](const Request& request) {
            C command;
            ConvertParamsResult res = fromInputParams(request.params, command);
            if (!res) {
                return make_response(request, res.ret);
            }
            RetVal<typename C::Output> rv = callback(command);
            return make_response(request, rv.ret, toOutputParams<C>(rv.val));
        }));
    }

    template<TypedCommand C>
    requires HasOutput<C> && NoInput<C>
    void onRequest(Commandable* client, std::function<RetVal<typename C::Output>()> callback)
    {
        onRequest(client, C::id, CallBack([callback](const Request& request) {
            RetVal<typename C::Output> rv = callback();
            return make_response(request, rv.ret, toOutputParams<C>(rv.val));
        }));
    }

private:

    static void answerWhenResolved(const Request& request, async::Promise<Ret> retPromise, const OnResponse& onResponse)
    {
        retPromise.onResolve(nullptr, [request, onResponse](const Ret& ret) {
            onResponse(make_response(request, ret));
        });

        if (retPromise.hasReject()) {
            retPromise.onReject(nullptr, [request, onResponse](int e, const std::string& text) {
                onResponse(make_response(request, muse::make_ret(e, text)));
            });
        }
    }

#endif //MUSE_MODULE_RCOMMAND_SUPPORT_LEGACY_REGONREQUEST
};

class OnRequestRegistrator
{
public:
    using OnResponse = ICommandDispatcher::OnResponse;
    using CallBack = ICommandDispatcher::CallBack;
    using AsyncCallBack = ICommandDispatcher::AsyncCallBack;
    using CallBackRet = ICommandDispatcher::CallBackRet;
    using CallBackParamsRet = ICommandDispatcher::CallBackParamsRet;
    using CallBackParamsPromiseRet = ICommandDispatcher::CallBackParamsPromiseRet;

    OnRequestRegistrator(ICommandDispatcher* dispatcher, Commandable* client, RequestType type)
        : m_dispatcher(dispatcher), m_client(client), m_type(type) {}

    OnRequestRegistrator(const std::shared_ptr<ICommandDispatcher>& dispatcher, Commandable* client, RequestType type)
        : m_dispatcher(dispatcher.get()), m_client(client), m_type(type) {}

    void onRequest(const Command& command, const AsyncCallBack& callback)
    {
        m_dispatcher->onRequest(m_client, command, m_type, callback);
    }

    void onRequest(const Command& command, const CallBack& callback)
    {
        onRequest(command, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            onResponse(callback(request));
        }));
    }

    void onRequest(const Command& command, const CallBackRet& callback)
    {
        onRequest(command, [callback](const Request& request) {
            return make_response(request, callback());
        });
    }

    void onRequest(const Command& command, const CallBackParamsRet& callback)
    {
        onRequest(command, [callback](const Request& request) {
            return make_response(request, callback(request.params));
        });
    }

    void onRequest(const Command& command, const CallBackParamsPromiseRet& callback)
    {
        onRequest(command, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            answerWhenResolved(request, callback(request.params), onResponse);
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && HasInput<C>
    void onRequest(std::function<Ret(const C&)> callback)
    {
        onRequest(C::id, CallBack([callback](const Request& request) {
            C command;
            ConvertParamsResult res = fromInputParams(request.params, command);
            if (!res) {
                return make_response(request, res.ret);
            }
            return make_response(request, callback(command));
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && HasInput<C>
    void onRequest(std::function<async::Promise<Ret>(const C&)> callback)
    {
        onRequest(C::id, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            C command;
            ConvertParamsResult res = fromInputParams(request.params, command);
            if (!res) {
                onResponse(make_response(request, res.ret));
                return;
            }

            answerWhenResolved(request, callback(command), onResponse);
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && NoInput<C>
    void onRequest(std::function<Ret()> callback)
    {
        onRequest(C::id, CallBack([callback](const Request& request) {
            return make_response(request, callback());
        }));
    }

    template<TypedCommand C>
    requires NoOutput<C> && NoInput<C>
    void onRequest(std::function<async::Promise<Ret>()> callback)
    {
        onRequest(C::id, AsyncCallBack([callback](const Request& request, const OnResponse& onResponse) {
            answerWhenResolved(request, callback(), onResponse);
        }));
    }

    template<TypedCommand C>
    requires HasOutput<C> && HasInput<C>
    void onRequest(std::function<RetVal<typename C::Output>(const C&)> callback)
    {
        onRequest(C::id, CallBack([callback](const Request& request) {
            C command;
            ConvertParamsResult res = fromInputParams(request.params, command);
            if (!res) {
                return make_response(request, res.ret);
            }
            RetVal<typename C::Output> rv = callback(command);
            return make_response(request, rv.ret, toOutputParams<C>(rv.val));
        }));
    }

    template<TypedCommand C>
    requires HasOutput<C> && NoInput<C>
    void onRequest(std::function<RetVal<typename C::Output>()> callback)
    {
        onRequest(C::id, CallBack([callback](const Request& request) {
            RetVal<typename C::Output> rv = callback();
            return make_response(request, rv.ret, toOutputParams<C>(rv.val));
        }));
    }

    // Call method of the client
    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::Ret (T::* handler)())
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler]() {
            return (static_cast<T*>(client)->*handler)();
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::Ret (T::* handler)(const C&))
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler](const C& command) {
            return (static_cast<T*>(client)->*handler)(command);
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::async::Promise<muse::Ret>(T::* handler)())
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler]() {
            return (static_cast<T*>(client)->*handler)();
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::async::Promise<muse::Ret>(T::* handler)(const C&))
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler](const C& command) {
            return (static_cast<T*>(client)->*handler)(command);
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::RetVal<typename C::Output>(T::* handler)())
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler]() {
            return (static_cast<T*>(client)->*handler)();
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::RetVal<typename C::Output>(T::* handler)(const C&))
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler](const C& command) {
            return (static_cast<T*>(client)->*handler)(command);
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::Ret (T::* handler)() const)
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler]() {
            return (static_cast<const T*>(client)->*handler)();
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::Ret (T::* handler)(const C&) const)
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler](const C& command) {
            return (static_cast<const T*>(client)->*handler)(command);
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::async::Promise<muse::Ret>(T::* handler)() const)
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler]() {
            return (static_cast<const T*>(client)->*handler)();
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::async::Promise<muse::Ret>(T::* handler)(const C&) const)
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler](const C& command) {
            return (static_cast<const T*>(client)->*handler)(command);
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::RetVal<typename C::Output>(T::* handler)() const)
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler]() {
            return (static_cast<const T*>(client)->*handler)();
        });
    }

    template<muse::rcommand::TypedCommand C, typename T>
    void onRequest(muse::RetVal<typename C::Output>(T::* handler)(const C&) const)
    {
        Commandable* client = m_client;
        onRequest<C>([client, handler](const C& command) {
            return (static_cast<const T*>(client)->*handler)(command);
        });
    }

private:
    static void answerWhenResolved(const Request& request, async::Promise<Ret> retPromise, const OnResponse& onResponse)
    {
        retPromise.onResolve(nullptr, [request, onResponse](const Ret& ret) {
            onResponse(make_response(request, ret));
        });

        if (retPromise.hasReject()) {
            retPromise.onReject(nullptr, [request, onResponse](int e, const std::string& text) {
                onResponse(make_response(request, muse::make_ret(e, text)));
            });
        }
    }

    ICommandDispatcher* m_dispatcher = nullptr;
    Commandable* m_client = nullptr;
    RequestType m_type = RequestType::Undefined;
};
}
