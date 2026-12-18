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
#include "filteredlogdest.h"

#include <algorithm>
#include <cctype>
#include <regex>
#include <string_view>

using namespace muse::logger;

static bool containsIgnoreCase(const std::string& str, std::string_view lowerSub)
{
    auto it = std::search(str.begin(), str.end(), lowerSub.begin(), lowerSub.end(), [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == b;
    });

    return it != str.end();
}

//! NOTE A secret is a value of a url parameter named like token or secret,
//! so the regex is needed only for the messages that have both '=' and such a name
static bool mayHaveSecret(const std::string& message)
{
    if (message.find('=') == std::string::npos) {
        return false;
    }

    return containsIgnoreCase(message, "token") || containsIgnoreCase(message, "secret");
}

FilteredLogDest::FilteredLogDest(LogDest* dest)
    : LogDest(dest->layout()), m_dest(dest)
{
}

std::string FilteredLogDest::name() const
{
    return "FilteredLogDest(" + m_dest->name() + ")";
}

void FilteredLogDest::write(const LogMsg& logMsg)
{
    if (!mayHaveSecret(logMsg.message)) {
        m_dest->write(logMsg);
        return;
    }

    LogMsg filtered = logMsg;
    filtered.message = maskSecrets(logMsg.message);
    m_dest->write(filtered);
}

std::string FilteredLogDest::maskSecrets(const std::string& message)
{
    //! NOTE e.g. token, access_token, client_secret, secret_key
    //! The value ends before the characters the logger uses to format containers (quotes, commas, brackets),
    //! they don't appear in tokens and must be percent-encoded in urls (except ' , ; ( ) that are just unusual there)
    static const std::regex secretParamRe(R"(([?&][\w.-]*(?:token|secret)[\w.-]*=)[^&#\s"',;()\[\]<>\\]*)", std::regex::icase);

    return std::regex_replace(message, secretParamRe, "$1***");
}
