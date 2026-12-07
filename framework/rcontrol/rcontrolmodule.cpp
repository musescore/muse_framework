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

#include "rcontrolmodule.h"

#include "mcp/mcpcontroller.h"
#include "internal/rcontrolconfiguration.h"

#include "log.h"

using namespace muse;
using namespace muse::rcontrol;

static const std::string mname("rcontrol");

std::string RControlModule::moduleName() const
{
    return mname;
}

void RControlModule::registerExports()
{
    m_configuration = std::make_shared<RControlConfiguration>(muse::modularity::globalCtx());
    globalIoc()->registerExport<IRControlConfiguration>(mname, m_configuration);
}

void RControlModule::onInit(const IApplication::RunMode& mode)
{
    UNUSED(mode);

    m_configuration->init();
}

modularity::IContextSetup* RControlModule::newContext(const muse::modularity::ContextPtr& ctx) const
{
    return new RControlContext(ctx);
}

void RControlContext::registerExports()
{
    m_mcpController = std::make_shared<mcp::McpController>(iocContext());
}

void RControlContext::onInit(const IApplication::RunMode& mode)
{
    if (mode != IApplication::RunMode::GuiApp) {
        return;
    }

    if (configuration()->mcpEnabled()) {
        LOGI() << "MCP is enabled";
        m_mcpController->init();
    }
}

void RControlContext::onDeinit()
{
    m_mcpController->deinit();
}
