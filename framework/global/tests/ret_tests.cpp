/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include <map>
#include <string>
#include "types/ret.h"

#include "deathtest.h"

using namespace muse;

class Global_RetTests : public ::testing::Test
{
public:
    enum class StatusCode {
        OK, Error, Unknown
    };
};

// === Valid Retrieval ===

TEST(Global_RetTests, Data_KeyExistsWithMatchingType_ReturnsStoredValue)
{
    Ret ret;
    ret.setData("title", std::string("My Title"));
    const auto result = ret.data<std::string>("title", std::string("Default title"));
    EXPECT_EQ(result, "My Title");
}

TEST(Global_RetTests, Data_KeyExistsWithMatchingIntType_ReturnsStoredValue)
{
    Ret ret;
    ret.setData("answer", 42);
    const auto result = ret.data<int>("answer", 0);
    EXPECT_EQ(result, 42);
}

// === Key Not Found ===

TEST(Global_RetTests, Data_KeyNotFound_ReturnsDefault)
{
    const Ret ret;
    const auto result = ret.data<std::string>("missing", std::string("fallback"));
    EXPECT_EQ(result, "fallback");
}

// === Type Mismatch ===

TEST(Global_RetTests, Data_KeyExistsButTypeMismatch_AssertsAndReturnsDefault)
{
    Ret ret;
    ret.setData("answer", 42); // int stored, but requesting as string
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const auto result = ret.data<std::string>("answer", std::string("0"));
        EXPECT_EQ(result, std::string("0"));
    }, ".*Assertion.*failed");
}

// The bad_any_cast fallback in Ret::data() is not tested: the type check before the cast makes it unreachable

// === Enum Class Support ===

TEST(Global_RetTests, Data_EnumClass_ReturnsStoredValue)
{
    Ret ret;
    ret.setData("status", Global_RetTests::StatusCode::OK);
    const auto result = ret.data<Global_RetTests::StatusCode>("status", Global_RetTests::StatusCode::Unknown);
    EXPECT_EQ(result, Global_RetTests::StatusCode::OK);
}

TEST(Global_RetTests, Data_EnumClassKeyNotFound_ReturnsDefault)
{
    const Ret ret;
    const auto result = ret.data<Global_RetTests::StatusCode>("missing", Global_RetTests::StatusCode::Unknown);
    EXPECT_EQ(result, Global_RetTests::StatusCode::Unknown);
}

// === RetCode ===

TEST(Global_RetTests, Ret_CopyAndDataAreIndependent)
{
    Ret original(SuccessCode);
    original.setData("answer", 42);

    Ret copy = original;
    copy.setData("answer", 7);

    EXPECT_EQ(original.data<int>("answer", 0), 42);
    EXPECT_EQ(copy.data<int>("answer", 0), 7);
}

TEST(Global_RetTests, RetCode_Constexpr_CanBeUsedInConstantExpression)
{
    constexpr RetCode code("playback", "notinited");
    static_assert(code.isValid());
    static_assert(!code.isSuccess());
    static_assert(code.module() == "playback");
    static_assert(code.key() == "notinited");
    static_assert(code.value() == "playback/notinited");
    static_assert(SuccessCode.isSuccess());
    static_assert(SuccessCode == RetCode("global", "success"));
    static_assert(SuccessCode.value() == "global/success/0");
    static_assert(RetCode("global/success/0") == SuccessCode);
    static_assert(RetCode("global", "cancel") < RetCode("global", "success"));
#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    static_assert(SuccessCode == 0);
    static_assert(RetCode("playback/notinited/9") == 9);
    static_assert(RetCode(9).value() == "9");
    static_assert(RetCode().value().empty());
    static_assert(RetCode().toInt() == -1);
    static_assert(RetCode(-1).value().empty());
    static_assert(RetCode(-1).toInt() == -1);
    static_assert(CancelCode == 3);
#endif
}

TEST(Global_RetTests, RetCode_Default_IsInvalid)
{
    const RetCode code;
    EXPECT_FALSE(code.isValid());
    EXPECT_FALSE(code.isSuccess());
    EXPECT_TRUE(code.value().empty());
    EXPECT_TRUE(code.module().empty());
    EXPECT_TRUE(code.key().empty());
#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    EXPECT_EQ(code.toInt(), -1);
#endif
}

TEST(Global_RetTests, RetCode_FromModuleAndKey_StoresParts)
{
    const RetCode code("playback", "notinited");

    EXPECT_TRUE(code.isValid());
    EXPECT_FALSE(code.isSuccess());
    EXPECT_EQ(code.module(), "playback");
    EXPECT_EQ(code.key(), "notinited");
    EXPECT_EQ(code.value(), "playback/notinited");
}

TEST(Global_RetTests, RetCode_FromCombinedString_StoresParts)
{
    const RetCode code("playback/notinited");

    EXPECT_TRUE(code.isValid());
    EXPECT_EQ(code.module(), "playback");
    EXPECT_EQ(code.key(), "notinited");
    EXPECT_EQ(code.value(), "playback/notinited");
}

TEST(Global_RetTests, RetCode_FromFullCode_StoresParts)
{
    const RetCode code("playback/notinited/9");

    EXPECT_TRUE(code.isValid());
    EXPECT_EQ(code.module(), "playback");
    EXPECT_EQ(code.key(), "notinited");
    EXPECT_EQ(code.value(), "playback/notinited/9");
#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    EXPECT_EQ(code.toInt(), 9);
#endif
}

TEST(Global_RetTests, RetCode_FromFullCodeWithTrailingSlash_StoresParts)
{
    const RetCode code("playback/notinited/");

    EXPECT_TRUE(code.isValid());
    EXPECT_EQ(code.module(), "playback");
    EXPECT_EQ(code.key(), "notinited");
    EXPECT_EQ(code.value(), "playback/notinited/");
}

TEST(Global_RetTests, RetCode_LegacyCode_SixDigits_AreAccepted)
{
    const RetCode code("playback/notinited/999999");

    EXPECT_TRUE(code.isValid());
    EXPECT_EQ(code.value(), "playback/notinited/999999");
#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    EXPECT_EQ(code.toInt(), 999999);
#endif
}

TEST(Global_RetTests, RetCode_LegacyCode_Negative_AssertsAndIsInvalid)
{
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("playback/notinited/-1");
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");

    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("-1");
        EXPECT_FALSE(code.isValid());
        EXPECT_TRUE(code.value().empty());
    }, ".*Assertion.*failed");

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("playback", "notinited", -1);
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");
#endif
}

TEST(Global_RetTests, RetCode_LegacyCode_MoreThanSixDigits_AssertsAndIsInvalid)
{
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("playback/notinited/1000000");
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("playback", "notinited", 1000000);
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");
#endif
}

TEST(Global_RetTests, RetCode_IsSuccess)
{
    const RetCode code("global", "success");

    EXPECT_TRUE(code.isValid());
    EXPECT_TRUE(code.isSuccess());
}

TEST(Global_RetTests, RetCode_SameModuleAndKey_AreEqual)
{
    const RetCode first("playback", "notinited");
    const RetCode second("playback/notinited");
    const RetCode other("playback", "busy");

    EXPECT_EQ(first, second);
    EXPECT_NE(first, other);
}

TEST(Global_RetTests, RetCode_Equality_IgnoresMissingLegacyCode)
{
    const RetCode full("playback/notinited/9");
    const RetCode sameFull("playback", "notinited", 9);
    const RetCode withoutLegacy("playback/notinited");
    const RetCode trailingSlash("playback/notinited/");
    const RetCode otherLegacy("playback/notinited/8");

    EXPECT_EQ(full, sameFull);
    EXPECT_EQ(full, withoutLegacy);
    EXPECT_EQ(trailingSlash, full);
    EXPECT_NE(full, otherLegacy);
}

TEST(Global_RetTests, RetCode_Copy_KeepsValue)
{
    const RetCode original("playback", "notinited");
    const RetCode copied = original;

    EXPECT_EQ(copied, original);
    EXPECT_EQ(copied.module(), "playback");
    EXPECT_EQ(copied.key(), "notinited");
    EXPECT_EQ(copied.value(), "playback/notinited");
}

TEST(Global_RetTests, RetCode_CanBeUsedAsStdMapKey)
{
    std::map<RetCode, std::string> texts;
    texts[SuccessCode] = "success";
    texts[NotAllowedCode] = "not-allowed";
    texts[RetCode("playback", "notinited")] = "notinited";

    EXPECT_EQ(texts.size(), 3u);
    EXPECT_EQ(texts.at(SuccessCode), "success");
    EXPECT_EQ(texts.at(NotAllowedCode), "not-allowed");
    EXPECT_EQ(texts.at(RetCode("playback/notinited")), "notinited");
    EXPECT_EQ(texts.find(UnknownErrorCode), texts.end());

    texts[SuccessCode] = "ok";
    EXPECT_EQ(texts.size(), 3u);
    EXPECT_EQ(texts.at(SuccessCode), "ok");
}

TEST(Global_RetTests, RetCode_MaxSize_IsAccepted)
{
    const std::string module(39, 'a');
    const std::string key(40, 'b');
    ASSERT_EQ(module.size() + 1 + key.size(), RetCode::MAX_SIZE);

    const RetCode code(module, key);

    EXPECT_TRUE(code.isValid());
    EXPECT_EQ(code.module(), module);
    EXPECT_EQ(code.key(), key);
    EXPECT_EQ(code.value().size(), RetCode::MAX_SIZE);
}

TEST(Global_RetTests, RetCode_TooLong_AssertsAndIsInvalid)
{
    const std::string module(40, 'a');
    const std::string key(40, 'b');
    ASSERT_GT(module.size() + 1 + key.size(), RetCode::MAX_SIZE);

    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code(module, key);
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");
}

TEST(Global_RetTests, RetCode_MissingSeparator_AssertsAndIsInvalid)
{
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("playback");
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");
}

TEST(Global_RetTests, RetCode_EmptyModuleOrKey_AssertsAndIsInvalid)
{
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode emptyModule("", "notinited");
        EXPECT_FALSE(emptyModule.isValid());
    }, ".*Assertion.*failed");

    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode emptyKey("playback", "");
        EXPECT_FALSE(emptyKey.isValid());
    }, ".*Assertion.*failed");
}

TEST(Global_RetTests, RetCode_SlashInsidePart_AssertsAndIsInvalid)
{
    EXPECT_DEBUG_DEATH({
        muse::testing::exitOnAbortInDebug();
        const RetCode code("play/back", "notinited");
        EXPECT_FALSE(code.isValid());
    }, ".*Assertion.*failed");
}

#ifndef NO_QT_SUPPORT
TEST(Global_RetTests, RetCode_QVariant_RoundTripString)
{
    const RetCode original("playback", "notinited");
    const RetCode restored = RetCode::fromQVariant(original);

    EXPECT_EQ(restored, original);
    EXPECT_EQ(restored.value(), "playback/notinited");
}
#endif

#ifdef MUSE_MODULE_GLOBAL_RETCODE_AS_INT
TEST(Global_RetTests, RetCode_FromInt_KeepsIntegerCode)
{
    const RetCode code(9);

    EXPECT_TRUE(code.isValid());
    EXPECT_FALSE(code.isSuccess());
    EXPECT_EQ(code.toInt(), 9);
    EXPECT_EQ(static_cast<int>(code), 9);
    EXPECT_EQ(code.value(), "9");
    EXPECT_EQ(code, 9);
    EXPECT_EQ(code, RetCode(9));
    EXPECT_EQ(RetCode("9"), code);
}

TEST(Global_RetTests, RetCode_IntZero_IsSuccess)
{
    const RetCode code(0);

    EXPECT_TRUE(code.isValid());
    EXPECT_TRUE(code.isSuccess());
}

TEST(Global_RetTests, RetCode_FromInt_Undefined_IsInvalid)
{
    const RetCode code(-1);

    EXPECT_FALSE(code.isValid());
    EXPECT_EQ(code.toInt(), -1);
    EXPECT_TRUE(code.value().empty());
}

TEST(Global_RetTests, RetCode_IntAndString_AreNotEqual)
{
    const RetCode legacyCode(9);
    const RetCode stringCode("playback", "notinited");

    EXPECT_NE(legacyCode, stringCode);
    EXPECT_NE(stringCode, 9);
    EXPECT_EQ(legacyCode, RetCode("playback/notinited/9"));
    EXPECT_EQ(legacyCode.toInt(), RetCode("playback/notinited/9").toInt());
}

TEST(Global_RetTests, RetCode_FullCode_EqualsLegacyInt)
{
    const RetCode full("playback/notinited/9");

    EXPECT_EQ(full, 9);
    EXPECT_EQ(full, RetCode(9));
    EXPECT_EQ(full.toInt(), 9);
    EXPECT_NE(full, 8);
    EXPECT_EQ(SuccessCode, 0);
    EXPECT_EQ(SuccessCode, RetCode(0));
    EXPECT_EQ(CancelCode, 3);
    EXPECT_EQ(CancelCode, RetCode(3));
    EXPECT_NE(RetCode("playback/notinited"), 9);
    EXPECT_NE(RetCode("playback/notinited/"), 9);
}

#ifndef NO_QT_SUPPORT
TEST(Global_RetTests, RetCode_QVariant_RoundTripInt)
{
    const RetCode original(9);
    const RetCode restored = RetCode::fromQVariant(original);

    EXPECT_EQ(restored, original);
    EXPECT_EQ(restored.toInt(), 9);
}
#endif
#endif // MUSE_MODULE_GLOBAL_RETCODE_AS_INT
