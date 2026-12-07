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

#include "rcontrolconfiguration.h"

#include "global/settings.h"

using namespace muse;
using namespace muse::rcontrol;

static const Settings::Key MCP_ENABLED_KEY("rcontrol", "rcontrol/mcp");

void RControlConfiguration::init()
{
    settings()->setDefaultValue(MCP_ENABLED_KEY, Val("off"));
    settings()->valueChanged(MCP_ENABLED_KEY).onReceive(this, [this](const Val&) {
        m_mcpEnabledChanged.notify();
    });
}

bool RControlConfiguration::mcpEnabled() const
{
    return settings()->value(MCP_ENABLED_KEY).toString() == "on";
}

void RControlConfiguration::setMcpEnabled(bool enabled)
{
    settings()->setSharedValue(MCP_ENABLED_KEY, Val(enabled ? "on" : "off"));
}

async::Notification RControlConfiguration::mcpEnabledChanged() const
{
    return m_mcpEnabledChanged;
}
