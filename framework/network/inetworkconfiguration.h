/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include <string>
#include <vector>

#include "modularity/imoduleinterface.h"

#include "networktypes.h"

namespace muse::network {
class INetworkConfiguration : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(INetworkConfiguration)

public:
    virtual ~INetworkConfiguration() = default;

    virtual RequestHeaders defaultHeaders(const std::string& userAgentName = {}) const = 0;

    virtual std::vector<std::string> trustedHosts() const = 0;
    virtual std::string trustedHostsUrl() const = 0;

    //! NOTE In offline mode all requests fail without network access (e.g. for automated tests)
    virtual bool isOffline() const = 0;
    virtual void setOffline(bool offline) = 0;
};
}
