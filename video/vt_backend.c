/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Pavel Butsykin
 */
#define CNES_VIDEO
#define VIDEO_VT

#include <pthread.h>
#include <signal.h>
#include <utils/utils.h>

#include "interface.h"
#include "vtrenderlib/vtrenderlib.h"

#define VBUF_SIZE (VIDEO_FRAME_WIDTH * VIDEO_FRAME_HEIGHT)

#ifndef VT_SINGLE_CORE
#define VT_SINGLE_CORE 0
#endif

typedef struct _VtVideoBackend {
    VideoBackend base;
    struct vtr_canvas* vt;
    uint16_t width, height;
    struct {
        pthread_t thrd;
        pthread_mutex_t lock;
        pthread_cond_t ready;
        const uint8_t* frame;
        bool busy, stop;
    } render;
    uint8_t vbuf[2][VBUF_SIZE];
} VtVideoBackend;

#define BRAILLE_CELL_HEIGHT 4
#define BRAILLE_CELL_WIDTH  2
#define BRAILLE_CELL_SIZE   (BRAILLE_CELL_HEIGHT * BRAILLE_CELL_WIDTH)

static vtr_fgcolor_t dominant_color(const uint8_t* cell, uint8_t ndots)
{
    uint8_t dominant = 0, max_votes = 0;

    for (uint8_t i = 0; i < ndots; i++) {
        const uint8_t color = cell[i];

        if (color == dominant || VTR_COLOR256(color) == VTR_COLOR_BLACK)
            continue;
        for (uint8_t j = i, count = 0; j < ndots; j++) {
            if (color == cell[j] && ++count > max_votes) {
                max_votes = count;
                dominant = color;
            }
        }
    }
    return VTR_COLOR256(dominant);
}

static void RenderFrame(VtVideoBackend* video, const uint8_t* vbuf)
{
    static const uint8_t xterm256ColorMap[64] = {
        244,  25,  19,  54, 125, 160, 124,  88,
         52,  22,  22,  22,  23,   0,   0,   0,
        251,  33,  27,  99, 199, 197, 196, 166,
        166,  64,  28,  29,  32, 234,   0,   0,
        231,  45,  75, 177, 207, 210, 209, 214,
        214, 148,  47,  49,  51, 240,   0,   0,
        231, 159, 159, 183, 219, 217, 223, 229,
        229, 186, 157, 158, 159, 253,   0,   0,
    };
    for (uint16_t cy = 0; cy < video->height; cy += BRAILLE_CELL_HEIGHT) {
        for (uint16_t cx = 0; cx < video->width; cx += BRAILLE_CELL_WIDTH) {
            uint8_t cell[BRAILLE_CELL_SIZE];
            uint8_t ndots = 0;

            for (uint8_t dy = 0; dy < BRAILLE_CELL_HEIGHT && cy + dy < video->height; dy++) {
                for (uint8_t dx = 0; dx < BRAILLE_CELL_WIDTH && cx + dx < video->width; dx++) {
                    uint8_t colorIdx = vbuf[(cy + dy) * VIDEO_FRAME_WIDTH + cx + dx];

                    LogPrintAssert(colorIdx < sizeof(xterm256ColorMap)/sizeof(xterm256ColorMap[0]),
                                   "Invalid color index for xterm256ColorMap\n");
                    cell[ndots++] = xterm256ColorMap[colorIdx];
                }
            }

            vtr_fgcolor_t dominant = dominant_color(cell, ndots);
            if (dominant == VTR_COLOR_BLACK)
                continue;

            ndots = 0;
            for (uint8_t dy = 0; dy < BRAILLE_CELL_HEIGHT; dy++) {
                for (uint8_t dx = 0; dx < BRAILLE_CELL_WIDTH; dx++) {
                    uint8_t color = cell[ndots++];
                    if (VTR_COLOR256(color) != VTR_COLOR_BLACK)
                        vtr_render_dotc(video->vt, cx + dx, cy + dy, dominant);
                }
            }
        }
    }

    vtr_swap_buffers(video->vt);
}

static void* RenderThread(void* arg)
{
    VtVideoBackend* video = arg;

    pthread_mutex_lock(&video->render.lock);
    while (!video->render.stop) {
        if (!video->render.busy) {
            pthread_cond_wait(&video->render.ready, &video->render.lock);
            continue;
        }
        pthread_mutex_unlock(&video->render.lock);

        RenderFrame(video, video->render.frame);

        pthread_mutex_lock(&video->render.lock);
        video->render.busy = false;
    }
    pthread_mutex_unlock(&video->render.lock);

    return NULL;
}

static void VtSubmitFrame(VideoBackend* base, region_t* frame)
{
    VtVideoBackend* video = CONTAINER_OF(base, VtVideoBackend, base);

    if (video->render.stop) {
        RenderFrame(video, frame->data);
        return;
    }

    pthread_mutex_lock(&video->render.lock);
    if (!video->render.busy) {
        video->render.frame = frame->data;
        frame->data = (frame->data == video->vbuf[0]) ? video->vbuf[1] : video->vbuf[0];
        video->render.busy = true;
        pthread_cond_signal(&video->render.ready);
    }
    pthread_mutex_unlock(&video->render.lock);
}

static VtVideoBackend* g_video;

static void handle_signal(int signo)
{
    if (g_video && g_video->vt) {
        vtr_close(g_video->vt);
        g_video->vt = NULL;
    }
    signal(signo, SIG_DFL);
    raise(signo);
}

static bool VtInit(VideoBackend* base, region_t* frame)
{
    VtVideoBackend* video = CONTAINER_OF(base, VtVideoBackend, base);

    memset(video->vbuf, 63, sizeof(video->vbuf)); /* fill both halves with black color idx */
    video->vt = vtr_canvas_create(STDOUT_FILENO);
    if (!video->vt) {
        LogPrintErr("vtr_canvas_create failed\n");
        goto fail0;
    }
    g_video = video;
    video->width = MIN(VIDEO_FRAME_WIDTH,  vtr_xdots(video->vt));
    video->height = MIN(VIDEO_FRAME_HEIGHT, vtr_ydots(video->vt));

    if (vtr_reset(video->vt)) {
        LogPrintErr("vtr_reset failed\n");
        goto fail1;
    }
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    video->render.busy = false;
    if (sysconf(_SC_NPROCESSORS_ONLN) > 1 && !VT_SINGLE_CORE) {
        if (pthread_mutex_init(&video->render.lock, NULL))
            goto fail1;
        if (pthread_cond_init(&video->render.ready, NULL))
            goto fail2;
        video->render.stop = false;
        if (pthread_create(&video->render.thrd, NULL, RenderThread, video)) {
            LogPrintErr("render thread create failed\n");
            goto fail3;
        }
    } else
        video->render.stop = true;

    *frame = (region_t) {
        .size = sizeof(video->vbuf[0]),
        .data = video->vbuf[0],
    };

    return true;

fail3:
    pthread_cond_destroy(&video->render.ready);
fail2:
    pthread_mutex_destroy(&video->render.lock);
fail1:
    vtr_close(video->vt);
    video->vt = NULL;
fail0:
    g_video = NULL;
    return false;
}

static void VtFree(VideoBackend* base)
{
    VtVideoBackend* video = CONTAINER_OF(base, VtVideoBackend, base);

    signal(SIGINT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);

    if (!video->render.stop) {
        pthread_mutex_lock(&video->render.lock);
        video->render.stop = true;
        pthread_cond_signal(&video->render.ready);
        pthread_mutex_unlock(&video->render.lock);
        pthread_join(video->render.thrd, NULL);
        pthread_cond_destroy(&video->render.ready);
        pthread_mutex_destroy(&video->render.lock);
    }

    if (video->vt) {
        vtr_close(video->vt);
        video->vt = NULL;
    }
    g_video = NULL;
}

static VtVideoBackend vtVideoObj = {
    .base = {
        .name = "vt",
        .init = VtInit,
        .free = VtFree,
        .submitFrame = VtSubmitFrame,
    },
};

VideoBackend* const rootVideoBackend = &vtVideoObj.base;
