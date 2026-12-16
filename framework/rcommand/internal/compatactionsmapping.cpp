/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
#include "compatactionsmapping.h"

#include "global/configreader.h"
#include "global/containers.h"
#include "global/io/file.h"
#include "global/serialization/json.h"

#include "log.h"

using namespace muse;
using namespace muse::rcommand;

std::optional<CompatAction> CompatActionsMapping::compatAction(const std::string& actionCode) const
{
    loadIfNeed();

    auto it = m_mapping.find(actionCode);
    if (it == m_mapping.end()) {
        return std::nullopt;
    }

    return it->second;
}

void CompatActionsMapping::loadIfNeed() const
{
    if (m_loaded) {
        return;
    }

    TRACEFUNC;

    m_loaded = true;

    const io::path_t path = ConfigReader::read(":/configs/rcommand.cfg").value("compat_actions_mapping").toPath();
    if (path.empty()) {
        return;
    }

    ByteArray data;
    Ret ret = io::File::readFile(path, data);
    if (!ret) {
        LOGE() << "Failed to read file: " << path << ", err: " << ret.toString();
        return;
    }

    JsonDocument doc = JsonDocument::fromJson(data);
    if (!doc.isObject()) {
        LOGE() << "Failed to parse JSON: " << path;
        return;
    }

    const ValMap mapping = JsonValue(doc.rootObject()).toVal().toMap();
    for (const auto& [action, value] : mapping) {
        if (value.type() != Val::Type::Map) {
            m_mapping.emplace(action, CompatAction { Command(value.toString()), std::string() });
            continue;
        }

        const ValMap obj = value.toMap();
        m_mapping.emplace(action, CompatAction { Command(muse::value(obj, "command").toString()),
                                                 muse::value(obj, "scope").toString() });
    }
}
