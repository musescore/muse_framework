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
#include "masksecrets.h"

#include <regex>

std::vector<std::string> muse::mi::maskSecrets(const std::vector<std::string>& args)
{
    //! NOTE e.g. token, access_token, client_secret, secret_key
    static const std::regex secretParamRe(R"(([?&][\w.-]*(?:token|secret)[\w.-]*=)[^&#\s]*)", std::regex::icase);

    std::vector<std::string> result;
    result.reserve(args.size());

    for (const std::string& arg : args) {
        result.push_back(std::regex_replace(arg, secretParamRe, "$1***"));
    }

    return result;
}
