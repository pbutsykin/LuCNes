/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2021 Pavel Butsykin
 */
#define CNES_VIDEO
#define VIDEO_EMPTY

#include <utils/utils.h>

#include "interface.h"

static void EmptySetPixel(VideoBackend* video __maybe_unused, const uint8_t y __maybe_unused,
                   const uint8_t x __maybe_unused, uint8_t color __maybe_unused) {}
static void EmptyFrameFlush(VideoBackend* video __maybe_unused) {}
static bool EmptyInit(VideoBackend* video __maybe_unused)
{
    return true;
}
static void EmptyFree(VideoBackend* video __maybe_unused) {}

static VideoBackend videoEmpty = {
    .name = "empty",
    .init = EmptyInit,
    .free = EmptyFree,
    .setPixel = EmptySetPixel,
    .frameFlush = EmptyFrameFlush,
};

VideoBackend* const rootVideoBackend = &videoEmpty;
