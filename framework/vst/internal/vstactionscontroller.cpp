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

#include "rcommand/actiontocommand.h"

#include "../vstcommands.h"
#include "../widgets/vstviewdialog_qwidget.h"

#include "ivstplugininstance.h"

#include "log.h"

using namespace muse;
using namespace muse::vst;

static const char16_t* VST_EDITOR_URI = u"muse://vst/editor?instanceId=%1&modal=false&floating=true";

void VstActionsController::init()
{
    auto cd = commandDispatcher();
    cd->onRequest<UseOldViewCommand>(this, [this]() { useView(false); return muse::make_ok(); });
    cd->onRequest<UseNewViewCommand>(this, [this]() { useView(true); return muse::make_ok(); });
    cd->onRequest<OpenFxEditorCommand>(this, [this](const OpenFxEditorCommand& command) { return fxEditor(command); });
    cd->onRequest<OpenInstrumentEditorCommand>(this, [this](const OpenInstrumentEditorCommand& command) { return instEditor(command); });

    // compat
    {
        using namespace muse::rcommand;
        static const std::vector<ActionToCommand> actionToCommands = {
            { "vst-use-oldview", UseOldViewCommand::id, {} },
            { "vst-use-newview", UseNewViewCommand::id, {} }
        };

        rcommand::registerActionToCommand(this, actionToCommands, commandDispatcher(), dispatcher());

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
#ifdef Q_OS_LINUX
    if (!isUsedNewView()) {
        LOGW() << "Old (QWidget) VST View not support Linux";
        return make_ret(Ret::Code::NotSupported);
    }
#endif

    IF_ASSERT_FAILED(!command.resourceId.empty()) {
        LOGE() << "not set resourceId";
        return make_ret(Ret::Code::BadArgs);
    }

    auto instance = instancesRegister()->fxPlugin(command.resourceId, command.trackId, command.chainOrder);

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
#ifdef Q_OS_LINUX
    if (!isUsedNewView()) {
        LOGW() << "Old (QWidget) VST View not support Linux";
        return make_ret(Ret::Code::NotSupported);
    }
#endif

    IF_ASSERT_FAILED(!command.resourceId.empty()) {
        LOGE() << "not set resourceId";
        return make_ret(Ret::Code::BadArgs);
    }

    auto instance = instancesRegister()->instrumentPlugin(command.resourceId, command.trackId);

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

void VstActionsController::setupUsedView()
{
    useView(configuration()->usedVstView() == "newview");
}

void VstActionsController::useView(bool isNew)
{
    interactiveUriRegister()->unregisterUri(Uri("muse://vst/editor"));

    if (isNew) {
        configuration()->setUsedVstView("newview");
        interactiveUriRegister()->registerQmlUri(Uri("muse://vst/editor"), "Muse.Vst", "VstEditorDialog");
    } else {
        configuration()->setUsedVstView("oldview");
        interactiveUriRegister()->registerWidgetUri<VstViewDialog>(Uri("muse://vst/editor"));
    }

    m_actionCheckedChanged.send({ "vst-use-oldview", "vst-use-newview" });
}

bool VstActionsController::isUsedNewView() const
{
    return configuration()->usedVstView() == "newview";
}

bool VstActionsController::actionChecked(const actions::ActionCode& act) const
{
    if (act == "vst-use-oldview") {
        return !isUsedNewView();
    } else if (act == "vst-use-newview") {
        return isUsedNewView();
    }

    return false;
}

async::Channel<actions::ActionCodeList> VstActionsController::actionCheckedChanged() const
{
    return m_actionCheckedChanged;
}
