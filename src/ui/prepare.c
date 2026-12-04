/*
 * prepare.c — Prepare screen: homing, jog pad, position readout.
 * Live homing/jog commands and position from the bridge.
 */

#include "ui/ui.h"
#include "ui/theme.h"
#include "control.h"

#include <stdio.h>
#include <stdint.h>

static ui_status_widgets_t g_status;
static lv_obj_t *g_pos[3];
static lv_obj_t *g_step_label;
static int g_step_index;

static const double JOG_STEPS[] = { 0.1, 1.0, 10.0, 100.0 };
static const char *JOG_STEP_NAMES[] = { "0.1", "1", "10", "100" };

/* ------------------------------------------------------------------ */
/* Jog pad                                                             */
/* ------------------------------------------------------------------ */

static void jog_cb(lv_event_t *e)
{
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    double distance = JOG_STEPS[g_step_index];

    switch (dir) {
    case 0: control_jog('Y', distance, 3000); break;   /* up */
    case 1: control_jog('X', -distance, 3000); break;  /* left */
    case 2: control_jog('X', distance, 3000); break;   /* right */
    case 3: control_jog('Y', -distance, 3000); break;  /* down */
    default: break;
    }
}

static void step_cb(lv_event_t *e)
{
    (void)e;
    g_step_index = (g_step_index + 1) % 4;
    lv_label_set_text(g_step_label, JOG_STEP_NAMES[g_step_index]);
}

static lv_obj_t *jog_cell(lv_obj_t *parent, const char *symbol, int dir)
{
    lv_obj_t *cell = lv_obj_create(parent);
    lv_obj_set_scrollable(cell, false);
    lv_obj_set_clickable(cell, true);
    lv_obj_set_size(cell, 44, 44);
    lv_obj_set_style_bg_color(cell, THEME_SURFACE, 0);
    lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cell, THEME_PRESSED, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(cell, THEME_BORDER, 0);
    lv_obj_set_style_border_width(cell, 1, 0);
    lv_obj_set_style_radius(cell, 8, 0);
    lv_obj_set_style_pad_all(cell, 0, 0);

    lv_obj_t *icon = theme_label(cell, symbol, THEME_FONT_BODY, THEME_ACCENT);
    lv_obj_center(icon);

    lv_obj_add_event_cb(cell, jog_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)dir);
    return cell;
}

static lv_obj_t *jog_placeholder(lv_obj_t *parent)
{
    lv_obj_t *cell = lv_obj_create(parent);
    lv_obj_set_scrollable(cell, false);
    lv_obj_set_size(cell, 44, 44);
    lv_obj_set_style_bg_opa(cell, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cell, 0, 0);
    lv_obj_set_style_pad_all(cell, 0, 0);
    return cell;
}

static lv_obj_t *jog_step_cell(lv_obj_t *parent)
{
    lv_obj_t *cell = lv_obj_create(parent);
    lv_obj_set_scrollable(cell, false);
    lv_obj_set_clickable(cell, true);
    lv_obj_set_size(cell, 44, 44);
    lv_obj_set_style_bg_color(cell, THEME_ACCENT_SUBTLE, 0);
    lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(cell, THEME_PRESSED, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(cell, THEME_ACCENT, 0);
    lv_obj_set_style_border_width(cell, 1, 0);
    lv_obj_set_style_radius(cell, 8, 0);
    lv_obj_set_style_pad_all(cell, 0, 0);

    g_step_label = theme_label(cell, JOG_STEP_NAMES[0],
                               THEME_FONT_CAPTION, THEME_ACCENT);
    lv_obj_align(g_step_label, LV_ALIGN_CENTER, 0, -6);
    lv_obj_t *unit = theme_label(cell, "mm", THEME_FONT_TINY, THEME_ACCENT);
    lv_obj_align(unit, LV_ALIGN_CENTER, 0, 8);

    lv_obj_add_event_cb(cell, step_cb, LV_EVENT_CLICKED, NULL);
    return cell;
}

static lv_obj_t *jog_row(lv_obj_t *grid)
{
    lv_obj_t *row = lv_obj_create(grid);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_size(row, 144, 44);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    return row;
}

static void build_jog_pad(lv_obj_t *parent)
{
    lv_obj_t *wrap = lv_obj_create(parent);
    lv_obj_set_scrollable(wrap, false);
    lv_obj_set_size(wrap, LV_PCT(100), 144);
    lv_obj_set_style_bg_opa(wrap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wrap, 0, 0);
    lv_obj_set_style_pad_all(wrap, 0, 0);

    lv_obj_t *grid = lv_obj_create(wrap);
    lv_obj_set_scrollable(grid, false);
    lv_obj_set_size(grid, 144, 144);
    lv_obj_center(grid);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_set_style_pad_row(grid, 6, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *r1 = jog_row(grid);
    jog_placeholder(r1);
    jog_cell(r1, LV_SYMBOL_UP, 0);
    jog_placeholder(r1);

    lv_obj_t *r2 = jog_row(grid);
    jog_cell(r2, LV_SYMBOL_LEFT, 1);
    jog_step_cell(r2);
    jog_cell(r2, LV_SYMBOL_RIGHT, 2);

    lv_obj_t *r3 = jog_row(grid);
    jog_placeholder(r3);
    jog_cell(r3, LV_SYMBOL_DOWN, 3);
    jog_placeholder(r3);
}

/* ------------------------------------------------------------------ */
/* Homing / live position                                              */
/* ------------------------------------------------------------------ */

static void home_all_cb(lv_event_t *e)
{
    (void)e;
    control_home("");
}

static void home_axis_cb(lv_event_t *e)
{
    const char *axes = (const char *)lv_event_get_user_data(e);
    control_home(axes);
}

static void disable_cb(lv_event_t *e)
{
    (void)e;
    control_disable_steppers();
}

static void format_mm(int32_t um, char *buf, size_t len)
{
    int negative = um < 0;
    int32_t magnitude = negative ? -um : um;
    snprintf(buf, len, "%s%d.%d", negative ? "-" : "",
             (int)(magnitude / 1000), (int)((magnitude % 1000) / 100));
}

static void prepare_tick(lv_timer_t *timer)
{
    (void)timer;

    kscreen_state_t st;
    if (state_read(&st) != 0)
        return;

    ui_status_update_live(&g_status, &st);

    char value[16];
    char line[24];
    for (int i = 0; i < 3; i++) {
        format_mm(st.pos_um[i], value, sizeof(value));
        snprintf(line, sizeof(line), "%c  %s", "XYZ"[i], value);
        lv_label_set_text(g_pos[i], line);
    }
}

/* ------------------------------------------------------------------ */
/* Screen                                                              */
/* ------------------------------------------------------------------ */

lv_obj_t *prepare_create(void)
{
    lv_obj_t *scr = ui_screen_create();

    ui_status_t st = {
        .state_label = "Ready",
        .state_color = THEME_SUCCESS,
        .progress = NULL,
        .nozzle = "24 / 0°",
        .bed = "23 / 0°",
        .eta = "Idle",
        .layer = "-",
    };
    ui_status_bar_create(scr, &st, &g_status);

    lv_obj_t *content = ui_content_create(scr);
    lv_obj_set_style_pad_row(content, 6, 0);

    theme_label(content, "Prepare", THEME_FONT_TITLE, THEME_TEXT);

    lv_obj_t *home_all = theme_button(content, "Home all", true, false);
    lv_obj_set_size(home_all, LV_PCT(100), 40);
    lv_obj_add_event_cb(home_all, home_all_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *axes = ui_row_create(content, 8);
    static const char *axis_names[] = { "Home X", "Home Y", "Home Z" };
    static const char *axis_codes[] = { "X", "Y", "Z" };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *btn = theme_button(axes, axis_names[i], false, false);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 32);
        lv_obj_add_event_cb(btn, home_axis_cb, LV_EVENT_CLICKED,
                            (void *)axis_codes[i]);
    }

    build_jog_pad(content);

    lv_obj_t *pos = ui_row_create(content, 0);
    lv_obj_set_height(pos, 14);
    static const char *pos_text[] = { "X  0.0", "Y  0.0", "Z  0.0" };
    for (int i = 0; i < 3; i++) {
        g_pos[i] = theme_label(pos, pos_text[i], THEME_FONT_TINY,
                               THEME_TEXT2);
        lv_obj_set_flex_grow(g_pos[i], 1);
        lv_obj_set_style_text_align(g_pos[i], LV_TEXT_ALIGN_CENTER, 0);
    }

    lv_obj_t *disable = theme_button(content, "Disable steppers", false, false);
    lv_obj_set_size(disable, LV_PCT(100), 30);
    lv_obj_add_event_cb(disable, disable_cb, LV_EVENT_CLICKED, NULL);

    lv_timer_create(prepare_tick, 250, NULL);
    ui_nav_create(scr, UI_SCREEN_PREPARE);
    return scr;
}
