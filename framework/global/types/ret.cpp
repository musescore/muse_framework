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

#ifndef NO_QT_SUPPORT
RetCode::operator QVariant() const
{
    return QVariant::fromValue(QString::fromUtf8(value().data(), static_cast<int>(value().size())));
}

RetCode RetCode::fromQVariant(const QVariant& var)
{
    if (var.typeId() == QMetaType::QString) {
        const QByteArray utf8 = var.toString().toUtf8();
        const std::string_view str(utf8.constData(), static_cast<size_t>(utf8.size()));
        if (!str.empty()) {
            return RetCode(str);
        }
        return RetCode();
    }

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    if (var.canConvert<int>()) {
        return RetCode(var.toInt());
    }
#endif
    return RetCode();
}

#endif

Ret::Ret(bool arg)
    : m_code(arg ? OkCode : UnknownErrorCode)
{}

Ret::Ret(const RetCode& c, const std::string& text)
    : m_code(c), m_text(TranslatableString::untranslatable(String::fromStdString(text)))
{}

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
Ret::Ret(const int& c, const std::string& text)
    : m_code(RetCode(c)), m_text(TranslatableString::untranslatable(String::fromStdString(text)))
{}
#endif // MUSE_MODULE_GLOBAL_RETCODE_AS_INT

void Ret::setCode(const RetCode& c)
{
    m_code = RetCode(c);
}

void Ret::setText(const std::string& s)
{
    m_text = TranslatableString::untranslatable(String::fromStdString(s));
}

std::string Ret::text() const
{
    return m_text.untranslated().toStdString();
}

void Ret::setText(const TranslatableString& s)
{
    m_text = s;
}

const TranslatableString& Ret::translatableText() const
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
    return "[" + std::string(m_code.value()) + "] " + m_text.untranslated().toStdString();
}
