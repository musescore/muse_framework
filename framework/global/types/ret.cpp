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

#include "ret.h"

using namespace muse;

Ret::Ret(bool arg)
    : m_code(arg ? SuccessCode : UnknownErrorCode)
{}

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
Ret::Ret(const int& c, const std::string& text)
    : m_code(RetCode(c)), m_text(text)
{}
#endif // MUSE_MODULE_GLOBAL_RETCODE_AS_INT

void Ret::setCode(const RetCode& c)
{
    m_code = RetCode(c);
}

void Ret::setText(const std::string& s)
{
    m_text = s;
}

const std::string& Ret::text() const
{
    return m_text;
}

void Ret::setData(const std::string& key, const std::any& val)
{
    notconst().data[key] = val;
}

const std::any* Ret::findData(const std::string& key) const
{
    if (m_notconst == nullptr) {
        return nullptr;
    }

    const auto it = m_notconst->data.find(key);
    if (it == m_notconst->data.end()) {
        return nullptr;
    }

    return &it->second;
}

std::string Ret::toString() const
{
    return "[" + std::string(m_code.value()) + "] " + m_text;
}
