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

    for (uint32_t i = 0; i < npix; i++) {
        uint16_t p = px_map[2*i] | (px_map[2*i+1] << 8);  // read one pixel
        uint8_t r5 = (p >> 11) & 0x1F;                    // red, 5 bits
        uint8_t g6 = (p >> 5)  & 0x3F;                    // green, 6 bits (already)
        uint8_t b5 =  p        & 0x1F;                    // blue, 5 bits
        uint8_t r6 = (r5 << 1) | (r5 >> 4);               // 5 -> 6 bits
        uint8_t b6 = (b5 << 1) | (b5 >> 4);
        out[3*i + 0] = r6 << 2;   // R into byte 0, upper 6 bits
        out[3*i + 1] = g6 << 2;   // G into byte 1
        out[3*i + 2] = b6 << 2;   // B into byte 2
    }

    ili9488_flush(area->x1, area->y1, area->x2, area->y2, out, npix * 3);
    free(out);
    lv_display_flush_ready(disp);
}

int main(void)
{
    if (ili9488_init() != 0) return 1;
    lv_init();

    lv_display_t * disp = lv_display_create(HOR_RES, VER_RES);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, flush_cb);

    static lv_color_t buf[HOR_RES * 4];   // partial buffer, 4 lines
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello, Atlas");
    lv_obj_center(label);

    while (1) {
        lv_timer_handler();
        usleep(5000);
    }
    return 0;
}
