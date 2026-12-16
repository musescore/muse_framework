/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include "shortcutsmodule.h"

#include "modularity/ioc.h"

#include "internal/commandshortcutsregister.h"
#include "internal/shortcutscontroller.h"
#include "internal/shortcutsconfiguration.h"
#include "internal/shortcutsresolver.h"

#include "global/api/iapiregister.h"
#include "api/shortcutsapi.h"

#include "muse_framework_config.h"

#ifdef MUSE_MODULE_SHORTCUTS_LEGACY_MIGRATION
#include "internal/legacyshortcutsmigrator.h"
#endif

using namespace muse::shortcuts;
using namespace muse::modularity;
using namespace muse::ui;

static const std::string mname("shortcuts");

std::string ShortcutsModule::moduleName() const
{
    return mname;
}

void ShortcutsModule::registerExports()
{
    m_configuration = std::make_shared<ShortcutsConfiguration>(globalCtx());
    m_commandShortcutsRegister = std::make_shared<CommandShortcutsRegister>();

    globalIoc()->registerExport<IShortcutsConfiguration>(mname, m_configuration);
    globalIoc()->registerExport<ICommandShortcutsRegister>(mname, m_commandShortcutsRegister);
}

void ShortcutsModule::registerApi()
{
    using namespace muse::api;

    auto api = globalIoc()->resolve<IApiRegister>(mname);
    if (api) {
        api->regApiCreator(mname, "MuseInternal.Shortcuts", new ApiCreator<api::ShortcutsApi>());
    }
}

void ShortcutsModule::onInit(const IApplication::RunMode&)
{
    m_configuration->init();

#ifdef MUSE_MODULE_SHORTCUTS_LEGACY_MIGRATION
    // must run before the shortcuts are read
    LegacyShortcutsMigrator().migrateIfNeed();
#endif

    m_commandShortcutsRegister->init();
}

IContextSetup* ShortcutsModule::newContext(const modularity::ContextPtr& ctx) const
{
    return new ShortcutsContext(ctx);
}

void ShortcutsContext::registerExports()
{
    m_shortcutsController = std::make_shared<ShortcutsController>(iocContext());

    ioc()->registerExport<IShortcutsController>(mname, m_shortcutsController);
    ioc()->registerExport<IShortcutsResolver>(mname, std::make_shared<ShortcutsResolver>());
}

void ShortcutsContext::onInit(const IApplication::RunMode&)
{
    m_shortcutsController->init();
}
