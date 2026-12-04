/*
 * tune.c — Tune screen: temperatures, fan/speed/flow, Z-offset.
 * Live state plus commands through the bridge.
 */

#include "ui/ui.h"
#include "ui/theme.h"
#include "control.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

static ui_status_widgets_t g_status;

static lv_obj_t *g_nozzle_value;
static lv_obj_t *g_nozzle_target;
static lv_obj_t *g_bed_value;
static lv_obj_t *g_bed_target;
static lv_obj_t *g_zoffset_label;

static lv_obj_t *g_fan_slider;
static lv_obj_t *g_speed_slider;
static lv_obj_t *g_flow_slider;
static lv_obj_t *g_fan_value;
static lv_obj_t *g_speed_value;
static lv_obj_t *g_flow_value;

static uint32_t g_nozzle_hold;
static uint32_t g_bed_hold;
static uint32_t g_zoffset_hold;
static uint32_t g_status_hold;

/* True while a locally-issued command is waiting for Moonraker to update. */
static bool hold_active(uint32_t until)
{
    return (int32_t)(lv_tick_get() - until) < 0;
}

typedef struct {
    lv_obj_t *slider;
    lv_obj_t *value;
    int kind;   /* 0 fan, 1 speed, 2 flow */
    uint32_t hold_until;
} slider_ctx_t;

static slider_ctx_t g_fan_ctx;
static slider_ctx_t g_speed_ctx;
static slider_ctx_t g_flow_ctx;

/* ------------------------------------------------------------------ */
/* Temperature cards                                                   */
/* ------------------------------------------------------------------ */

static void adjust_temp(int kind, int delta)
{
    kscreen_state_t st;
    int have_state = (state_read(&st) == 0);
    int target_c10 = 0;

    if (have_state)
        target_c10 = (kind == 0) ? st.nozzle_target_c10
                                 : st.bed_target_c10;

    int target = target_c10 / 10 + delta;
    if (kind == 0) {
        if (target < 0) target = 0;
        if (target > 300) target = 300;
        if (g_nozzle_target)
            lv_label_set_text_fmt(g_nozzle_target, "target %d°", target);
        g_nozzle_hold = lv_tick_get() + 1200;
        if (have_state && g_status.nozzle)
            lv_label_set_text_fmt(g_status.nozzle, "%d / %d°",
                                  st.nozzle_temp_c10 / 10, target);
        control_set_heat("extruder", target);
    } else {
        if (target < 0) target = 0;
        if (target > 120) target = 120;
        if (g_bed_target)
            lv_label_set_text_fmt(g_bed_target, "target %d°", target);
        g_bed_hold = lv_tick_get() + 1200;
        if (have_state && g_status.bed)
            lv_label_set_text_fmt(g_status.bed, "%d / %d°",
                                  st.bed_temp_c10 / 10, target);
        control_set_heat("heater_bed", target);
    }
    g_status_hold = lv_tick_get() + 1200;
}

static void temp_adj_cb(lv_event_t *e)
{
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    int kind = code / 2;
    int delta = (code % 2) ? 5 : -5;
    adjust_temp(kind, delta);
}

static void temp_card(lv_obj_t *parent, const char *caption,
                      const char *value, const char *target,
                      lv_color_t color, int kind,
                      lv_obj_t **value_out, lv_obj_t **target_out)
{
    lv_obj_t *card = theme_card(parent);
    lv_obj_set_flex_grow(card, 1);
    lv_obj_set_height(card, 88);
    lv_obj_set_style_pad_row(card, 0, 0);

    theme_label(card, caption, THEME_FONT_TINY, THEME_MUTED);

    lv_obj_t *row = ui_row_create(card, 4);
    lv_obj_set_height(row, 36);

    lv_obj_t *minus = theme_button(row, "-", false, false);
    lv_obj_set_size(minus, 36, 36);
    lv_obj_add_event_cb(minus, temp_adj_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)(kind * 2));

    lv_obj_t *value_label = theme_label(row, value, THEME_FONT_TITLE, color);
    lv_obj_set_flex_grow(value_label, 1);
    lv_obj_set_style_text_align(value_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *plus = theme_button(row, "+", false, false);
    lv_obj_set_size(plus, 36, 36);
    lv_obj_add_event_cb(plus, temp_adj_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)(kind * 2 + 1));

    lv_obj_t *target_label = theme_label(card, target, THEME_FONT_TINY,
                                         THEME_TEXT2);
    if (value_out)
        *value_out = value_label;
    if (target_out)
        *target_out = target_label;
}

/* ------------------------------------------------------------------ */
/* Sliders                                                             */
/* ------------------------------------------------------------------ */

static void slider_apply(slider_ctx_t *ctx, int value)
{
    if (value < 0)
        value = 0;
    if (value > 100)
        value = 100;

    lv_slider_set_value(ctx->slider, value, LV_ANIM_OFF);
    lv_label_set_text_fmt(ctx->value, "%d%%", value);
    ctx->hold_until = lv_tick_get() + 1200;

    if (ctx->kind == 0)
        control_fan(value);
    else if (ctx->kind == 1)
        control_speed(value);
    else
        control_flow(value);
}

static void slider_cb(lv_event_t *e)
{
    slider_ctx_t *ctx = (slider_ctx_t *)lv_event_get_user_data(e);
    lv_obj_t *slider = lv_event_get_target(e);
    int value = (int)lv_slider_get_value(slider);

    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        lv_label_set_text_fmt(ctx->value, "%d%%", value);
        return;
    }
    slider_apply(ctx, value);
}

static void slider_minus_cb(lv_event_t *e)
{
    slider_ctx_t *ctx = (slider_ctx_t *)lv_event_get_user_data(e);
    slider_apply(ctx, (int)lv_slider_get_value(ctx->slider) - 5);
}

static void slider_plus_cb(lv_event_t *e)
{
    slider_ctx_t *ctx = (slider_ctx_t *)lv_event_get_user_data(e);
    slider_apply(ctx, (int)lv_slider_get_value(ctx->slider) + 5);
}

static void slider_row(lv_obj_t *parent, const char *name, int32_t pct,
                       slider_ctx_t *ctx, lv_obj_t **slider_out,
                       lv_obj_t **value_out)
{
    lv_obj_t *row = ui_row_create(parent, 6);
    lv_obj_set_height(row, 36);

    lv_obj_t *label = theme_label(row, name, THEME_FONT_CAPTION, THEME_TEXT2);
    lv_obj_set_width(label, 42);

    lv_obj_t *minus = theme_button(row, "-", false, false);
    lv_obj_set_size(minus, 36, 36);
    lv_obj_add_event_cb(minus, slider_minus_cb, LV_EVENT_CLICKED, ctx);

    lv_obj_t *slider = lv_slider_create(row);
    lv_obj_set_flex_grow(slider, 1);
    lv_obj_set_height(slider, 6);
    lv_slider_set_range(slider, 0, 100);
    lv_slider_set_value(slider, pct, LV_ANIM_OFF);

    lv_obj_set_style_bg_color(slider, THEME_TRACK, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, THEME_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, THEME_ACCENT, LV_PART_KNOB);
    lv_obj_set_style_width(slider, 14, LV_PART_KNOB);
    lv_obj_set_style_height(slider, 14, LV_PART_KNOB);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 0, LV_PART_KNOB);

    lv_obj_t *plus = theme_button(row, "+", false, false);
    lv_obj_set_size(plus, 36, 36);
    lv_obj_add_event_cb(plus, slider_plus_cb, LV_EVENT_CLICKED, ctx);

    lv_obj_t *value = theme_label(row, "100%", THEME_FONT_TINY, THEME_TEXT);
    lv_obj_set_width(value, 34);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);

    ctx->slider = slider;
    ctx->value = value;
    lv_obj_add_event_cb(slider, slider_cb, LV_EVENT_VALUE_CHANGED, ctx);
    lv_obj_add_event_cb(slider, slider_cb, LV_EVENT_RELEASED, ctx);

    if (slider_out)
        *slider_out = slider;
    if (value_out)
        *value_out = value;
}

/* ------------------------------------------------------------------ */
/* Z-offset                                                            */
/* ------------------------------------------------------------------ */

static void format_zoffset(int32_t um, char *buf, size_t len)
{
    int negative = um < 0;
    int32_t magnitude = negative ? -um : um;
    snprintf(buf, len, "%s%d.%03d mm", negative ? "-" : "+",
             (int)(magnitude / 1000), (int)(magnitude % 1000));
}

static void zoffset_apply(int delta_um)
{
    kscreen_state_t st;
    if (state_read(&st) == 0 && g_zoffset_label) {
        char buf[24];
        format_zoffset(st.z_offset_um + delta_um, buf, sizeof(buf));
        lv_label_set_text(g_zoffset_label, buf);
    }
    g_zoffset_hold = lv_tick_get() + 1200;
    control_z_adjust(delta_um / 1000.0);
}

static void zoffset_minus_cb(lv_event_t *e)
{
    (void)e;
    zoffset_apply(-10);
}

static void zoffset_plus_cb(lv_event_t *e)
{
    (void)e;
    zoffset_apply(10);
}

static void build_zoffset(lv_obj_t *parent)
{
    lv_obj_t *card = theme_card(parent);
    lv_obj_set_size(card, LV_PCT(100), 62);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *col = lv_obj_create(card);
    lv_obj_set_scrollable(col, false);
    lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, 0, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);

    theme_label(col, "Z-OFFSET", THEME_FONT_TINY, THEME_MUTED);
    g_zoffset_label = theme_label(col, "+0.000 mm", THEME_FONT_BODY,
                                  THEME_ACCENT);

    lv_obj_t *btns = ui_row_create(card, 6);
    lv_obj_set_width(btns, LV_SIZE_CONTENT);
    lv_obj_set_height(btns, 36);

    lv_obj_t *minus = theme_button(btns, "-0.01", false, false);
    lv_obj_set_size(minus, 52, 36);
    lv_obj_add_event_cb(minus, zoffset_minus_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *plus = theme_button(btns, "+0.01", false, false);
    lv_obj_set_size(plus, 52, 36);
    lv_obj_add_event_cb(plus, zoffset_plus_cb, LV_EVENT_CLICKED, NULL);
}

/* ------------------------------------------------------------------ */
/* Live poll                                                           */
/* ------------------------------------------------------------------ */

static void tune_tick(lv_timer_t *timer)
{
    (void)timer;

    kscreen_state_t st;
    if (state_read(&st) != 0)
        return;

    if (!hold_active(g_status_hold))
        ui_status_update_live(&g_status, &st);

    if (g_nozzle_value)
        lv_label_set_text_fmt(g_nozzle_value, "%d°",
                              st.nozzle_temp_c10 / 10);
    if (g_nozzle_target && !hold_active(g_nozzle_hold))
        lv_label_set_text_fmt(g_nozzle_target, "target %d°",
                              st.nozzle_target_c10 / 10);
    if (g_bed_value)
        lv_label_set_text_fmt(g_bed_value, "%d°", st.bed_temp_c10 / 10);
    if (g_bed_target && !hold_active(g_bed_hold))
        lv_label_set_text_fmt(g_bed_target, "target %d°",
                              st.bed_target_c10 / 10);

    if (g_zoffset_label && !hold_active(g_zoffset_hold)) {
        char buf[24];
        format_zoffset(st.z_offset_um, buf, sizeof(buf));
        lv_label_set_text(g_zoffset_label, buf);
    }

    if (g_fan_slider && !hold_active(g_fan_ctx.hold_until) &&
        !lv_obj_has_state(g_fan_slider, LV_STATE_PRESSED)) {
        lv_slider_set_value(g_fan_slider, st.fan_pct, LV_ANIM_OFF);
        lv_label_set_text_fmt(g_fan_value, "%d%%", st.fan_pct);
    }
    if (g_speed_slider && !hold_active(g_speed_ctx.hold_until) &&
        !lv_obj_has_state(g_speed_slider, LV_STATE_PRESSED)) {
        lv_slider_set_value(g_speed_slider, st.speed_pct, LV_ANIM_OFF);
        lv_label_set_text_fmt(g_speed_value, "%d%%", st.speed_pct);
    }
    if (g_flow_slider && !hold_active(g_flow_ctx.hold_until) &&
        !lv_obj_has_state(g_flow_slider, LV_STATE_PRESSED)) {
        lv_slider_set_value(g_flow_slider, st.flow_pct, LV_ANIM_OFF);
        lv_label_set_text_fmt(g_flow_value, "%d%%", st.flow_pct);
    }
}

/* ------------------------------------------------------------------ */
/* Screen                                                              */
/* ------------------------------------------------------------------ */

lv_obj_t *tune_create(void)
{
    lv_obj_t *scr = ui_screen_create();

    ui_status_t st = {
        .state_label = "Printing",
        .state_color = THEME_ACCENT,
        .progress = "42%",
        .nozzle = "210 / 210°",
        .bed = "60 / 60°",
        .eta = "ETA 1h 12m",
        .layer = "Layer 3/10",
    };
    ui_status_bar_create(scr, &st, &g_status);

    lv_obj_t *content = ui_content_create(scr);
    lv_obj_set_style_pad_row(content, 6, 0);
    lv_obj_set_style_pad_top(content, 6, 0);
    lv_obj_set_style_pad_bottom(content, 6, 0);

    theme_label(content, "Tune", THEME_FONT_TITLE, THEME_TEXT);

    lv_obj_t *cards = ui_row_create(content, 8);
    lv_obj_set_height(cards, 88);
    temp_card(cards, "NOZZLE", "210°", "target 210°", THEME_HOTEND, 0,
              &g_nozzle_value, &g_nozzle_target);
    temp_card(cards, "BED", "60°", "target 60°", THEME_BED, 1,
              &g_bed_value, &g_bed_target);

    g_fan_ctx.kind = 0;
    g_speed_ctx.kind = 1;
    g_flow_ctx.kind = 2;
    slider_row(content, "Fan", 100, &g_fan_ctx, &g_fan_slider, &g_fan_value);
    slider_row(content, "Speed", 100, &g_speed_ctx, &g_speed_slider,
               &g_speed_value);
    slider_row(content, "Flow", 100, &g_flow_ctx, &g_flow_slider,
               &g_flow_value);

    build_zoffset(content);

    lv_obj_t *save = theme_label(content, "Save to config",
                                 THEME_FONT_TINY, THEME_ACCENT);
    lv_obj_set_width(save, LV_PCT(100));
    lv_obj_set_style_text_align(save, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_clickable(save, true);
    lv_obj_add_event_cb(save, ui_action_cb, LV_EVENT_CLICKED,
                        (void *)"Save to config (not wired)");

    lv_timer_create(tune_tick, 250, NULL);
    ui_nav_create(scr, UI_SCREEN_TUNE);
    return scr;
}
