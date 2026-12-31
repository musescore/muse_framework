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

#include "vstactionscontroller.h"

#include "audio/common/rpc/irpcchannel.h"

#include "../vstcommands.h"

#include "ivstplugininstance.h"

#include "log.h"

using namespace muse;
using namespace muse::vst;

static const char16_t* VST_EDITOR_URI = u"muse://vst/editor?instanceId=%1&modal=false&floating=true";

void VstActionsController::init()
{
    auto cd = commandDispatcher();
    cd->onRequest<OpenFxEditorCommand>(this, [this](const OpenFxEditorCommand& command) { return fxEditor(command); });
    cd->onRequest<OpenInstrumentEditorCommand>(this, [this](const OpenInstrumentEditorCommand& command) { return instEditor(command); });

    // compat
    {
        using namespace muse::rcommand;
        static const std::vector<std::pair<actions::ActionQuery, Command> > actionQueryToCommands = {
            { actions::ActionQuery("action://vst/fx_editor"), OpenFxEditorCommand::id },
            { actions::ActionQuery("action://vst/instrument_editor"), OpenInstrumentEditorCommand::id }
        };

        for (const auto& [actionQuery, command] : actionQueryToCommands) {
            dispatcher()->reg(this, actionQuery, [this, command](const actions::ActionQuery& aquery) {
                CommandQuery query(command);
                query.setParams(aquery.params());
                commandDispatcher()->dispatch(query);
            });
        }
    }
}

muse::Ret VstActionsController::fxEditor(const OpenFxEditorCommand& command)
{
    IF_ASSERT_FAILED(!command.resourceId.empty()) {
        LOGE() << "not set resourceId";
        return make_ret(Ret::Code::BadArgs);
    }

    auto instance = instancesRegister()->fxPlugin(audio::rpc::ctxId(iocContext()), command.resourceId, command.trackId,
                                                  command.chainOrder);

    if (command.operation == "close" && !instance) {
        return make_ret(Ret::Code::BadArgs);
    }

    IF_ASSERT_FAILED(instance) {
        LOGE() << "not found instance, resourceId: " << command.resourceId
               << ", trackId: " << command.trackId << ", chainOrder: " << command.chainOrder;
        return make_ret(Ret::Code::BadArgs);
    }

    editorOperation(command.operation, instance->id());
    return make_ok();
}

muse::Ret VstActionsController::instEditor(const OpenInstrumentEditorCommand& command)
{
    IF_ASSERT_FAILED(!command.resourceId.empty()) {
        LOGE() << "not set resourceId";
        return make_ret(Ret::Code::BadArgs);
    }

    auto instance = instancesRegister()->instrumentPlugin(audio::rpc::ctxId(iocContext()), command.resourceId, command.trackId);

    if (command.operation == "close" && !instance) {
        return make_ret(Ret::Code::BadArgs);
    }

    IF_ASSERT_FAILED(instance) {
        LOGE() << "not found instance, resourceId: " << command.resourceId
               << ", trackId: " << command.trackId;
        return make_ret(Ret::Code::BadArgs);
    }

    editorOperation(command.operation, instance->id());
    return make_ok();
}

void VstActionsController::editorOperation(const std::string& operation, int instanceId)
{
    UriQuery editorUri = UriQuery(String(VST_EDITOR_URI).arg(instanceId));

    if (operation == "close") {
        interactive()->close(editorUri);
        return;
    }

    if (interactive()->isOpened(editorUri).val) {
        interactive()->raise(editorUri);
    } else {
        interactive()->open(editorUri);
    }
}
