/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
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

#include "workspacesmenumodel.h"

#include "internal/workspaceutils.h"

#include "rcommand/commandtypes.h"
#include "workspacecommands.h"

#include "log.h"

using namespace muse::workspace;
using namespace muse::ui;
using namespace muse::uicomponents;

WorkspacesMenuModel::WorkspacesMenuModel(QObject* parent)
    : uicomponents::AbstractMenuModel(parent)
{
}

void WorkspacesMenuModel::load()
{
    AbstractMenuModel::load();

    MenuItemList items;

    IWorkspacePtrList workspaces = workspacesManager()->workspaces();
    IWorkspacePtr currentWorkspace = workspacesManager()->currentWorkspace();

    std::sort(workspaces.begin(), workspaces.end(), WorkspaceUtils::workspaceLessThan);

    for (const IWorkspacePtr& workspace : workspaces) {
        MenuItem* item = new MenuItem(commandsRegister()->commandInfo(SelectWorkspaceCommand::id), this);
        item->setTitle(TranslatableString::untranslatable(String::fromStdString(workspace->name())));
        item->setSelectable(true);
        item->setSelected(workspace == currentWorkspace);
        item->setChecked(item->selected());

        SelectWorkspaceCommand selectCommand;
        selectCommand.name = workspace->name();
        item->setCommandQuery(rcommand::make_query(selectCommand.id, rcommand::toInputParams(selectCommand)));

        items << item;
    }

    items << makeSeparator()
          << makeMenuItem(ConfigureWorkspacesCommand::id)
          << makeMenuItem(CreateWorkspaceCommand::id);

    workspacesManager()->currentWorkspaceChanged().onNotify(this, [this]() {
        load();
    }, Asyncable::Mode::SetReplace);

    workspacesManager()->workspacesListChanged().onNotify(this, [this]() {
        load();
    }, Asyncable::Mode::SetReplace);

    setItems(items);
}
