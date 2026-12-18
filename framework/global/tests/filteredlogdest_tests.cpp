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
#include <gtest/gtest.h>

#include "filteredlogdest.h"

using namespace muse::logger;

namespace {
class TestLogDest : public LogDest
{
public:
    explicit TestLogDest(std::string& written)
        : LogDest(LogLayout("${message}")), m_written(written) {}

    std::string name() const override { return "TestLogDest"; }
    void write(const LogMsg& logMsg) override { m_written = m_layout.output(logMsg); }

private:
    std::string& m_written;
};
}

TEST(Global_FilteredLogDestTests, SecretsOfADeepLink_AreHidden)
{
    //! [GIVEN] Messages with deep links that carry secrets...
    const std::vector<std::string> messages {
        "args: musescore://open-file?url=https%3A%2F%2Fwww.example.com%2Ffile&token=abc.DEF-123&source=x",
        "https://example.com/cb?Access_Token=abc&client_secret=def&secret_key=ghi&token_value=jkl#frag",
        "--user-data-dir",
        "/tmp/token=abc",
    };

    //! [THEN] Only the values of the secret parameters are replaced
    const std::vector<std::string> expected {
        "args: musescore://open-file?url=https%3A%2F%2Fwww.example.com%2Ffile&token=***&source=x",
        "https://example.com/cb?Access_Token=***&client_secret=***&secret_key=***&token_value=***#frag",
        "--user-data-dir",
        "/tmp/token=abc",
    };

    for (size_t i = 0; i < messages.size(); ++i) {
        EXPECT_EQ(FilteredLogDest::maskSecrets(messages[i]), expected[i]);
    }
}

TEST(Global_FilteredLogDestTests, FormattingOfLoggedContainers_IsPreserved)
{
    //! [GIVEN] Arguments with secrets formatted by the logger as containers...
    const std::vector<std::string> messages {
        // QStringList, via QDebug
        R"(args: QVariant(QStringList, QList("musescore://open-file?token=abc", "--foo")))",
        R"(args: QVariant(QStringList, QList("--foo", "musescore://open-file?url=x&token=abc")))",
        // std::vector
        "args: [musescore://open-file?token=abc,--foo]",
        "args: [--foo,musescore://open-file?url=x&token=abc]",
    };

    //! [THEN] Only the values are replaced, the delimiters and the other arguments stay
    const std::vector<std::string> expected {
        R"(args: QVariant(QStringList, QList("musescore://open-file?token=***", "--foo")))",
        R"(args: QVariant(QStringList, QList("--foo", "musescore://open-file?url=x&token=***")))",
        "args: [musescore://open-file?token=***,--foo]",
        "args: [--foo,musescore://open-file?url=x&token=***]",
    };

    for (size_t i = 0; i < messages.size(); ++i) {
        EXPECT_EQ(FilteredLogDest::maskSecrets(messages[i]), expected[i]);
    }
}

TEST(Global_FilteredLogDestTests, Write_PassesMaskedMessageToWrappedDest)
{
    //! [GIVEN] A filtered destination that wraps another one
    std::string written;
    FilteredLogDest dest(new TestLogDest(written));

    //! [WHEN] A message with a secret is written
    dest.write(LogMsg(Logger::INFO, "test", Color::None, "open musescore://open-file?token=abc"));

    //! [THEN] The wrapped destination receives the message without the secret
    EXPECT_EQ(written, "open musescore://open-file?token=***");

    //! [WHEN] A message with a secret named in upper case is written
    dest.write(LogMsg(Logger::INFO, "test", Color::None, "callback https://example.com/cb?Client_SECRET=abc&x=1"));

    //! [THEN] The secret is hidden as well
    EXPECT_EQ(written, "callback https://example.com/cb?Client_SECRET=***&x=1");

    //! [WHEN] A message with parameters but without secrets is written
    dest.write(LogMsg(Logger::INFO, "test", Color::None, "settings changed: key=ui/theme, value=dark"));

    //! [THEN] The message is passed as is
    EXPECT_EQ(written, "settings changed: key=ui/theme, value=dark");
}
