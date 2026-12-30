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

#include <cstdint>

#if defined(__SSE2__) || defined(_M_AMD64) || defined(_M_X64)
#define MUSE_DENORMALS_X86
#include <xmmintrin.h>
#elif defined(_MSC_VER) && defined(_M_ARM64)
#define MUSE_DENORMALS_MSVC_ARM64
#include <float.h>
#elif defined(__arm64__) || defined(__aarch64__)
#define MUSE_DENORMALS_ARM64
#elif defined(__arm__) && defined(__ARM_FP)
#define MUSE_DENORMALS_ARM32
#endif

namespace muse::audio {
//! NOTE Enables flush-to-zero / denormals-are-zero for the calling thread and restores
//! the previous mode on destruction, so decaying tails (reverb, filters) don't hit slow denormal math
//! Common practice in audio engines, see JUCE's ScopedNoDenormals
class DenormalsGuard
{
public:
    DenormalsGuard() noexcept
        : m_savedState(fpState())
    {
        setFpState((m_savedState & ~FLUSH_DENORMALS_MASK) | FLUSH_DENORMALS_BITS);
    }

    ~DenormalsGuard() noexcept
    {
        setFpState(m_savedState);
    }

    DenormalsGuard(const DenormalsGuard&) = delete;
    DenormalsGuard& operator=(const DenormalsGuard&) = delete;

private:
#if defined(MUSE_DENORMALS_X86)
    using FpState = unsigned int;
    static constexpr FpState FLUSH_DENORMALS_MASK = 0x8040;
    static constexpr FpState FLUSH_DENORMALS_BITS = 0x8040;

    static FpState fpState() { return _mm_getcsr(); }
    static void setFpState(FpState state) { _mm_setcsr(state); }
#elif defined(MUSE_DENORMALS_MSVC_ARM64)
    using FpState = unsigned int;
    static constexpr FpState FLUSH_DENORMALS_MASK = _MCW_DN;
    static constexpr FpState FLUSH_DENORMALS_BITS = _DN_FLUSH;

    static FpState fpState() { return _control87(0, 0); }
    static void setFpState(FpState state) { _control87(state, _MCW_DN); }
#elif defined(MUSE_DENORMALS_ARM64)
    using FpState = uint64_t;
    static constexpr FpState FLUSH_DENORMALS_MASK = FpState(1) << 24;
    static constexpr FpState FLUSH_DENORMALS_BITS = FpState(1) << 24;

    static FpState fpState()
    {
        FpState state = 0;
        asm volatile ("mrs %0, fpcr" : "=r" (state));
        return state;
    }

    static void setFpState(FpState state) { asm volatile ("msr fpcr, %0" : : "r" (state)); }
#elif defined(MUSE_DENORMALS_ARM32)
    using FpState = uint32_t;
    static constexpr FpState FLUSH_DENORMALS_MASK = FpState(1) << 24;
    static constexpr FpState FLUSH_DENORMALS_BITS = FpState(1) << 24;

    static FpState fpState()
    {
        FpState state = 0;
        asm volatile ("vmrs %0, fpscr" : "=r" (state));
        return state;
    }

    static void setFpState(FpState state) { asm volatile ("vmsr fpscr, %0" : : "r" (state)); }
#else
    using FpState = unsigned int;
    static constexpr FpState FLUSH_DENORMALS_MASK = 0;
    static constexpr FpState FLUSH_DENORMALS_BITS = 0;

    static FpState fpState() { return 0; }
    static void setFpState(FpState) {}
#endif

    FpState m_savedState = 0;
};
}

#undef MUSE_DENORMALS_X86
#undef MUSE_DENORMALS_MSVC_ARM64
#undef MUSE_DENORMALS_ARM64
#undef MUSE_DENORMALS_ARM32
