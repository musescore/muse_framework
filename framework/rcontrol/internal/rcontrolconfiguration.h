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

#include "async/asyncable.h"
#include "modularity/ioc.h"

#include "../ircontrolconfiguration.h"

namespace muse::rcontrol {
class RControlConfiguration : public IRControlConfiguration, public Contextable, public async::Asyncable
{
public:
    RControlConfiguration(const modularity::ContextPtr& iocCtx)
        : Contextable(iocCtx) {}

    void init();

    bool mcpEnabled() const override;
    void setMcpEnabled(bool enabled) override;
    muse::async::Notification mcpEnabledChanged() const override;

private:
    muse::async::Notification m_mcpEnabledChanged;
};
}
