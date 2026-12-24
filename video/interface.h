/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2021 Pavel Butsykin
 */
#ifndef __CNES_VIDEO_INTERFACE_
#define __CNES_VIDEO_INTERFACE_

typedef struct _VideoBackend VideoBackend;

#define VIDEO_FRAME_WIDTH_BITS 8
#define VIDEO_FRAME_WIDTH (1 << VIDEO_FRAME_WIDTH_BITS)
#define VIDEO_FRAME_HEIGHT 240

typedef struct _VideoBackend {
    const char* const name;
    bool (*const init)(VideoBackend* video);
    void (*const free)(VideoBackend* video);
    void (*const setPixel)(VideoBackend* video, uint8_t y, uint8_t x, uint8_t color);
    void (*const frameFlush)(VideoBackend* video);
} VideoBackend;

extern VideoBackend* const rootVideoBackend;

#endif /* __CNES_VIDEO_INTERFACE_ */
