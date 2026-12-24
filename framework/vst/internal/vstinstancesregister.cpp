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

#include "vstinstancesregister.h"

#include "global/containers.h"

#include "vstplugininstance.h"

#include "log.h"

using namespace muse::vst;
using namespace muse::audio;

IVstPluginInstancePtr VstInstancesRegister::makeAndRegisterInstrPlugin(const AudioCtxId ctxId, const AudioResourceId& resourceId,
                                                                       const muse::audio::TrackId trackId)
{
    std::shared_ptr<VstPluginInstance> instance = std::make_shared<VstPluginInstance>(resourceId);

    registerInstrPlugin(ctxId, trackId, instance);

    instance->load();

    return instance;
}

IVstPluginInstancePtr VstInstancesRegister::makeAndRegisterFxPlugin(const AudioCtxId ctxId,
                                                                    const muse::audio::AudioResourceId& resourceId,
                                                                    const muse::audio::TrackId trackId,
                                                                    const muse::audio::AudioFxChainOrder chainOrder)
{
    std::shared_ptr<VstPluginInstance> instance = std::make_shared<VstPluginInstance>(resourceId);

    registerFxPlugin(ctxId, trackId, chainOrder, instance);

    instance->load();

    return instance;
}

void VstInstancesRegister::registerInstrPlugin(const AudioCtxId ctxId, const muse::audio::TrackId trackId,
                                               IVstPluginInstancePtr instance)
{
    IF_ASSERT_FAILED(instance) {
        return;
    }

    std::lock_guard lock(m_mutex);

    removeExpired();

    m_instances.insert_or_assign({ Type::Instrument, ctxId, instance->resourceId(), trackId, 0 }, instance);
}

void VstInstancesRegister::registerFxPlugin(const AudioCtxId ctxId, const muse::audio::TrackId trackId,
                                            const AudioFxChainOrder chainOrder,
                                            IVstPluginInstancePtr instance)
{
    IF_ASSERT_FAILED(instance) {
        return;
    }

    std::lock_guard lock(m_mutex);

    removeExpired();

    m_instances.insert_or_assign({ Type::Effect, ctxId, instance->resourceId(), trackId, chainOrder }, instance);
}

IVstPluginInstancePtr VstInstancesRegister::instanceById(const VstPluginInstanceId id) const
{
    std::lock_guard lock(m_mutex);

    for (const auto& p : m_instances) {
        IVstPluginInstancePtr instance = p.second.lock();
        if (instance && instance->id() == id) {
            return instance;
        }
    }
    return nullptr;
}

IVstPluginInstancePtr VstInstancesRegister::instrumentPlugin(const AudioCtxId ctxId, const muse::audio::AudioResourceId& resourceId,
                                                             const muse::audio::TrackId trackId) const
{
    std::lock_guard lock(m_mutex);

    auto it = m_instances.find({ Type::Instrument, ctxId, resourceId, trackId, 0 });
    IVstPluginInstancePtr instance = it != m_instances.end() ? it->second.lock() : nullptr;
    if (instance) {
        return instance;
    }

    LOGE() << "Unable to find instrument plugin, ctxId: " << ctxId
           << ", trackId: " << trackId
           << " , resourceId: " << resourceId;

    return nullptr;
}

IVstPluginInstancePtr VstInstancesRegister::fxPlugin(const AudioCtxId ctxId, const muse::audio::AudioResourceId& resourceId,
                                                     const muse::audio::TrackId trackId,
                                                     const AudioFxChainOrder chainOrder) const
{
    std::lock_guard lock(m_mutex);

    auto it = m_instances.find({ Type::Effect, ctxId, resourceId, trackId, chainOrder });
    IVstPluginInstancePtr instance = it != m_instances.end() ? it->second.lock() : nullptr;
    if (instance) {
        return instance;
    }

    LOGE() << "Unable to find fx plugin, ctxId: " << ctxId
           << ", trackId: " << trackId
           << ", resourceId: " << resourceId
           << ", chainOrder: " << chainOrder;

    return nullptr;
}

void VstInstancesRegister::removeExpired()
{
    muse::remove_if(m_instances, [](const auto& p) {
        return p.second.expired();
    });
}
