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

#include "dockwindowactionscontroller.h"

#include "../idockwindow.h"
#include "../dockcommands.h"

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
#include "rcommand/actiontocommand.h"
#endif

using namespace muse;
using namespace muse::dock;
using namespace muse::rcommand;

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
using namespace muse::actions;
static CommandQuery setOpenConv(const Command& command, const ActionData& args)
{
    CommandQuery query(command);
    if (args.count() < 2) {
        return query;
    }
    query.addParam("dock_name", Val(args.arg<QString>(0).toStdString()));
    query.addParam("open", Val(args.arg<bool>(1)));
    return query;
}

static CommandQuery toggleConv(const Command& command, const ActionData& args)
{
    CommandQuery query(command);
    if (args.count() < 1) {
        return query;
    }
    query.addParam("dock_name", Val(args.arg<QString>(0).toStdString()));
    return query;
}

#endif

void DockWindowActionsController::init()
{
    auto cd = commandsDispatcher();
    cd->onRequest<SetOpenCommand>(this, [this](const SetOpenCommand& command) { return setDockOpen(command); });
    cd->onRequest<ToggleCommand>(this, [this](const ToggleCommand& command) { return toggleOpened(command); });
    cd->onRequest<ToggleFloatingCommand>(this, [this](const ToggleFloatingCommand& command) { return toggleFloating(command); });
    cd->onRequest<RestoreDefaultLayoutCommand>(this, [this]() { return restoreDefaultLayout(); });

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
    // compat
    {
        static std::vector<ActionToCommand> actionsToCommands = {
            { "dock-set-open", SetOpenCommand::id, setOpenConv },
            { "dock-toggle", ToggleCommand::id, toggleConv },
            { "dock-toggle-floating", ToggleFloatingCommand::id, toggleConv },
            { "dock-restore-default-layout", RestoreDefaultLayoutCommand::id, {} },
        };

        rcommand::registerActionToCommand(this, actionsToCommands, commandsDispatcher(), dispatcher());
    }
#endif
}

muse::Ret DockWindowActionsController::setDockOpen(const SetOpenCommand& command)
{
    window()->setDockOpen(QString::fromStdString(command.dockName), command.open);
    return muse::make_ok();
}

muse::Ret DockWindowActionsController::toggleOpened(const ToggleCommand& command)
{
    window()->toggleDock(QString::fromStdString(command.dockName));
    return muse::make_ok();
}

muse::Ret DockWindowActionsController::toggleFloating(const ToggleFloatingCommand& command)
{
    window()->toggleDockFloating(QString::fromStdString(command.dockName));
    return muse::make_ok();
}

IDockWindow* DockWindowActionsController::window() const
{
    return dockWindowProvider()->window();
}

muse::Ret DockWindowActionsController::restoreDefaultLayout()
{
    window()->restoreDefaultLayout();
    return muse::make_ok();
}
