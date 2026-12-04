#include "ui/ui.h"
#include "ui/theme.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static lv_obj_t *screens[UI_SCREEN_COUNT];

/* ------------------------------------------------------------------ */
/* Layout helpers                                                      */
/* ------------------------------------------------------------------ */

lv_obj_t *ui_screen_create(void)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    theme_apply_screen(scr);
    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(scr, 0, 0);
    return scr;
}

lv_obj_t *ui_content_create(lv_obj_t *parent)
{
    lv_obj_t *content = lv_obj_create(parent);
    lv_obj_set_scrollable(content, false);
    lv_obj_set_width(content, LV_PCT(100));
    lv_obj_set_flex_grow(content, 1);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 8, 0);
    lv_obj_set_style_pad_row(content, 8, 0);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    return content;
}

lv_obj_t *ui_row_create(lv_obj_t *parent, int32_t gap)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_column(row, gap, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return row;
}

lv_obj_t *ui_spacer_create(lv_obj_t *parent)
{
    lv_obj_t *sp = lv_obj_create(parent);
    lv_obj_set_scrollable(sp, false);
    lv_obj_set_flex_grow(sp, 1);
    lv_obj_set_height(sp, 1);
    lv_obj_set_style_bg_opa(sp, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sp, 0, 0);
    lv_obj_set_style_pad_all(sp, 0, 0);
    return sp;
}

/* ------------------------------------------------------------------ */
/* Status bar                                                          */
/* ------------------------------------------------------------------ */

lv_obj_t *ui_status_bar_create(lv_obj_t *parent, const ui_status_t *st,
                               ui_status_widgets_t *out)
{
    if (out) {
        out->dot = NULL;
        out->state = NULL;
        out->progress = NULL;
        out->nozzle = NULL;
        out->bed = NULL;
        out->eta = NULL;
        out->layer = NULL;
    }

    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_set_scrollable(bar, false);
    lv_obj_set_size(bar, LV_PCT(100), 78);
    lv_obj_set_style_bg_color(bar, THEME_BG, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, THEME_BORDER, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_left(bar, 12, 0);
    lv_obj_set_style_pad_right(bar, 12, 0);
    lv_obj_set_style_pad_top(bar, 6, 0);
    lv_obj_set_style_pad_bottom(bar, 6, 0);
    lv_obj_set_style_pad_row(bar, 2, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    /* Row 1: state dot, state, progress */
    lv_obj_t *r1 = ui_row_create(bar, 6);
    lv_obj_t *dot = lv_obj_create(r1);
    lv_obj_set_scrollable(dot, false);
    lv_obj_set_size(dot, 8, 8);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, st->state_color, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_set_style_pad_all(dot, 0, 0);
    lv_obj_t *state = theme_label(r1, st->state_label,
                                  THEME_FONT_CAPTION, THEME_TEXT);
    ui_spacer_create(r1);
    if (st->progress) {
        lv_obj_t *p = theme_label(r1, st->progress,
                                  THEME_FONT_CAPTION, THEME_ACCENT);
        if (out)
            out->progress = p;
    } else {
        theme_label(r1, "Klipper", THEME_FONT_TINY, THEME_MUTED);
    }

    /* Row 2: nozzle and bed */
    lv_obj_t *r2 = ui_row_create(bar, 4);
    theme_label(r2, "NOZZLE", THEME_FONT_TINY, THEME_MUTED);
    lv_obj_t *nozzle = theme_label(r2, st->nozzle,
                                   THEME_FONT_CAPTION, THEME_HOTEND);
    ui_spacer_create(r2);
    theme_label(r2, "BED", THEME_FONT_TINY, THEME_MUTED);
    lv_obj_t *bed = theme_label(r2, st->bed,
                                THEME_FONT_CAPTION, THEME_BED);

    /* Row 3: time and layer */
    lv_obj_t *r3 = ui_row_create(bar, 6);
    lv_obj_t *eta = theme_label(r3, st->eta ? st->eta : "-",
                                THEME_FONT_TINY, THEME_TEXT2);
    ui_spacer_create(r3);
    lv_obj_t *layer = theme_label(r3, st->layer ? st->layer : "-",
                                  THEME_FONT_TINY, THEME_TEXT2);

    if (out) {
        out->dot = dot;
        out->state = state;
        out->nozzle = nozzle;
        out->bed = bed;
        out->eta = eta;
        out->layer = layer;
    }

    return bar;
}

static const char *live_state_text(const kscreen_state_t *st)
{
    if (!st->connected)
        return "Offline";
    if (st->klippy_state == 0)
        return "Connecting";

    switch (st->klippy_state) {
    case 2: return "Starting";
    case 3: return "Error";
    case 4: return "Shutdown";
    case 5: return "Disconnected";
    default: break;
    }

    switch (st->print_state) {
    case 1: return "Printing";
    case 2: return "Paused";
    case 3: return "Complete";
    case 4: return "Error";
    case 5: return "Cancelled";
    default: return "Ready";
    }
}

static lv_color_t live_state_color(const kscreen_state_t *st)
{
    if (!st->connected || st->klippy_state == 0)
        return THEME_MUTED;
    if (st->klippy_state >= 3)
        return THEME_ERROR;
    if (st->print_state == 2)
        return THEME_WARNING;
    if (st->print_state == 1)
        return THEME_ACCENT;
    if (st->print_state == 4)
        return THEME_ERROR;
    return THEME_SUCCESS;
}

void ui_status_update_live(ui_status_widgets_t *w, const kscreen_state_t *st)
{
    if (!w || !st)
        return;

    int pct = st->progress_permille / 10;
    if (pct < 0)
        pct = 0;
    if (pct > 100)
        pct = 100;

    if (w->dot)
        lv_obj_set_style_bg_color(w->dot, live_state_color(st), 0);
    if (w->state)
        lv_label_set_text(w->state, live_state_text(st));
    if (w->progress)
        lv_label_set_text_fmt(w->progress, "%d%%", pct);
    if (w->nozzle)
        lv_label_set_text_fmt(w->nozzle, "%d / %d°",
                              st->nozzle_temp_c10 / 10,
                              st->nozzle_target_c10 / 10);
    if (w->bed)
        lv_label_set_text_fmt(w->bed, "%d / %d°",
                              st->bed_temp_c10 / 10,
                              st->bed_target_c10 / 10);

    if (w->eta) {
        char buf[24];
        if (st->eta_text[0] && strcmp(st->eta_text, "-") != 0) {
            snprintf(buf, sizeof(buf), "ETA %s", st->eta_text);
            lv_label_set_text(w->eta, buf);
        } else {
            lv_label_set_text(w->eta, "Idle");
        }
    }
    if (w->layer)
        lv_label_set_text(w->layer,
                          st->layer_text[0] ? st->layer_text : "-");
}

/* ------------------------------------------------------------------ */
/* Bottom navigation                                                   */
/* ------------------------------------------------------------------ */

static void nav_click_cb(lv_event_t *e)
{
    ui_screen_t screen = (ui_screen_t)(intptr_t)lv_event_get_user_data(e);
    ui_show(screen);
}

lv_obj_t *ui_nav_create(lv_obj_t *parent, ui_screen_t active)
{
    static const char *symbols[] = {
        LV_SYMBOL_HOME, LV_SYMBOL_FILE, LV_SYMBOL_PLUS,
        LV_SYMBOL_SETTINGS, LV_SYMBOL_LIST
    };
    static const char *names[] = { "Home", "Print", "Prepare", "Tune", "More" };

    lv_obj_t *nav = lv_obj_create(parent);
    lv_obj_set_scrollable(nav, false);
    lv_obj_set_size(nav, LV_PCT(100), 56);
    lv_obj_set_style_bg_color(nav, THEME_SURFACE, 0);
    lv_obj_set_style_bg_opa(nav, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(nav, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(nav, 1, 0);
    lv_obj_set_style_border_color(nav, THEME_BORDER, 0);
    lv_obj_set_style_radius(nav, 0, 0);
    lv_obj_set_style_pad_all(nav, 0, 0);
    lv_obj_set_style_pad_column(nav, 0, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);

    for (int i = 0; i < UI_SCREEN_COUNT; i++) {
        lv_obj_t *tab = lv_obj_create(nav);
        lv_obj_set_scrollable(tab, false);
        lv_obj_set_clickable(tab, true);
        lv_obj_set_flex_grow(tab, 1);
        lv_obj_set_height(tab, LV_PCT(100));
        lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_color(tab, THEME_PRESSED, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_set_style_radius(tab, 0, 0);
        lv_obj_set_style_pad_all(tab, 0, 0);
        lv_obj_set_style_pad_row(tab, 1, 0);
        lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(tab, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_color_t color = (i == (int)active) ? THEME_ACCENT : THEME_TEXT2;
        if (i == (int)active) {
            lv_obj_set_style_border_side(tab, LV_BORDER_SIDE_TOP, 0);
            lv_obj_set_style_border_width(tab, 2, 0);
            lv_obj_set_style_border_color(tab, THEME_ACCENT, 0);
        } else {
            lv_obj_set_style_border_width(tab, 0, 0);
        }

        theme_label(tab, symbols[i], THEME_FONT_SMALL, color);
        theme_label(tab, names[i], THEME_FONT_TINY, color);

        lv_obj_add_event_cb(tab, nav_click_cb, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    return nav;
}

/* ------------------------------------------------------------------ */
/* Demo action logging                                                 */
/* ------------------------------------------------------------------ */

void ui_action_cb(lv_event_t *e)
{
    const char *name = (const char *)lv_event_get_user_data(e);
    printf("[ui] %s\n", name ? name : "action");
    fflush(stdout);
}

/* ------------------------------------------------------------------ */
/* Screen manager                                                      */
/* ------------------------------------------------------------------ */

void ui_init(void)
{
    screens[UI_SCREEN_HOME] = home_create();
    screens[UI_SCREEN_PRINT] = print_create();
    screens[UI_SCREEN_PREPARE] = prepare_create();
    screens[UI_SCREEN_TUNE] = tune_create();
    screens[UI_SCREEN_MORE] = more_create();
    ui_show(UI_SCREEN_HOME);
}

void ui_show(ui_screen_t screen)
{
    if (screen < 0 || screen >= UI_SCREEN_COUNT || !screens[screen])
        return;
    lv_screen_load(screens[screen]);
}
