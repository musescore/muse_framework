/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <gmock/gmock.h>

#include "rcommand/icommanddispatcher.h"

namespace muse::rcommand {
class CommandDispatcherMock : public ICommandDispatcher
{
public:
    MOCK_METHOD(async::Promise<Response>, dispatch, (const Request& request, bool maybeRedirect), (override));
    MOCK_METHOD(void, onRequest, (Commandable * client, const Command& command, const CallBack& callback), (override));
    MOCK_METHOD(void, onRequest, (Commandable * client, const Command& command, const AsyncCallBack& callback), (override));
    MOCK_METHOD(void, unreg, (Commandable * client), (override));
    MOCK_METHOD((async::Channel<const Command& /*alias*/, const Command& /*actual*/, bool*>), preDispatch, (), (const, override));
    MOCK_METHOD((async::Channel<const Command& /*alias*/, const Command& /*actual*/>), postDispatch, (), (const, override));
    MOCK_METHOD((async::Channel<const Command& /*actual*/>), notRegistered, (), (const, override));
};
}
