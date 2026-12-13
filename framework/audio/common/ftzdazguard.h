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

// Local helper macros: they are #undef'd at the end of this header so they don't leak into includers.
#if (defined(__x86_64__) || defined(_M_X64) || (defined(__i386__) && defined(__SSE__)) || defined(_M_IX86))
    #include <xmmintrin.h> // FTZ (_MM_FLUSH_ZERO_ON)
    #include <pmmintrin.h> // DAZ (_MM_DENORMALS_ZERO_ON)
    #define MUSE_FTZDAZ_X86 1
#elif (defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__)))
    #define MUSE_FTZDAZ_ARM64 1
#elif (defined(__arm__) && defined(__ARM_FP) && (defined(__GNUC__) || defined(__clang__)))
    #define MUSE_FTZDAZ_ARM32 1
#endif
// Any other target (e.g. MSVC on ARM, WASM) compiles to a no-op guard.

namespace muse::audio {
//! Turns on flush-to-zero (and denormals-are-zero where the CPU has a separate bit for it)
//! for the current thread, and restores the previous FPU mode when it goes out of scope.
//! Without it, a decaying signal (e.g. a reverb tail after playback stops) ends up in denormal
//! floats, which the CPU processes many times slower than normal ones.
//! The FPU mode is per thread: put one at the top of every audio callback / worker thread.
class FtzDazGuard
{
public:
    FtzDazGuard() noexcept
    {
#if defined(MUSE_FTZDAZ_X86)
        m_savedState = _mm_getcsr();
        _mm_setcsr(m_savedState | _MM_FLUSH_ZERO_ON | _MM_DENORMALS_ZERO_ON);
#elif defined(MUSE_FTZDAZ_ARM64)
        // FPCR bit 24 (FZ) flushes both denormal inputs and outputs for single/double precision.
        asm volatile ("mrs %0, fpcr" : "=r" (m_savedState));
        const uint64_t newState = m_savedState | (uint64_t(1) << 24);
        asm volatile ("msr fpcr, %0" : : "r" (newState));
#elif defined(MUSE_FTZDAZ_ARM32)
        // FPSCR bit 24 (FZ) flushes both denormal inputs and outputs.
        asm volatile ("vmrs %0, fpscr" : "=r" (m_savedState));
        const uint32_t newState = m_savedState | (uint32_t(1) << 24);
        asm volatile ("vmsr fpscr, %0" : : "r" (newState));
#endif
    }

    ~FtzDazGuard() noexcept
    {
#if defined(MUSE_FTZDAZ_X86)
        _mm_setcsr(m_savedState);
#elif defined(MUSE_FTZDAZ_ARM64)
        asm volatile ("msr fpcr, %0" : : "r" (m_savedState));
#elif defined(MUSE_FTZDAZ_ARM32)
        asm volatile ("vmsr fpscr, %0" : : "r" (m_savedState));
#endif
    }

    FtzDazGuard(const FtzDazGuard&) = delete;
    FtzDazGuard& operator=(const FtzDazGuard&) = delete;

private:
#if defined(MUSE_FTZDAZ_X86)
    unsigned int m_savedState = 0;
#elif defined(MUSE_FTZDAZ_ARM64)
    uint64_t m_savedState = 0;
#elif defined(MUSE_FTZDAZ_ARM32)
    uint32_t m_savedState = 0;
#endif
};
}

#undef MUSE_FTZDAZ_X86
#undef MUSE_FTZDAZ_ARM64
#undef MUSE_FTZDAZ_ARM32
