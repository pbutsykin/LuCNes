/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2021 Pavel Butsykin
 */
#define CNES_VIDEO
#define VIDEO_EMPTY

#include <utils/utils.h>

#include "interface.h"

static void EmptySubmitFrame(VideoBackend* video __maybe_unused, region_t* frame __maybe_unused) {}

static bool EmptyInit(VideoBackend* video __maybe_unused, region_t* frame)
{
    static uint8_t pixels[VIDEO_FRAME_WIDTH * VIDEO_FRAME_HEIGHT];

    *frame = (region_t) {
        .size = sizeof(pixels),
        .data = pixels,
    };

    return true;
}
static void EmptyFree(VideoBackend* video __maybe_unused) {}

static VideoBackend videoEmpty = {
    .name = "empty",
    .init = EmptyInit,
    .free = EmptyFree,
    .submitFrame = EmptySubmitFrame,
};

VideoBackend* const rootVideoBackend = &videoEmpty;
