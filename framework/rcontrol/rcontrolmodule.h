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

#include "modularity/imodulesetup.h"
#include "modularity/ioc.h"

#include "ircontrolconfiguration.h"

#include <memory>

namespace muse::rcontrol::mcp {
class McpController;
}

namespace muse::rcontrol {
class RControlConfiguration;

class RControlModule : public modularity::IModuleSetup
{
public:
    std::string moduleName() const override;

    void registerExports() override;
    void onInit(const IApplication::RunMode& mode) override;

    modularity::IContextSetup* newContext(const muse::modularity::ContextPtr& ctx) const override;

private:
    std::shared_ptr<RControlConfiguration> m_configuration;
};

class RControlContext : public modularity::IContextSetup
{
public:
    RControlContext(const muse::modularity::ContextPtr& ctx)
        : modularity::IContextSetup(ctx) {}

    void registerExports() override;
    void onInit(const IApplication::RunMode& mode) override;
    void onDeinit() override;

private:
    GlobalInject<IRControlConfiguration> configuration;

    std::shared_ptr<mcp::McpController> m_mcpController;
};
}
