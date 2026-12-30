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

#pragma once

#include <string>
#include <map>
#include <any>
#include <type_traits>

#ifndef NO_QT_SUPPORT
#include <QString>
#endif

#include "retcode.h"

#include "global/logstream.h"
#include "global/log.h"

#include "muse_framework_config.h"

namespace muse {
class Ret
{
public:
    constexpr Ret() = default;
    constexpr Ret(const RetCode& c)
        : m_code(c) {}
    constexpr Ret(const RetCode& c, std::string text)
        : m_code(c), m_text(std::move(text)) {}

    constexpr Ret(const Ret& other)
        : m_code(other.m_code), m_text(other.m_text),
        m_notconst(other.m_notconst ? new NotConstExprData(*other.m_notconst) : nullptr) {}

    constexpr Ret(Ret&& other) noexcept
        : m_code(other.m_code), m_text(std::move(other.m_text)), m_notconst(other.m_notconst)
    {
        other.m_notconst = nullptr;
    }

    constexpr Ret& operator=(const Ret& other)
    {
        if (this != &other) {
            m_code = other.m_code;
            m_text = other.m_text;

            NotConstExprData* newData = other.m_notconst ? new NotConstExprData(*other.m_notconst) : nullptr;
            delete m_notconst;
            m_notconst = newData;
        }
        return *this;
    }

    constexpr Ret& operator=(Ret&& other) noexcept
    {
        if (this != &other) {
            delete m_notconst;

            m_code = other.m_code;
            m_text = std::move(other.m_text);
            m_notconst = other.m_notconst;
            other.m_notconst = nullptr;
        }
        return *this;
    }

    constexpr ~Ret()
    {
        delete m_notconst;
    }

    void setCode(const RetCode& c);
    constexpr RetCode code() const { return m_code; }
    constexpr bool valid() const { return m_code.isValid(); }
    constexpr bool success() const { return m_code.isSuccess(); }
    void setText(const std::string& s);
    const std::string& text() const;

    void setData(const std::string& key, const std::any& val);
    template<typename DataType>
    DataType data(const std::string& key, const DataType& defaultValue) const;

    constexpr operator bool() const
    {
        return success();
    }

    constexpr bool operator!() const { return !success(); }

    std::string toString() const;

    // -- deprecated --
    //[[deprecated]]
    Ret(bool arg);
    //[[deprecated]]
    inline Ret& operator=(bool arg) { m_code = arg ? SuccessCode : UnknownErrorCode; return *this; }
    // ---------------

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    enum class Code {
        Undefined       = -1,
        Ok              = 0,
        UnknownError    = 1,

        // not error, just codes
        Cancel          = 3,  // abort by user

        NotSupported    = 4,
        NotImplemented  = 5,
        NotAllowed      = 9,

        BadData         = 6,
        BadArgs         = 7,
        Busy            = 8,

        // Global errors
        GlobalFirst     = 20,
        InternalError   = 21,
        GlobalLast      = 99,

        UiFirst         = 100,
        UiLast          = 199,

        ExtensionsFirst = 200,
        ExtensionsLast  = 299,

        AudioFirst      = 300,
        AudioLast       = 399,

        SystemFirst     = 400,
        SystemLast      = 499,

        NetworkFirst    = 500,
        NetworkLast     = 599,

        MidiFirst       = 600,
        MidiLast        = 699,

        LanguagesFirst  = 700,
        LanguagesLast   = 799,

        NotationFirst   = 1000,
        NotationLast    = 1299,

        ConverterFirst  = 1300,
        ConverterLast   = 1399,

        VstFirst        = 1400,
        VstLast         = 1499,

        WorkspaceFirst  = 1500,
        WorkspaceLast   = 1599,

        LearnFirst      = 1600,
        LearnLast       = 1699,

        UpdateFirst  = 1700,
        UpdateLast   = 1799,

        CloudFirst   = 1800,
        CloudLast    = 1899,

        EngravingFirst  = 2000,
        EngravingLast   = 2999,

        ProjectFirst  = 3000,
        ProjectLast   = 3999,

        DiagnosticsFirst = 4000,
        DiagnosticsLast = 4999,

        MuseSoundsFirst = 5000,
        MuseSoundsLast = 5999
    };

    constexpr explicit Ret(int c)
        : m_code(RetCode(c)) {}
    constexpr explicit Ret(Code c)
        : m_code(RetCode(static_cast<int>(c))) {}
    explicit Ret(const int& c, const std::string& text);

    inline Ret& operator=(int c) { m_code = c; return *this; }
#endif // MUSE_MODULE_GLOBAL_RETCODE_AS_INT

private:
    struct NotConstExprData {
        std::map<std::string, std::any> data;
    };

    NotConstExprData& notconst()
    {
        if (m_notconst == nullptr) {
            m_notconst = new NotConstExprData();
        }
        return *m_notconst;
    }

    const std::any* findData(const std::string& key) const;

    RetCode m_code;
    std::string m_text;
    NotConstExprData* m_notconst = nullptr;
};

template<typename DataType>
DataType Ret::data(const std::string& key, const DataType& defaultValue) const
{
    static_assert(!std::is_reference_v<DataType>, "DataType must not be a reference");
    static_assert(!std::is_pointer_v<DataType>, "DataType must not be a pointer");

    const std::any* value = findData(key);
    if (value == nullptr) {
        return defaultValue;
    }

    if (value->type() == typeid(DataType)) {
        try
        {
            return std::any_cast<DataType>(*value);
        }
        catch (const std::bad_any_cast& e)
        {
            IF_ASSERT_FAILED_X(false, "Ret::data<" + std::string(typeid(DataType).name())
                               + ">: bad_any_cast for key '" + key + "': " + e.what()) {
                return defaultValue;
            }
        }
    }
    IF_ASSERT_FAILED_X(false, "Ret::data<" + std::string(typeid(DataType).name())
                       + ">: type mismatch for key '" + key
                       + "', stored type is " + value->type().name())
    {
        return defaultValue;
    }
}

inline muse::Ret make_ok()
{
    return Ret(SuccessCode);
}

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
inline muse::Ret make_ret(Ret::Code e)
{
    return Ret(static_cast<int>(e));
}

inline muse::Ret make_ret(Ret::Code e, const std::string& text)
{
    return Ret(static_cast<int>(e), text);
}

inline muse::Ret make_ret(Ret::Code e, const char* text)
{
    return Ret(static_cast<int>(e), std::string(text));
}

inline muse::Ret make_ret(int e, const std::string& text)
{
    return Ret(e, text);
}

#ifndef NO_QT_SUPPORT
inline muse::Ret make_ret(Ret::Code e, const QString& text)
{
    return Ret(static_cast<int>(e), text.toStdString());
}

#endif

inline bool check_ret(const Ret& r, Ret::Code c)
{
    return r.code() == RetCode(int(c));
}

#endif // MUSE_MODULE_GLOBAL_RETCODE_AS_INT

inline muse::Ret make_ret(const RetCode& code, std::string text)
{
    return Ret(code, std::move(text));
}
}

inline muse::logger::Stream& operator<<(muse::logger::Stream& s, const muse::Ret& r)
{
    s << r.toString();
    return s;
}
