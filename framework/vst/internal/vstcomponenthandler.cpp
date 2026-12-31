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
#include "vstcomponenthandler.h"

using namespace muse::vst;
using namespace muse::async;

IMPLEMENT_FUNKNOWN_METHODS(VstAdvancedHandler, Steinberg::Vst::IComponentHandler2, Steinberg::Vst::IComponentHandler2::iid)

IMPLEMENT_REFCOUNT(VstComponentHandler)

::Steinberg::tresult PLUGIN_API VstComponentHandler::queryInterface(const ::Steinberg::TUID _iid, void** obj)
{
    QUERY_INTERFACE(_iid, obj, ::Steinberg::FUnknown::iid, IComponentHandler)
    QUERY_INTERFACE(_iid, obj, IComponentHandler::iid, IComponentHandler)

    if (::Steinberg::FUnknownPrivate::iidEqual(_iid, IAdvancedComponentHandler::iid)) {
        return m_advancedHandler->queryInterface(_iid, obj);
    }
    *obj = nullptr;
    return ::Steinberg::kNoInterface;
}

VstComponentHandler::VstComponentHandler()
    : m_advancedHandler(new VstAdvancedHandler(m_paramsChanged))
{
}

Channel<PluginParamId, PluginParamValue> VstComponentHandler::pluginParamChanged() const
{
    return m_paramChanged;
}

void VstComponentHandler::setParamsChangedCallback(ParamsChangedCallback callback)
{
    *m_paramsChanged = std::move(callback);
}

void VstComponentHandler::setSuppressNotify(bool suppress)
{
    m_advancedHandler->setSuppressNotify(suppress);
}

Steinberg::tresult VstComponentHandler::beginEdit(Steinberg::Vst::ParamID /*id*/)
{
    return Steinberg::kResultOk;
}

Steinberg::tresult VstComponentHandler::performEdit(Steinberg::Vst::ParamID id, Steinberg::Vst::ParamValue valueNormalized)
{
    if (!m_advancedHandler->suppressNotify()) {
        m_paramChanged.send(id, valueNormalized);
    }

    return Steinberg::kResultOk;
}

Steinberg::tresult VstComponentHandler::endEdit(Steinberg::Vst::ParamID /*id*/)
{
    if (!m_advancedHandler->suppressNotify() && *m_paramsChanged) {
        (*m_paramsChanged)();
    }

    return Steinberg::kResultOk;
}

Steinberg::tresult VstComponentHandler::restartComponent(Steinberg::int32 /*flags*/)
{
    return Steinberg::kResultOk;
}

VstAdvancedHandler::VstAdvancedHandler(ParamsChangedCallbackPtr paramsChanged)
    : m_paramsChanged(std::move(paramsChanged))
{
}

void VstAdvancedHandler::notifyParamsChanged()
{
    if (!suppressNotify() && *m_paramsChanged) {
        (*m_paramsChanged)();
    }
}

void VstAdvancedHandler::setSuppressNotify(bool suppress)
{
    m_suppressNotify.store(suppress, std::memory_order_relaxed);
}

bool VstAdvancedHandler::suppressNotify() const
{
    return m_suppressNotify.load(std::memory_order_relaxed);
}

Steinberg::tresult VstAdvancedHandler::setDirty(Steinberg::TBool /*state*/)
{
    notifyParamsChanged();

    return Steinberg::kResultOk;
}

Steinberg::tresult VstAdvancedHandler::requestOpenEditor(Steinberg::FIDString /*name*/)
{
    return Steinberg::kResultOk;
}

Steinberg::tresult VstAdvancedHandler::startGroupEdit()
{
    return Steinberg::kResultOk;
}

Steinberg::tresult VstAdvancedHandler::finishGroupEdit()
{
    notifyParamsChanged();

    return Steinberg::kResultOk;
}
