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

#pragma once

#include <string_view>
#include <array>
#include <algorithm>
#include <type_traits>

#ifndef NO_QT_SUPPORT
#include <QVariant>
#endif

#include "global/logstream.h"
#include "global/log.h"

#include "muse_framework_config.h"

namespace muse {
struct RetCode
{
    static constexpr size_t MAX_SIZE = 80;
    static constexpr size_t MAX_LEGACY_CODE_DIGITS = 6;
    static constexpr int MAX_LEGACY_CODE = 999999;

    constexpr RetCode() = default;

    //! NOTE `code` must be in the form "module/key", "module/key/legacyCode" or "legacyCode",
    //! for example "global/not-allowed", "global/not-allowed/9" or "9".
    //! `legacyCode` is a non-negative integer with at most 6 digits.
    constexpr explicit RetCode(std::string_view code);
    constexpr RetCode(std::string_view module, std::string_view key);
    constexpr RetCode(std::string_view module, std::string_view key, int legacyCode);

    constexpr std::string_view value() const;
    constexpr std::string_view module() const;
    constexpr std::string_view key() const;

    constexpr bool isValid() const;
    constexpr bool isSuccess() const;

    constexpr explicit operator bool() const
    {
        return isSuccess();
    }

    constexpr bool operator!() const { return !isSuccess(); }

    constexpr bool operator==(const RetCode& code) const;
    constexpr bool operator!=(const RetCode& code) const { return !this->operator==(code); }
    constexpr bool operator<(const RetCode& code) const;

#ifndef NO_QT_SUPPORT
    operator QVariant() const;
    static RetCode fromQVariant(const QVariant& var);
#endif

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    //! NOTE `code` is a legacyCode. `-1` means that the code is undefined.
    constexpr RetCode(int code);

    constexpr bool operator==(const int code) const;
    constexpr bool operator!=(const int code) const { return !this->operator==(code); }

    constexpr int toInt() const { return legacyCode(); }
    constexpr operator int() const {
        return toInt();
    }

    template<typename Enum, typename = std::enable_if_t<std::is_enum_v<Enum> > >
    constexpr explicit operator Enum() const
    {
        return static_cast<Enum>(legacyCode());
    }

#endif // MUSE_MODULE_GLOBAL_RETCODE_AS_INT

private:

    constexpr void set(std::string_view module, std::string_view key);
    constexpr void set(std::string_view module, std::string_view key, int legacyCode);
    constexpr void setLegacyCode(int legacyCode);
    constexpr void setWithTrailingSlash(std::string_view module, std::string_view key);
    constexpr size_t separatorPos() const;
    constexpr size_t legacySeparatorPos() const;
    constexpr size_t findSeparator(size_t from) const;
    constexpr bool hasStringCode() const { return separatorPos() != std::string_view::npos; }
    constexpr bool hasLegacyCode() const;
    constexpr int legacyCode() const;
    static constexpr bool isValidLegacyCode(int code);
    static constexpr bool parseLegacyCode(std::string_view str, int& code);
    constexpr size_t appendLegacyCode(size_t pos, int legacyCode);

    std::array<char, MAX_SIZE> m_data {};
    size_t m_size = 0;
};

constexpr RetCode::RetCode(std::string_view code)
{
    const size_t slash = code.find('/');
    if (slash == std::string_view::npos) {
#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
        int legacyCode = 0;
        IF_ASSERT_FAILED_X(parseLegacyCode(code, legacyCode),
                           "RetCode legacyCode must be a non-negative integer with at most 6 digits") {
            return;
        }

        setLegacyCode(legacyCode);
        return;
#else
        IF_ASSERT_FAILED_X(false, "RetCode must be in the form \"module/key\" or \"module/key/legacyCode\"") {
            return;
        }
#endif
    }

    IF_ASSERT_FAILED_X(slash > 0 && slash + 1 < code.size(),
                       "RetCode must be in the form \"module/key\" or \"module/key/legacyCode\"") {
        return;
    }

    const std::string_view module = code.substr(0, slash);
    const std::string_view rest = code.substr(slash + 1);
    const size_t legacySlash = rest.find('/');
    if (legacySlash == std::string_view::npos) {
        set(module, rest);
        return;
    }

    const std::string_view key = rest.substr(0, legacySlash);
    const std::string_view legacy = rest.substr(legacySlash + 1);
    if (legacy.empty()) {
        setWithTrailingSlash(module, key);
        return;
    }

    int legacyCode = 0;
    IF_ASSERT_FAILED_X(parseLegacyCode(legacy, legacyCode),
                       "RetCode legacyCode must be a non-negative integer with at most 6 digits") {
        return;
    }

    set(module, key, legacyCode);
}

constexpr RetCode::RetCode(std::string_view module, std::string_view key)
{
    set(module, key);
}

constexpr RetCode::RetCode(std::string_view module, std::string_view key, int legacyCode)
{
    set(module, key, legacyCode);
}

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
constexpr RetCode::RetCode(int code)
{
    if (code == -1) {
        return;
    }

    IF_ASSERT_FAILED_X(isValidLegacyCode(code),
                       "RetCode legacyCode must be a non-negative integer with at most 6 digits") {
        return;
    }

    setLegacyCode(code);
}

#endif

constexpr std::string_view RetCode::value() const
{
    return std::string_view(m_data.data(), m_size);
}

constexpr std::string_view RetCode::module() const
{
    const size_t slash = separatorPos();
    if (slash == std::string_view::npos) {
        return {};
    }
    return value().substr(0, slash);
}

constexpr std::string_view RetCode::key() const
{
    const size_t slash = separatorPos();
    if (slash == std::string_view::npos) {
        return {};
    }

    const size_t legacySlash = legacySeparatorPos();
    if (legacySlash == std::string_view::npos) {
        return value().substr(slash + 1);
    }

    return value().substr(slash + 1, legacySlash - slash - 1);
}

constexpr bool RetCode::isValid() const
{
    return hasStringCode() || hasLegacyCode();
}

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
constexpr bool RetCode::operator==(const int code) const
{
    if (hasStringCode() && !hasLegacyCode()) {
        return false;
    }

    return legacyCode() == code;
}

#endif

constexpr bool RetCode::operator==(const RetCode& code) const
{
    if (hasStringCode() && code.hasStringCode()) {
        if (module() != code.module() || key() != code.key()) {
            return false;
        }
    } else if (hasStringCode() != code.hasStringCode()) {
        if (!hasLegacyCode() || !code.hasLegacyCode()) {
            return false;
        }
    }

    if (hasLegacyCode() && code.hasLegacyCode()) {
        return legacyCode() == code.legacyCode();
    }

    if (!hasStringCode() && !code.hasStringCode()) {
        return legacyCode() == code.legacyCode();
    }

    return true;
}

constexpr bool RetCode::operator<(const RetCode& code) const
{
    return value() < code.value();
}

constexpr void RetCode::set(std::string_view module, std::string_view key)
{
    IF_ASSERT_FAILED_X(!module.empty() && !key.empty(), "RetCode module and key must not be empty") {
        return;
    }
    IF_ASSERT_FAILED_X(module.find('/') == std::string_view::npos && key.find('/') == std::string_view::npos,
                       "RetCode module and key must not contain '/'") {
        return;
    }

    const size_t size = module.size() + 1 + key.size();
    IF_ASSERT_FAILED_X(size <= MAX_SIZE, "RetCode is too long") {
        return;
    }

    std::copy(module.begin(), module.end(), m_data.begin());
    m_data[module.size()] = '/';
    std::copy(key.begin(), key.end(), m_data.begin() + static_cast<std::ptrdiff_t>(module.size() + 1));
    m_size = size;
}

constexpr void RetCode::set(std::string_view module, std::string_view key, int legacyCode)
{
    IF_ASSERT_FAILED_X(isValidLegacyCode(legacyCode),
                       "RetCode legacyCode must be a non-negative integer with at most 6 digits") {
        return;
    }

    set(module, key);
    if (!hasStringCode()) {
        return;
    }

    const size_t size = appendLegacyCode(m_size, legacyCode);
    if (size == m_size) {
        m_size = 0;
        return;
    }

    m_size = size;
}

constexpr void RetCode::setLegacyCode(int legacyCode)
{
    m_size = 0;

    char digits[MAX_LEGACY_CODE_DIGITS] {};
    size_t digitCount = 0;
    unsigned int value = static_cast<unsigned int>(legacyCode);
    do {
        digits[digitCount++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value > 0);

    while (digitCount > 0) {
        m_data[m_size++] = digits[--digitCount];
    }
}

constexpr void RetCode::setWithTrailingSlash(std::string_view module, std::string_view key)
{
    set(module, key);
    if (!hasStringCode()) {
        return;
    }

    IF_ASSERT_FAILED_X(m_size + 1 <= MAX_SIZE, "RetCode is too long") {
        m_size = 0;
        return;
    }

    m_data[m_size] = '/';
    ++m_size;
}

constexpr size_t RetCode::findSeparator(size_t from) const
{
    for (size_t i = from; i < m_size; ++i) {
        if (m_data[i] == '/') {
            return i;
        }
    }
    return std::string_view::npos;
}

constexpr size_t RetCode::separatorPos() const
{
    return findSeparator(0);
}

constexpr size_t RetCode::legacySeparatorPos() const
{
    const size_t slash = separatorPos();
    if (slash == std::string_view::npos) {
        return std::string_view::npos;
    }
    return findSeparator(slash + 1);
}

constexpr bool RetCode::hasLegacyCode() const
{
    return legacyCode() >= 0;
}

constexpr int RetCode::legacyCode() const
{
#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    const std::string_view code = value();
    if (code.empty()) {
        return -1;
    }

    std::string_view legacy = code;
    if (hasStringCode()) {
        const size_t slash = legacySeparatorPos();
        if (slash == std::string_view::npos || slash + 1 >= m_size) {
            return -1;
        }
        legacy = code.substr(slash + 1);
    }

    int legacyCode = -1;
    if (!parseLegacyCode(legacy, legacyCode)) {
        return -1;
    }

    return legacyCode;
#else
    return -1;
#endif
}

constexpr bool RetCode::isValidLegacyCode(int code)
{
    return code >= 0 && code <= MAX_LEGACY_CODE;
}

constexpr bool RetCode::parseLegacyCode(std::string_view str, int& code)
{
    if (str.empty() || str.size() > MAX_LEGACY_CODE_DIGITS) {
        return false;
    }

    int value = 0;
    for (char ch : str) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        value = value * 10 + (ch - '0');
    }

    code = value;
    return true;
}

constexpr size_t RetCode::appendLegacyCode(size_t pos, int legacyCode)
{
    char digits[MAX_LEGACY_CODE_DIGITS] {};
    size_t digitCount = 0;
    unsigned int value = static_cast<unsigned int>(legacyCode);
    do {
        digits[digitCount++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value > 0);

    const size_t size = pos + 1 + digitCount;
    IF_ASSERT_FAILED_X(size <= MAX_SIZE, "RetCode is too long") {
        return pos;
    }

    m_data[pos++] = '/';
    while (digitCount > 0) {
        m_data[pos++] = digits[--digitCount];
    }

    return pos;
}

// Standard codes

inline constexpr RetCode UndefinedCode;
inline constexpr RetCode SuccessCode("global", "success", 0);
inline constexpr RetCode UnknownErrorCode("global", "unknown-error", 1);
inline constexpr RetCode CancelCode("global", "cancel", 3);
inline constexpr RetCode NotSupportedCode("global", "not-supported", 4);
inline constexpr RetCode NotImplementedCode("global", "not-implemented", 5);
inline constexpr RetCode BadDataCode("global", "bad-data", 6);
inline constexpr RetCode BadArgsCode("global", "bad-args", 7);
inline constexpr RetCode BusyCode("global", "busy", 8);
inline constexpr RetCode NotAllowedCode("global", "not-allowed", 9);
inline constexpr RetCode InternalErrorCode("global", "internal-error", 21);

constexpr bool RetCode::isSuccess() const
{
    if (hasStringCode()) {
        return key() == SuccessCode.key();
    }

    return legacyCode() == 0;
}
}

inline muse::logger::Stream& operator<<(muse::logger::Stream& s, const muse::RetCode& code)
{
    s << code.value();
    return s;
}
