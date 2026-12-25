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
#else
    FrameToRGB565Scalar(rgb, frame, palette);
#endif
}

#endif /* __CNES_VIDEO_HELPERS_H_ */

