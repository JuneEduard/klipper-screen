/*
 * main.c — Klipper touch display application.
 *
 * Sets up the ILI9488 panel, the HR2046 touch input, LVGL, and the Home
 * screen. Data is currently demo data; the Moonraker bridge will feed it
 * later.
 */

#include "lvgl.h"
#include "ili9488.h"
#include "touch.h"
#include "ui/ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define HOR_RES     320
#define VER_RES     480
#define FLUSH_LINES 40
#define SCREEN_TIMEOUT_MS (5u * 60u * 1000u)

/* One-time conversion buffer: RGB565 (LVGL) -> RGB666 (panel). */
static uint8_t conv_buf[HOR_RES * FLUSH_LINES * 3];

static uint32_t g_last_touch;
static lv_obj_t *g_timeout_overlay;

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint16_t w = (uint16_t)(area->x2 - area->x1 + 1);
    uint16_t h = (uint16_t)(area->y2 - area->y1 + 1);
    uint32_t npix = (uint32_t)w * h;
    uint32_t nbytes = npix * 3u;

    uint8_t *out = conv_buf;
    uint8_t *heap = NULL;
    if (nbytes > sizeof(conv_buf)) {
        heap = malloc(nbytes);
        if (!heap) {
            lv_display_flush_ready(disp);
            return;
        }
        out = heap;
    }

    for (uint32_t i = 0; i < npix; i++) {
        uint16_t p = (uint16_t)(px_map[2 * i] | (px_map[2 * i + 1] << 8));
        uint8_t r5 = (p >> 11) & 0x1F;
        uint8_t g6 = (p >> 5) & 0x3F;
        uint8_t b5 = p & 0x1F;
        uint8_t r6 = (uint8_t)((r5 << 1) | (r5 >> 4));
        uint8_t b6 = (uint8_t)((b5 << 1) | (b5 >> 4));
        out[3 * i + 0] = (uint8_t)(r6 << 2);
        out[3 * i + 1] = (uint8_t)(g6 << 2);
        out[3 * i + 2] = (uint8_t)(b6 << 2);
    }

    ili9488_flush((uint16_t)area->x1, (uint16_t)area->y1,
                  (uint16_t)area->x2, (uint16_t)area->y2,
                  out, nbytes);

    free(heap);
    lv_display_flush_ready(disp);
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    int16_t x, y;
    if (touch_read(&x, &y)) {
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
        g_last_touch = lv_tick_get();
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void wake_cb(lv_event_t *e)
{
    (void)e;
    if (g_timeout_overlay)
        lv_obj_set_hidden(g_timeout_overlay, true);
    g_last_touch = lv_tick_get();
}

static void timeout_tick(lv_timer_t *timer)
{
    (void)timer;
    if (!g_timeout_overlay || !lv_obj_is_hidden(g_timeout_overlay))
        return;

    if ((uint32_t)(lv_tick_get() - g_last_touch) >= SCREEN_TIMEOUT_MS) {
        lv_obj_move_foreground(g_timeout_overlay);
        lv_obj_set_hidden(g_timeout_overlay, false);
    }
}

static uint32_t tick_cb(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u +
                      (uint64_t)ts.tv_nsec / 1000000u);
}

/* ------------------------------------------------------------------ */
/* Headless render (for previews without the panel)                    */
/* ------------------------------------------------------------------ */

static void render_flush_cb(lv_display_t *disp, const lv_area_t *area,
                            uint8_t *px_map)
{
    (void)area;
    (void)px_map;
    lv_display_flush_ready(disp);
}

static ui_screen_t screen_from_name(const char *name)
{
    if (!name || !strcmp(name, "home") ||
        !strcmp(name, "cancel-confirm"))
        return UI_SCREEN_HOME;
    if (!strcmp(name, "print") || !strcmp(name, "print-history") ||
        !strcmp(name, "print-queue"))
        return UI_SCREEN_PRINT;
    if (!strcmp(name, "prepare"))
        return UI_SCREEN_PREPARE;
    if (!strcmp(name, "tune"))
        return UI_SCREEN_TUNE;
    if (!strcmp(name, "more") || !strcmp(name, "macros") ||
        !strcmp(name, "mesh"))
        return UI_SCREEN_MORE;
    return UI_SCREEN_HOME;
}

static int render_to_ppm(const char *screen_name, const char *path)
{
    lv_init();
    lv_tick_set_cb(tick_cb);

    lv_display_t *disp = lv_display_create(HOR_RES, VER_RES);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, render_flush_cb);

    static uint16_t fb[HOR_RES * VER_RES];
    lv_display_set_buffers(disp, fb, NULL, sizeof(fb),
                           LV_DISPLAY_RENDER_MODE_DIRECT);

    ui_init();
    ui_show(screen_from_name(screen_name));
    if (screen_name && !strcmp(screen_name, "macros"))
        more_open_macros();
    else if (screen_name && !strcmp(screen_name, "cancel-confirm"))
        home_open_cancel_confirm();
    else if (screen_name && !strcmp(screen_name, "mesh"))
        more_open_mesh_view();
    else if (screen_name && !strcmp(screen_name, "print-history"))
        print_set_tab(1);
    else if (screen_name && !strcmp(screen_name, "print-queue"))
        print_set_tab(2);

    /* Let LVGL timers run so live state is applied before the snapshot. */
    for (int i = 0; i < 20; i++) {
        lv_timer_handler();
        usleep(30 * 1000);
    }
    lv_refr_now(disp);

    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        return -1;
    }
    fprintf(f, "P6\n%d %d\n255\n", HOR_RES, VER_RES);
    for (int i = 0; i < HOR_RES * VER_RES; i++) {
        uint16_t p = fb[i];
        uint8_t r5 = (p >> 11) & 0x1F;
        uint8_t g6 = (p >> 5) & 0x3F;
        uint8_t b5 = p & 0x1F;
        fputc((r5 << 3) | (r5 >> 2), f);
        fputc((g6 << 2) | (g6 >> 4), f);
        fputc((b5 << 3) | (b5 >> 2), f);
    }
    fclose(f);
    printf("rendered %s\n", path);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "--render") == 0) {
        const char *screen = (argc >= 4) ? argv[2] : "home";
        const char *path = (argc >= 4) ? argv[3] : argv[2];
        return render_to_ppm(screen, path) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    setvbuf(stdout, NULL, _IONBF, 0);

    if (ili9488_init() != 0)
        return EXIT_FAILURE;
    if (touch_init() != 0)
        return EXIT_FAILURE;

    lv_init();
    lv_tick_set_cb(tick_cb);

    lv_display_t *disp = lv_display_create(HOR_RES, VER_RES);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, flush_cb);

    static uint16_t draw_buf[HOR_RES * FLUSH_LINES];
    lv_display_set_buffers(disp, draw_buf, NULL, sizeof(draw_buf),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_display(indev, disp);
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch_read_cb);

    ui_init();

    g_last_touch = lv_tick_get();
    g_timeout_overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(g_timeout_overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(g_timeout_overlay, 0, 0);
    lv_obj_set_scrollable(g_timeout_overlay, false);
    lv_obj_set_clickable(g_timeout_overlay, true);
    lv_obj_set_style_bg_color(g_timeout_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_timeout_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_timeout_overlay, 0, 0);
    lv_obj_set_style_pad_all(g_timeout_overlay, 0, 0);
    lv_obj_add_event_cb(g_timeout_overlay, wake_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_set_hidden(g_timeout_overlay, true);
    lv_timer_create(timeout_tick, 1000, NULL);

    printf("klipper_screen: UI up (%dx%d)\n", HOR_RES, VER_RES);
    fflush(stdout);

    while (1) {
        lv_timer_handler();
        usleep(5000);
    }
    return EXIT_SUCCESS;
}
