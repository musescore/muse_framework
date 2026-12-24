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

#include "translation.h"

#include "types/string.h"

#ifndef NO_QT_SUPPORT
#include <QString>
#endif

namespace muse {
//! Note: in order to make the string visible for `lupdate`,
//! you must write TranslatableString(...) explicitly.
class TranslatableString
{
public:

    constexpr TranslatableString() = default;
    constexpr TranslatableString(const char* context, const char* str, const char* disambiguation = nullptr, int n = -1)
        : m_context(context), m_str(str), m_disambiguation(disambiguation), m_defaultN(n) {}

    constexpr TranslatableString(const TranslatableString& other)
        : m_context(other.m_context), m_str(other.m_str), m_disambiguation(other.m_disambiguation), m_defaultN(other.m_defaultN),
        m_data(other.m_data ? new NotConstExprData(*other.m_data) : nullptr) {}

    constexpr TranslatableString(TranslatableString&& other) noexcept
        : m_context(other.m_context), m_str(other.m_str), m_disambiguation(other.m_disambiguation), m_defaultN(other.m_defaultN),
        m_data(other.m_data)
    {
        other.m_data = nullptr;
    }

    constexpr TranslatableString& operator=(const TranslatableString& other)
    {
        if (this != &other) {
            m_context = other.m_context;
            m_str = other.m_str;
            m_disambiguation = other.m_disambiguation;
            m_defaultN = other.m_defaultN;

            NotConstExprData* newData = other.m_data ? new NotConstExprData(*other.m_data) : nullptr;
            delete m_data;
            m_data = newData;
        }
        return *this;
    }

    constexpr TranslatableString& operator=(TranslatableString&& other) noexcept
    {
        if (this != &other) {
            delete m_data;

            m_context = other.m_context;
            m_str = other.m_str;
            m_disambiguation = other.m_disambiguation;
            m_defaultN = other.m_defaultN;
            m_data = other.m_data;
            other.m_data = nullptr;
        }
        return *this;
    }

    constexpr ~TranslatableString()
    {
        delete m_data;
    }

    static TranslatableString untranslatable(const String& str)
    {
        TranslatableString ts;
        ts.data().untranslatableStr = str;
        return ts;
    }

    static TranslatableString untranslatable(const char* str)
    {
        return TranslatableString::untranslatable(String::fromUtf8(str));
    }

    constexpr bool isEmpty() const
    {
        if (m_str != nullptr && m_str[0] != '\0') {
            return false;
        }

        return m_data == nullptr || m_data->untranslatableStr.empty();
    }

    constexpr bool isTranslatable() const
    {
        return m_context && m_context[0] != '\0';
    }

    inline String untranslated() const
    {
        if (m_str != nullptr && m_str[0] != '\0') {
            return String::fromUtf8(m_str);
        }
        if (m_data) {
            return m_data->untranslatableStr;
        }
        return String();
    }

    inline String translated() const
    {
        return translated(m_defaultN);
    }

    inline String translated(int n) const
    {
        if (isEmpty()) {
            return {};
        }

        String res = isTranslatable()
                     ? translate(m_context, m_str, m_disambiguation, n)
                     : untranslated();

        if (m_data) {
            for (const auto& arg : m_data->args) {
                arg->apply(res);
            }
        }

        return res;
    }

#ifndef NO_QT_SUPPORT
    inline QString qTranslated() const
    {
        return qTranslated(m_defaultN);
    }

    inline QString qTranslated(int n) const
    {
        if (isEmpty()) {
            return {};
        }

        QString res = isTranslatable() ? qtrc(m_context, m_str, m_disambiguation, n) : untranslated().toQString();

        if (m_data) {
            for (const auto& arg : m_data->args) {
                arg->apply(res);
            }
        }

        return res;
    }

#endif

    template<typename ... Args>
    inline TranslatableString arg(const Args& ...) const;

    bool operator ==(const TranslatableString& other) const
    {
        return equalCStr(m_context, other.m_context)
               && equalCStr(m_str, other.m_str)
               && equalCStr(m_disambiguation, other.m_disambiguation)
               && m_defaultN == other.m_defaultN
               && equalData(m_data, other.m_data);
    }

    bool operator !=(const TranslatableString& other) const
    {
        return !operator==(other);
    }

private:
    struct IArg {
        virtual ~IArg() = default;

        virtual void apply(String& res) const = 0;
#ifndef NO_QT_SUPPORT
        virtual void apply(QString& res) const = 0;
#endif
    };

    template<typename ... Args>
    struct Arg;

    struct NotConstExprData {
        String untranslatableStr;
        std::vector<std::shared_ptr<const IArg> > args;
    };

    static constexpr bool equalCStr(const char* a, const char* b)
    {
        return a == b || (a && b && strcmp(a, b) == 0);
    }

    static bool equalData(const NotConstExprData* a, const NotConstExprData* b)
    {
        if (a == b) {
            return true;
        }

        const bool aEmpty = a == nullptr || (a->untranslatableStr.empty() && a->args.empty());
        const bool bEmpty = b == nullptr || (b->untranslatableStr.empty() && b->args.empty());
        if (aEmpty || bEmpty) {
            return aEmpty && bEmpty;
        }

        return a->args == b->args && a->untranslatableStr == b->untranslatableStr;
    }

    NotConstExprData& data()
    {
        if (m_data == nullptr) {
            m_data = new NotConstExprData();
        }
        return *m_data;
    }

    const char* m_context = nullptr;
    const char* m_str = nullptr;
    const char* m_disambiguation = nullptr;
    int m_defaultN = -1;
    NotConstExprData* m_data = nullptr;
};

template<typename ... Args>
struct TranslatableString::Arg : public TranslatableString::IArg
{
    std::tuple<Args...> args;

    Arg(const Args&... args)
        : args(args ...) {}

    void apply(String& res) const override
    {
        res = std::apply([&](const Args&... args) { return res.arg(makeArg(args)...); }, args);
    }

    template<typename T>
    static inline auto makeArg(const T& t)
    {
        if constexpr (std::is_same_v<T, TranslatableString>) {
            return t.translated();
        } else {
            return t;
        }
    }

#ifndef NO_QT_SUPPORT
    void apply(QString& res) const override
    {
        res = std::apply([&](const Args&... args) { return res.arg(makeQArg(args)...); }, args);
    }

    template<typename T>
    static inline auto makeQArg(const T& t)
    {
        if constexpr (std::is_same_v<T, TranslatableString>) {
            return t.qTranslated();
// *INDENT-OFF* // Uncrustify doesn't understand `else if constexpr`
        } else if constexpr (std::is_same_v<T, String>) {
// *INDENT-ON*
            return t.toQString();
        } else {
            return t;
        }
    }

#endif
};

template<typename Int>
struct TranslatableString::Arg<Int> : public TranslatableString::IArg
{
    const Int arg;

    Arg(Int arg) : arg(arg) {
    }

    void apply(String& res) const override
    {
        res = res.arg(arg);
    }

#ifndef NO_QT_SUPPORT
    void apply(QString& res) const override
    {
        res = res.arg(arg);
    }

#endif
};

template<>
struct TranslatableString::Arg<String> : public TranslatableString::IArg
{
    const String arg;

    template<typename ... T>
    Arg(const T& ... arg) : arg(arg ...) {
    }

    void apply(String& res) const override
    {
        res = res.arg(arg);
    }

#ifndef NO_QT_SUPPORT
    void apply(QString& res) const override
    {
        res = res.arg(arg.toQString());
    }

#endif
};

template<>
struct TranslatableString::Arg<TranslatableString> : public TranslatableString::IArg
{
    const TranslatableString arg;

    Arg(const TranslatableString& arg) : arg(arg) {
    }

    void apply(String& res) const override
    {
        res = res.arg(arg.translated());
    }

#ifndef NO_QT_SUPPORT
    void apply(QString& res) const override
    {
        res = res.arg(arg.qTranslated());
    }

#endif
};

template<typename ... Args>
TranslatableString TranslatableString::arg(const Args& ... args) const
{
    TranslatableString res = *this;
    res.data().args.push_back(std::make_shared<Arg<Args...> >(args ...));
    return res;
}
}
