/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2021 Pavel Butsykin
 */
#ifndef __CNES_VIDEO_HELPERS_H_
#define __CNES_VIDEO_HELPERS_H_

#if CNES_SIMD && (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>

static inline __attribute__((target("avx512f,avx512bw")))
void FrameToRGB565Avx512(uint16_t* rgb, const uint8_t* frame, const uint16_t* palette)
{
    const __m512i low = _mm512_loadu_si512(palette);
    const __m512i high = _mm512_loadu_si512(palette + 32);

    for (size_t i = VIDEO_FRAME_WIDTH * VIDEO_FRAME_HEIGHT; i; ) {
        i -= 32;
        const __m256i bytes = _mm256_loadu_si256((const __m256i*)(frame + i));
        const __m512i indices = _mm512_cvtepu8_epi16(bytes);
        _mm512_storeu_si512(rgb + i, _mm512_permutex2var_epi16(low, indices, high));
    }
}
#endif

#if CNES_SIMD && defined(__aarch64__)
#include <arm_neon.h>

static inline void FrameToRGB565Neon(uint16_t* rgb, const uint8_t* frame, const uint16_t* palette)
{
    const uint8_t* entries = (const uint8_t*)palette;
    const uint8x16x2_t p0 = vld2q_u8(entries), p1 = vld2q_u8(entries + 32),
                       p2 = vld2q_u8(entries + 64), p3 = vld2q_u8(entries + 96);
    const uint8x16x4_t low  = { { p0.val[0], p1.val[0], p2.val[0], p3.val[0] } },
                       high = { { p0.val[1], p1.val[1], p2.val[1], p3.val[1] } };

    for (size_t i = VIDEO_FRAME_WIDTH * VIDEO_FRAME_HEIGHT; i; ) {
        i -= 16;
        const uint8x16_t indices = vld1q_u8(frame + i);
        const uint8x16x2_t colors = {
            .val = { vqtbl4q_u8(low, indices), vqtbl4q_u8(high, indices) },
        };

        vst2q_u8((uint8_t*)(rgb + i), colors);
    }
}
#endif

static inline void FrameToRGB565Scalar(uint16_t* rgb, const uint8_t* frame, const uint16_t* palette)
{
    for (size_t i = VIDEO_FRAME_WIDTH * VIDEO_FRAME_HEIGHT; i-- > 0;) {
        const uint8_t color = frame[i];
        LogPrintAssert(color < 64, "Invalid color index for RGB565Map\n");
        rgb[i] = palette[color];
    }
}

static inline void FrameToRGB565(uint16_t* rgb, const uint8_t* frame, const uint16_t* palette)
{
#if CNES_SIMD && (defined(__x86_64__) || defined(__i386__))
    FrameToRGB565Avx512(rgb, frame, palette);
#elif CNES_SIMD && defined(__aarch64__)
    FrameToRGB565Neon(rgb, frame, palette);
#else
    FrameToRGB565Scalar(rgb, frame, palette);
#endif
}

#endif /* __CNES_VIDEO_HELPERS_H_ */

