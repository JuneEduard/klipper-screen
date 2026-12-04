/*
 * home.c — Home / status screen.
 *
 * Polls the bridge's shared-memory snapshot and updates the status bar,
 * progress ring, temperatures, and print actions. Falls back to a small
 * demo animation while the bridge is not running.
 */

#include "ui/ui.h"
#include "ui/theme.h"
#include "state.h"
#include "control.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static lv_obj_t *g_arc;
static lv_obj_t *g_arc_pct;
static lv_obj_t *g_arc_sub;
static lv_obj_t *g_filename;
static lv_obj_t *g_meta;
static lv_obj_t *g_elapsed;
static lv_obj_t *g_remaining;
static lv_obj_t *g_layer;
static lv_obj_t *g_pause_lbl;
static lv_obj_t *g_confirm_root;
static void (*g_confirm_action)(void);

static lv_obj_t *g_nozzle_value;
static lv_obj_t *g_nozzle_target;
static lv_obj_t *g_bed_value;
static lv_obj_t *g_bed_target;

static ui_status_widgets_t g_status;
static int g_demo_progress = 42;
static int g_demo_divider;

/* ------------------------------------------------------------------ */
/* Progress ring                                                       */
/* ------------------------------------------------------------------ */

static void build_arc(lv_obj_t *parent)
{
    lv_obj_t *wrap = lv_obj_create(parent);
    lv_obj_set_scrollable(wrap, false);
    lv_obj_set_size(wrap, LV_PCT(100), 132);
    lv_obj_set_style_bg_opa(wrap, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wrap, 0, 0);
    lv_obj_set_style_pad_all(wrap, 0, 0);

    lv_obj_t *arc = lv_arc_create(wrap);
    lv_obj_set_size(arc, 128, 128);
    lv_obj_center(arc);
    lv_obj_set_clickable(arc, false);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_range(arc, 0, 100);
    lv_arc_set_value(arc, g_demo_progress);

    /* Track: flat ends, no fill, no border. */
    lv_obj_set_style_arc_color(arc, THEME_TRACK, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(arc, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_MAIN);

    /* Indicator: flat ends (no round caps). */
    lv_obj_set_style_arc_color(arc, THEME_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);

    /* Hide the drag knob. */
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_border_width(arc, 0, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);

    g_arc = arc;
    g_arc_pct = theme_label(arc, "42%", THEME_FONT_DISPLAY, THEME_TEXT);
    lv_obj_align(g_arc_pct, LV_ALIGN_CENTER, 0, -8);

    g_arc_sub = theme_label(arc, "complete", THEME_FONT_TINY, THEME_TEXT2);
    lv_obj_align(g_arc_sub, LV_ALIGN_CENTER, 0, 18);
}

/* ------------------------------------------------------------------ */
/* Temperature cards                                                   */
/* ------------------------------------------------------------------ */

static void fill_temp_card(lv_obj_t *card, const char *caption,
                           const char *value, const char *target,
                           lv_color_t color, lv_obj_t **value_out,
                           lv_obj_t **target_out)
{
    theme_label(card, caption, THEME_FONT_TINY, THEME_MUTED);
    lv_obj_t *v = theme_label(card, value, THEME_FONT_TITLE, color);
    lv_obj_t *t = theme_label(card, target, THEME_FONT_TINY, THEME_TEXT2);
    if (value_out)
        *value_out = v;
    if (target_out)
        *target_out = t;
}

static void build_temp_cards(lv_obj_t *parent)
{
    lv_obj_t *row = ui_row_create(parent, 8);
    lv_obj_set_height(row, 66);

    lv_obj_t *nozzle = theme_card(row);
    lv_obj_set_flex_grow(nozzle, 1);
    lv_obj_set_height(nozzle, 66);
    fill_temp_card(nozzle, "NOZZLE", "210°", "target 210°", THEME_HOTEND,
                   &g_nozzle_value, &g_nozzle_target);

    lv_obj_t *bed = theme_card(row);
    lv_obj_set_flex_grow(bed, 1);
    lv_obj_set_height(bed, 66);
    fill_temp_card(bed, "BED", "60°", "target 60°", THEME_BED,
                   &g_bed_value, &g_bed_target);
}

/* ------------------------------------------------------------------ */
/* Actions                                                             */
/* ------------------------------------------------------------------ */

static void pause_click(lv_event_t *e)
{
    (void)e;
    kscreen_state_t st;
    if (state_read(&st) == 0 && st.print_state == 2)
        control_resume();
    else
        control_pause();
}

static void confirm_close(void)
{
    if (g_confirm_root) {
        lv_obj_delete(g_confirm_root);
        g_confirm_root = NULL;
    }
    g_confirm_action = NULL;
}

static void confirm_no_cb(lv_event_t *e)
{
    (void)e;
    confirm_close();
}

static void confirm_yes_cb(lv_event_t *e)
{
    (void)e;
    void (*action)(void) = g_confirm_action;
    confirm_close();
    if (action)
        action();
}

static void open_confirm(const char *title, const char *message,
                         const char *no_text, const char *yes_text,
                         void (*action)(void))
{
    confirm_close();

    lv_obj_t *root = lv_obj_create(lv_layer_top());
    g_confirm_root = root;
    g_confirm_action = action;
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(root, 0, 0);
    lv_obj_set_scrollable(root, false);
    lv_obj_set_style_bg_color(root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_70, 0);
    lv_obj_set_style_border_width(root, 0, 0);
    lv_obj_set_style_pad_all(root, 0, 0);

    lv_obj_t *card = lv_obj_create(root);
    lv_obj_set_size(card, 280, LV_SIZE_CONTENT);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, THEME_SURFACE, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, THEME_BORDER_STRONG, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    theme_label(card, title, THEME_FONT_BODY, THEME_TEXT);
    lv_obj_t *msg = theme_label(card, message, THEME_FONT_TINY,
                                THEME_WARNING);
    lv_obj_set_width(msg, LV_PCT(100));
    lv_label_set_long_mode(msg, LV_LABEL_LONG_MODE_WRAP);

    lv_obj_t *row = ui_row_create(card, 8);
    lv_obj_set_height(row, 40);

    lv_obj_t *no = theme_button(row, no_text, false, false);
    lv_obj_set_flex_grow(no, 1);
    lv_obj_set_height(no, 40);
    lv_obj_add_event_cb(no, confirm_no_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *yes = theme_button(row, yes_text, true, false);
    lv_obj_set_flex_grow(yes, 1);
    lv_obj_set_height(yes, 40);
    lv_obj_set_style_bg_color(yes, THEME_ERROR, 0);
    lv_obj_t *lbl = lv_obj_get_child(yes, 0);
    if (lbl)
        lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
    lv_obj_add_event_cb(yes, confirm_yes_cb, LV_EVENT_CLICKED, NULL);
}

static void do_cancel(void)
{
    control_cancel();
}

static void do_estop(void)
{
    control_estop();
}

static void cancel_click(lv_event_t *e)
{
    (void)e;
    kscreen_state_t st;
    if (state_read(&st) != 0 ||
        (st.print_state != 1 && st.print_state != 2))
        return;

    open_confirm("Cancel print?",
                 "Stop the current print? The toolhead will park.",
                 "Keep printing", "Cancel print", do_cancel);
}

static void estop_click(lv_event_t *e)
{
    (void)e;
    open_confirm("Emergency stop?",
                 "Halt the printer immediately. Recovery needs a firmware restart.",
                 "Cancel", "E-STOP", do_estop);
}

void home_open_cancel_confirm(void)
{
    open_confirm("Cancel print?",
                 "Stop the current print? The toolhead will park.",
                 "Keep printing", "Cancel print", do_cancel);
}

static void build_actions(lv_obj_t *parent)
{
    lv_obj_t *row = ui_row_create(parent, 8);
    lv_obj_set_height(row, 40);

    lv_obj_t *pause = theme_button(row, "Pause", true, false);
    lv_obj_set_flex_grow(pause, 1);
    lv_obj_set_height(pause, 40);
    g_pause_lbl = lv_obj_get_child(pause, 0);
    lv_obj_add_event_cb(pause, pause_click, LV_EVENT_CLICKED, NULL);

    lv_obj_t *cancel = theme_button(row, "Cancel", false, true);
    lv_obj_set_flex_grow(cancel, 1);
    lv_obj_set_height(cancel, 40);
    lv_obj_add_event_cb(cancel, cancel_click, LV_EVENT_CLICKED, NULL);

    lv_obj_t *estop = theme_button(row, "E-STOP", false, true);
    lv_obj_set_flex_grow(estop, 1);
    lv_obj_set_height(estop, 40);
    lv_obj_set_style_bg_color(estop, THEME_ERROR, 0);
    lv_obj_set_style_bg_opa(estop, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(estop, 0, 0);
    lv_obj_t *estop_lbl = lv_obj_get_child(estop, 0);
    if (estop_lbl)
        lv_obj_set_style_text_color(estop_lbl, lv_color_white(), 0);
    lv_obj_add_event_cb(estop, estop_click, LV_EVENT_CLICKED, NULL);
}

/* ------------------------------------------------------------------ */
/* State helpers                                                       */
/* ------------------------------------------------------------------ */

static void fmt_duration(int32_t seconds, char *buf, size_t len)
{
    if (seconds < 0)
        seconds = 0;
    int32_t hours = seconds / 3600;
    int32_t minutes = (seconds % 3600) / 60;
    if (hours > 0)
        snprintf(buf, len, "%dh %02dm", (int)hours, (int)minutes);
    else
        snprintf(buf, len, "%dm", (int)minutes);
}

static const char *arc_sub_text(const kscreen_state_t *st)
{
    switch (st->print_state) {
    case 1: return "complete";
    case 2: return "paused";
    case 3: return "done";
    case 4: return "error";
    case 5: return "cancelled";
    default: return "idle";
    }
}

static void set_text(lv_obj_t *obj, const char *text)
{
    if (obj)
        lv_label_set_text(obj, text);
}

static void apply_live_state(const kscreen_state_t *st)
{
    int pct = st->progress_permille / 10;
    if (pct < 0)
        pct = 0;
    if (pct > 100)
        pct = 100;

    if (g_arc)
        lv_arc_set_value(g_arc, pct);
    if (g_arc_pct)
        lv_label_set_text_fmt(g_arc_pct, "%d%%", pct);

    ui_status_update_live(&g_status, st);

    if (st->eta_text[0] && strcmp(st->eta_text, "-") != 0)
        set_text(g_remaining, st->eta_text);
    else
        set_text(g_remaining, "-");

    set_text(g_layer, st->layer_text[0] ? st->layer_text : "-");

    set_text(g_filename, st->filename[0] ? st->filename : "No print");
    if (st->filament_present == 0) {
        set_text(g_meta, "Filament runout");
        if (g_meta)
            lv_obj_set_style_text_color(g_meta, THEME_WARNING, 0);
    } else {
        set_text(g_meta, st->connected ? "Moonraker  |  live"
                                       : "Moonraker  |  offline");
        if (g_meta)
            lv_obj_set_style_text_color(g_meta, THEME_TEXT2, 0);
    }

    char buf[24];
    fmt_duration(st->print_sec, buf, sizeof(buf));
    set_text(g_elapsed, buf);

    set_text(g_arc_sub, arc_sub_text(st));

    if (g_nozzle_value)
        lv_label_set_text_fmt(g_nozzle_value, "%d°",
                              st->nozzle_temp_c10 / 10);
    if (g_nozzle_target)
        lv_label_set_text_fmt(g_nozzle_target, "target %d°",
                              st->nozzle_target_c10 / 10);
    if (g_bed_value)
        lv_label_set_text_fmt(g_bed_value, "%d°", st->bed_temp_c10 / 10);
    if (g_bed_target)
        lv_label_set_text_fmt(g_bed_target, "target %d°",
                              st->bed_target_c10 / 10);

    if (g_pause_lbl)
        set_text(g_pause_lbl, st->print_state == 2 ? "Resume" : "Pause");
}

/* ------------------------------------------------------------------ */
/* Demo fallback                                                       */
/* ------------------------------------------------------------------ */

static void demo_tick(void)
{
    g_demo_progress++;
    if (g_demo_progress > 99)
        g_demo_progress = 42;

    if (g_arc)
        lv_arc_set_value(g_arc, g_demo_progress);
    if (g_arc_pct)
        lv_label_set_text_fmt(g_arc_pct, "%d%%", g_demo_progress);
    if (g_status.progress)
        lv_label_set_text_fmt(g_status.progress, "%d%%", g_demo_progress);
}

/* ------------------------------------------------------------------ */
/* Live poll                                                           */
/* ------------------------------------------------------------------ */

static void state_tick(lv_timer_t *timer)
{
    (void)timer;

    kscreen_state_t st;
    if (state_read(&st) != 0) {
        if (++g_demo_divider >= 8) {
            g_demo_divider = 0;
            demo_tick();
        }
        return;
    }

    apply_live_state(&st);
}

/* ------------------------------------------------------------------ */
/* Time block                                                          */
/* ------------------------------------------------------------------ */

static void time_block(lv_obj_t *parent, const char *caption,
                       const char *initial, lv_color_t color,
                       lv_obj_t **value_out)
{
    lv_obj_t *col = lv_obj_create(parent);
    lv_obj_set_scrollable(col, false);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, 0, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    theme_label(col, caption, THEME_FONT_TINY, THEME_MUTED);
    lv_obj_t *value = theme_label(col, initial, THEME_FONT_BODY, color);
    if (value_out)
        *value_out = value;
}

/* ------------------------------------------------------------------ */
/* Screen                                                              */
/* ------------------------------------------------------------------ */

lv_obj_t *home_create(void)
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
    lv_obj_set_style_pad_top(content, 4, 0);
    lv_obj_set_style_pad_bottom(content, 4, 0);

    g_filename = theme_label(content, "Benchy.gcode",
                             THEME_FONT_BODY, THEME_TEXT);
    g_meta = theme_label(content, "PLA  |  0.2 mm  |  12.4 m",
                         THEME_FONT_TINY, THEME_TEXT2);

    build_arc(content);

    lv_obj_t *times = ui_row_create(content, 8);
    lv_obj_set_height(times, 34);
    time_block(times, "ELAPSED", "2h 51m", THEME_TEXT, &g_elapsed);
    time_block(times, "REMAINING", "1h 12m", THEME_ACCENT, &g_remaining);
    time_block(times, "LAYER", "-", THEME_TEXT2, &g_layer);

    build_temp_cards(content);
    build_actions(content);
    ui_nav_create(scr, UI_SCREEN_HOME);

    lv_timer_create(state_tick, 250, NULL);
    return scr;
}
