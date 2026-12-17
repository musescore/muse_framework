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
#include "legacymidimappingsmigrator.h"

#include "global/io/buffer.h"
#include "global/serialization/xmlstreamreader.h"
#include "global/serialization/xmlstreamwriter.h"

#include "log.h"

using namespace muse;
using namespace muse::midiremote;

static constexpr std::string_view LEGACY_MIDIMAPPING_TAG("MidiMapping");
static constexpr std::string_view LEGACY_EVENT_TAG("Event");
static constexpr std::string_view LEGACY_MAPPING_ACTION_CODE_TAG("key");
static constexpr std::string_view LEGACY_MAPPING_EVENT_TYPE_TAG("EventType");
static constexpr std::string_view LEGACY_MAPPING_EVENT_VALUE_TAG("EventValue");

void LegacyMidiMappingsMigrator::migrateIfNeed()
{
    const io::path_t markerPath = migratedMarkerPath();
    if (fileSystem()->exists(markerPath)) {
        return;
    }

    const io::path_t newPath = configuration()->midiMappingUserAppDataPath();
    if (!fileSystem()->exists(newPath)) {
        RetVal<MidiMappingList> legacy = readLegacyMidiMappings();
        if (!legacy.ret) {
            return;
        }

        if (!legacy.val.empty() && !writeMidiMappingsInNewFormat(legacy.val, newPath)) {
            return;
        }
    }

    Ret ret = fileSystem()->writeFile(markerPath, ByteArray());
    if (!ret) {
        LOGE() << "failed write migration marker: " << markerPath << ", err: " << ret.toString();
    }
}

io::path_t LegacyMidiMappingsMigrator::migratedMarkerPath() const
{
    return globalConfiguration()->userAppDataPath() + "/legacy_midi_mappings_migrated";
}

io::path_t LegacyMidiMappingsMigrator::legacyMidiMappingsPath() const
{
    return globalConfiguration()->userAppDataPath() + "/midi_mappings.xml";
}

RetVal<MidiMappingList> LegacyMidiMappingsMigrator::readLegacyMidiMappings() const
{
    TRACEFUNC;

    const io::path_t legacyPath = legacyMidiMappingsPath();
    if (!fileSystem()->exists(legacyPath)) {
        return RetVal<MidiMappingList>::make_ok({});
    }

    RetVal<ByteArray> data = fileSystem()->readFile(legacyPath);
    if (!data.ret) {
        LOGE() << "failed read legacy midi mappings: " << legacyPath << ", err: " << data.ret.toString();
        return data.ret;
    }

    XmlStreamReader reader(data.val);

    reader.readNextStartElement();
    if (reader.name() != LEGACY_MIDIMAPPING_TAG) {
        LOGE() << "failed parse legacy midi mappings: " << legacyPath;
        return make_ret(Ret::Code::UnknownError);
    }

    MidiMappingList midiMappings;

    while (reader.readNextStartElement()) {
        if (reader.name() != LEGACY_EVENT_TAG) {
            reader.skipCurrentElement();
            continue;
        }

        std::string code;
        RemoteEvent event;

        while (reader.readNextStartElement()) {
            const std::string tag(reader.name());

            if (tag == LEGACY_MAPPING_ACTION_CODE_TAG) {
                code = reader.readText().toStdString();
            } else if (tag == LEGACY_MAPPING_EVENT_TYPE_TAG) {
                event.type = static_cast<RemoteEventType>(reader.readInt());
            } else if (tag == LEGACY_MAPPING_EVENT_VALUE_TAG) {
                event.value = reader.readInt();
            } else {
                reader.skipCurrentElement();
            }
        }

        const rcommand::Command command(code);
        std::optional<rcommand::CompatAction> action = command.scheme() == rcommand::COMMAND_SCHEME
                                                       ? std::optional(rcommand::CompatAction { command, std::string() })
                                                       : compatActionsMapping()->compatAction(code);
        if (!action) {
            LOGW() << "No command found for the legacy action: " << code;
            continue;
        }

        MidiControlsMapping midiMapping(action->command);
        midiMapping.event = event;

        if (midiMapping.isValid()) {
            midiMappings.push_back(std::move(midiMapping));
        }
    }

    if (reader.isError()) {
        LOGE() << "failed parse legacy midi mappings: " << legacyPath << ", err: " << reader.error();
        return make_ret(Ret::Code::UnknownError);
    }

    return RetVal<MidiMappingList>::make_ok(midiMappings);
}

bool LegacyMidiMappingsMigrator::writeMidiMappingsInNewFormat(const MidiMappingList& midiMappings, const io::path_t& path) const
{
    ByteArray data;
    io::Buffer buf = io::Buffer::opened(io::IODevice::WriteOnly, &data);

    XmlStreamWriter writer(&buf);
    writer.startDocument();
    writer.startElement(LEGACY_MIDIMAPPING_TAG);

    for (const MidiControlsMapping& midiMapping : midiMappings) {
        writer.startElement(LEGACY_EVENT_TAG);
        writer.element(LEGACY_MAPPING_ACTION_CODE_TAG, midiMapping.command.toString());
        writer.element(LEGACY_MAPPING_EVENT_TYPE_TAG, midiMapping.event.type);
        writer.element(LEGACY_MAPPING_EVENT_VALUE_TAG, midiMapping.event.value);
        writer.endElement();
    }

    writer.endElement();
    writer.flush();

    Ret ret = fileSystem()->writeFile(path, data);
    if (!ret) {
        LOGE() << "failed write midi mappings: " << path << ", err: " << ret.toString();
        fileSystem()->remove(path);
    }

    return ret;
}
