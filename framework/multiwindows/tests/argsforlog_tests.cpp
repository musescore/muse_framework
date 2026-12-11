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

#include "multiwindows/internal/argsforlog.h"

using namespace muse::mi;

TEST(MultiWindows_ArgsForLogTests, SecretsOfADeepLink_AreHidden)
{
    //! [GIVEN] Launch arguments with a deep link that carries secrets...
    const QStringList args {
        "musescore://open-file?url=https%3A%2F%2Fwww.example.com%2Ffile&token=abc.DEF-123&source=x",
        "https://example.com/cb?Access_Token=abc&client_secret=def#frag",
        "--user-data-dir",
        "/tmp/token=abc",
    };

    //! [THEN] Only the values of the secret parameters are replaced
    const QStringList expected {
        "musescore://open-file?url=https%3A%2F%2Fwww.example.com%2Ffile&token=***&source=x",
        "https://example.com/cb?Access_Token=***&client_secret=***#frag",
        "--user-data-dir",
        "/tmp/token=abc",
    };

    EXPECT_EQ(argsForLog(args), expected);
}
