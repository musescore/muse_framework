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
#include "diagnosticsactionscontroller.h"

#include "../diagnosticscommands.h"

#include "rcommand/commandtypes.h"
#include "types/uri.h"

#include "qml/Muse/Diagnostics/diagnosticaccessiblemodel.h"

#include "log.h"

using namespace muse::diagnostics;
using namespace muse;
using namespace muse::rcommand;

static const muse::UriQuery SYSTEM_PATHS_URI("muse://diagnostics/system/paths?modal=false&floating=true");
static const muse::UriQuery GRAPHICSINFO_URI("muse://diagnostics/system/graphicsinfo?modal=false&floating=true");
static const muse::UriQuery PROFILER_URI("muse://diagnostics/system/profiler?modal=false&floating=true");
static const muse::UriQuery NAVIGATION_TREE_URI("muse://diagnostics/navigation/tree?modal=false&floating=true");
static const muse::UriQuery ACCESSIBLE_TREE_URI("muse://diagnostics/accessible/tree?modal=false&floating=true");
static const muse::UriQuery ENGRAVING_ELEMENTS_URI("musescore://diagnostics/engraving/elements?modal=false&floating=true");
static const muse::UriQuery ENGRAVING_UNDOSTACK_URI("musescore://diagnostics/engraving/undostack?modal=false&floating=true");
static const muse::UriQuery ENGRAVING_STYLE_URI("musescore://diagnostics/engraving/style?modal=false&floating=true");
static const muse::UriQuery ACTIONS_LIST_URI("muse://diagnostics/actions/list?modal=false&floating=true");
static const muse::UriQuery RCOMMAND_LIST_URI("muse://diagnostics/rcommand/list?modal=false&floating=true");

void DiagnosticsActionsController::init()
{
    auto cd = commandDispatcher();
    cd->onRequest<SaveFilesCommand>(this, [this]() { saveDiagnosticFiles(); return muse::make_ok(); });
    cd->onRequest<ShowPathsCommand>(this, [this]() { openUri(SYSTEM_PATHS_URI); return muse::make_ok(); });
    cd->onRequest<ShowGraphicsInfoCommand>(this, [this]() { openUri(GRAPHICSINFO_URI); return muse::make_ok(); });
    cd->onRequest<ShowProfilerCommand>(this, [this]() { openUri(PROFILER_URI); return muse::make_ok(); });
    cd->onRequest<ShowNavigationTreeCommand>(this, [this]() { openUri(NAVIGATION_TREE_URI); return muse::make_ok(); });
    cd->onRequest<ShowAccessibleTreeCommand>(this, [this]() { openUri(ACCESSIBLE_TREE_URI); return muse::make_ok(); });
    cd->onRequest<DumpAccessibleTreeCommand>(this, []() { DiagnosticAccessibleModel().dumpTree(); return muse::make_ok(); });
    cd->onRequest<ShowEngravingElementsCommand>(this, [this]() {
        openUri(ENGRAVING_ELEMENTS_URI, false);
        return muse::make_ok();
    });
    cd->onRequest<ShowEngravingUndoStackCommand>(this, [this]() {
        openUri(ENGRAVING_UNDOSTACK_URI, false);
        return muse::make_ok();
    });
    cd->onRequest<ShowEngravingStyleCommand>(this, [this]() {
        openUri(ENGRAVING_STYLE_URI, false);
        return muse::make_ok();
    });
    cd->onRequest<ShowActionsCommand>(this, [this]() { openUri(ACTIONS_LIST_URI); return muse::make_ok(); });
    cd->onRequest<ShowRCommandsCommand>(this, [this]() {
        openUri(RCOMMAND_LIST_URI);
        commandDispatcher()->dispatch(rcommand::Command("command://shortcuts/migrate")); // TODO: remove this after migration
        return muse::make_ok();
    });
}

void DiagnosticsActionsController::openUri(const UriQuery& uri, bool isSingle)
{
    if (isSingle && interactive()->isOpened(uri.uri()).val) {
        return;
    }

    interactive()->open(uri);
}

void DiagnosticsActionsController::saveDiagnosticFiles()
{
    saveDiagnosticsScenario()->saveDiagnosticFiles().onResolve(this, [](const Ret& ret) {
        if (!ret) {
            LOGE() << ret.toString();
        }
    });
}
