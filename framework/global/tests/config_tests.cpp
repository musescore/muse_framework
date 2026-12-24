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

#include <gtest/gtest.h>

#include <string>

#include "global/configreader.h"
#include "global/io/file.h"
#include "global/types/config.h"

using namespace muse;

class Global_ConfigTests : public ::testing::Test
{
protected:
    void TearDown() override
    {
        io::File(m_path).remove();
    }

    //! Writes the content to a file and reads it as a config
    Config readConfig(const std::string& content) const
    {
        const Ret ret = io::File::writeFile(m_path, ByteArray(content.c_str(), content.size()));
        EXPECT_TRUE(ret);

        return ConfigReader::read(m_path);
    }

    const io::path_t m_path = "Global_ConfigTests.cfg";
};

TEST_F(Global_ConfigTests, Value_KeyExists)
{
    //! [GIVEN] A config with a value
    const Config config(ValMap { { "key", Val("value") } });

    //! [THEN] The value is returned, not the default one
    EXPECT_EQ(config.value("key").toString(), "value");
    EXPECT_EQ(config.value("key", Val("default")).toString(), "value");
}

TEST_F(Global_ConfigTests, Value_KeyMissing_ReturnsDefault)
{
    //! [GIVEN] A config without the key
    const Config config;

    //! [THEN] The given default value is returned
    EXPECT_EQ(config.value("key", Val("default")).toString(), "default");
}

TEST_F(Global_ConfigTests, Value_KeyMissing_EmptyValueCanBeKeptByReference)
{
    //! [GIVEN] A config without the key
    const Config config;

    //! [WHEN] Keeping the result by reference
    const Val& val = config.value("key");

    //! [THEN] It can be read after the call (ASan: stack-use-after-scope)
    EXPECT_TRUE(val.isNull());
    EXPECT_TRUE(val.toList().empty());
}

TEST_F(Global_ConfigTests, Set_AddsAndReplaces)
{
    //! [GIVEN] An empty config
    Config config;

    //! [WHEN] Setting a new key
    config.set("key", Val("first"));

    //! [THEN] It is added
    EXPECT_EQ(config.value("key").toString(), "first");

    //! [WHEN] Setting the same key again
    config.set("key", Val("second"));

    //! [THEN] The value is replaced
    EXPECT_EQ(config.value("key").toString(), "second");
    EXPECT_EQ(config.data().size(), 1u);
}

TEST_F(Global_ConfigTests, Read_AllTypes)
{
    //! [GIVEN] A config with values of every type
    const std::string json
        =
            R"({
        "string": "text",
        "number": 1.5,
        "bool": true,
        "null": null,
        "list": ["one", "two"],
        "map": { "inner": "value" }
    })";

    //! [WHEN] Reading it
    const Config config = readConfig(json);

    //! [THEN] The values are read
    EXPECT_EQ(config.value("string").toString(), "text");
    EXPECT_DOUBLE_EQ(config.value("number").toDouble(), 1.5);
    EXPECT_TRUE(config.value("bool").toBool());

    const ValList list = config.value("list").toList();
    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list.at(0).toString(), "one");
    EXPECT_EQ(list.at(1).toString(), "two");

    const ValMap map = config.value("map").toMap();
    ASSERT_EQ(map.count("inner"), 1u);
    EXPECT_EQ(map.at("inner").toString(), "value");

    //! [THEN] A null is the same as no key
    EXPECT_EQ(config.data().count("null"), 0u);
}

TEST_F(Global_ConfigTests, Read_NoFile_ReturnsEmptyConfig)
{
    EXPECT_TRUE(ConfigReader::read("Global_ConfigTests_no_such_file.cfg").data().empty());
}

TEST_F(Global_ConfigTests, Read_InvalidJson_ReturnsEmptyConfig)
{
    EXPECT_TRUE(readConfig("{ \"key\": ").data().empty());
}
