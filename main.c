#include "lvgl.h"
#include "ili9488.h"
#include <stdlib.h>
#include <unistd.h>

#define HOR_RES 320
#define VER_RES 480

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    uint16_t w = area->x2 - area->x1 + 1;
    uint16_t h = area->y2 - area->y1 + 1;
    uint32_t npix = (uint32_t)w * h;
    uint8_t *out = malloc(npix * 3);
    if (!out) { lv_display_flush_ready(disp); return; }

    /* === YOU WRITE THIS: RGB565 -> RGB666 ===
       px_map: npix pixels, 2 bytes each, little-endian RGB565.
