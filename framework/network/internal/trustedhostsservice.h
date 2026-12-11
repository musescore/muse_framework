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
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "async/asyncable.h"
#include "global/types/bytearray.h"

#include "modularity/ioc.h"
#include "../itrustedhostsservice.h"
#include "../inetworkconfiguration.h"
#include "../inetworkmanagercreator.h"

namespace muse::network {
class TrustedHostsService : public ITrustedHostsService, public Contextable, public async::Asyncable
{
public:
    GlobalInject<INetworkConfiguration> configuration;
    GlobalInject<INetworkManagerCreator> networkManagerCreator;

    TrustedHostsService(const modularity::ContextPtr& iocCtx)
        : Contextable(iocCtx) {}

    async::Promise<bool> isTrustedUrl(const std::string& url) override;

private:
    async::Promise<std::vector<std::string> > trustedHosts();

    static std::optional<std::vector<std::string> > parseHosts(const ByteArray& json);

    std::optional<std::vector<std::string> > m_serverHosts;
    INetworkManagerPtr m_networkManager;
};
}
