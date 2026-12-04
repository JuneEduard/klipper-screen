/*
 * print.c — Print screen: Files / History / Queue tabs.
 * Files are selectable and start a print (with confirmation).
 */

#include "ui/ui.h"
#include "ui/theme.h"
#include "control.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define PAGE_HEIGHT 184
#define TAB_COUNT 3

static ui_status_widgets_t g_status;

static lv_obj_t *g_tab_labels[TAB_COUNT];
static lv_obj_t *g_tab_bars[TAB_COUNT];
static int g_tab; /* 0 files, 1 history, 2 queue */

static lv_obj_t *g_files_page;
static lv_obj_t *g_history_page;
static lv_obj_t *g_queue_page;
static lv_obj_t *g_files_empty;
static lv_obj_t *g_history_empty;
static lv_obj_t *g_queue_empty;
static lv_obj_t *g_start_btn;
static lv_obj_t *g_start_lbl;
static lv_obj_t *g_hint;

static lv_obj_t *g_file_rows[KSCREEN_MAX_FILES];
static lv_obj_t *g_file_names[KSCREEN_MAX_FILES];
static char g_files[KSCREEN_MAX_FILES][KSCREEN_FILE_NAME];
static int g_file_count;
static char g_selected_file[KSCREEN_FILE_NAME];
static int g_selected;

static lv_obj_t *g_hist_rows[KSCREEN_MAX_HISTORY];
static lv_obj_t *g_hist_names[KSCREEN_MAX_HISTORY];
static lv_obj_t *g_hist_states[KSCREEN_MAX_HISTORY];
static char g_hist_files[KSCREEN_MAX_HISTORY][KSCREEN_FILE_NAME];
static char g_hist_status[KSCREEN_MAX_HISTORY][KSCREEN_HISTORY_STATUS];
static int g_hist_count;

static lv_obj_t *g_queue_rows[KSCREEN_MAX_QUEUE];
static lv_obj_t *g_queue_names[KSCREEN_MAX_QUEUE];
static lv_obj_t *g_queue_states[KSCREEN_MAX_QUEUE];
static char g_queue_files[KSCREEN_MAX_QUEUE][KSCREEN_FILE_NAME];
static int g_queue_count;
static int g_queue_state;

static lv_obj_t *g_confirm_root;

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static lv_obj_t *page_create(lv_obj_t *parent)
{
    lv_obj_t *page = lv_obj_create(parent);
    lv_obj_set_scrollable(page, true);
    lv_obj_set_scroll_dir(page, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_size(page, LV_PCT(100), PAGE_HEIGHT);
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 0, 0);
    lv_obj_set_style_pad_row(page, 6, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    return page;
}

static void update_hint(void)
{
    if (!g_hint)
        return;

    if (g_tab == 0) {
        if (g_file_count <= 0)
            lv_label_set_text(g_hint, "No files");
        else
            lv_label_set_text_fmt(g_hint, "Selected: %s", g_selected_file);
    } else if (g_tab == 1) {
        lv_label_set_text(g_hint, "Recent prints");
    } else {
        if (g_queue_count <= 0)
            lv_label_set_text(g_hint, "Queue empty");
        else if (g_queue_state == 2)
            lv_label_set_text(g_hint, "Queue paused");
        else if (g_queue_state == 3)
            lv_label_set_text(g_hint, "Queue printing");
        else
            lv_label_set_text(g_hint, "Queue ready");
    }
}

static void update_tabs(void)
{
    for (int i = 0; i < TAB_COUNT; i++) {
        lv_obj_set_style_text_color(g_tab_labels[i],
                                    i == g_tab ? THEME_ACCENT : THEME_TEXT2,
                                    0);
        lv_obj_set_style_bg_opa(g_tab_bars[i],
                                i == g_tab ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }

    lv_obj_set_hidden(g_files_page, g_tab != 0);
    lv_obj_set_hidden(g_history_page, g_tab != 1);
    lv_obj_set_hidden(g_queue_page, g_tab != 2);
    if (g_start_btn) {
        lv_obj_set_hidden(g_start_btn, g_tab == 1);
        if (g_start_lbl)
            lv_label_set_text(g_start_lbl,
                              g_tab == 0 ? "Start print" : "Start queue");
    }
    update_hint();
}

static void tab_cb(lv_event_t *e)
{
    g_tab = (int)(intptr_t)lv_event_get_user_data(e);
    update_tabs();
}

void print_set_tab(int tab)
{
    if (tab < 0 || tab >= TAB_COUNT)
        return;
    g_tab = tab;
    update_tabs();
}

static void build_tabs(lv_obj_t *parent)
{
    static const char *names[TAB_COUNT] = { "Files", "History", "Queue" };

    lv_obj_t *row = ui_row_create(parent, 8);
    lv_obj_set_height(row, 22);

    for (int i = 0; i < TAB_COUNT; i++) {
        lv_obj_t *tab = lv_obj_create(row);
        lv_obj_set_scrollable(tab, false);
        lv_obj_set_clickable(tab, true);
        lv_obj_set_size(tab, 56, 22);
        lv_obj_set_style_bg_color(tab, THEME_PRESSED, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
        lv_obj_set_style_radius(tab, 4, 0);
        lv_obj_set_style_pad_all(tab, 0, 0);
        lv_obj_set_style_pad_row(tab, 2, 0);
        lv_obj_set_style_border_width(tab, 0, 0);
        lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(tab, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        g_tab_labels[i] = theme_label(tab, names[i], THEME_FONT_TINY,
                                      i == 0 ? THEME_ACCENT : THEME_TEXT2);

        lv_obj_t *bar = lv_obj_create(tab);
        lv_obj_set_scrollable(bar, false);
        lv_obj_set_size(bar, 32, 2);
        lv_obj_set_style_bg_color(bar, THEME_ACCENT, 0);
        lv_obj_set_style_bg_opa(bar, i == 0 ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_pad_all(bar, 0, 0);
        g_tab_bars[i] = bar;

        lv_obj_add_event_cb(tab, tab_cb, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }
}

/* ------------------------------------------------------------------ */
/* File rows                                                           */
/* ------------------------------------------------------------------ */

static void update_selection(void)
{
    for (int i = 0; i < KSCREEN_MAX_FILES; i++) {
        if (!g_file_rows[i])
            continue;
        bool selected = (i == g_selected && i < g_file_count);
        lv_obj_set_style_border_color(
            g_file_rows[i], selected ? THEME_ACCENT : THEME_BORDER, 0);
        lv_obj_set_style_border_width(g_file_rows[i], selected ? 2 : 1, 0);
    }

    if (g_file_count <= 0) {
        g_selected_file[0] = '\0';
    } else {
        if (g_selected < 0 || g_selected >= g_file_count)
            g_selected = 0;
        memcpy(g_selected_file, g_files[g_selected],
               sizeof(g_selected_file));
        g_selected_file[sizeof(g_selected_file) - 1] = '\0';
    }
    update_hint();
}

static void file_row_cb(lv_event_t *e)
{
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    if (index < 0 || index >= g_file_count)
        return;
    g_selected = index;
    update_selection();
}

static void build_file_row(lv_obj_t *parent, int index)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_clickable(row, true);
    lv_obj_set_size(row, LV_PCT(100), 40);
    lv_obj_set_style_bg_color(row, THEME_SURFACE, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row, THEME_PRESSED, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(row, THEME_BORDER, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_pad_all(row, 6, 0);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *thumb = lv_obj_create(row);
    lv_obj_set_scrollable(thumb, false);
    lv_obj_set_size(thumb, 26, 26);
    lv_obj_set_style_bg_color(thumb, THEME_RAISED, 0);
    lv_obj_set_style_bg_opa(thumb, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(thumb, 5, 0);
    lv_obj_set_style_border_width(thumb, 0, 0);
    lv_obj_set_style_pad_all(thumb, 0, 0);
    lv_obj_t *icon = theme_label(thumb, LV_SYMBOL_FILE,
                                 THEME_FONT_TINY, THEME_MUTED);
    lv_obj_center(icon);

    lv_obj_t *col = lv_obj_create(row);
    lv_obj_set_scrollable(col, false);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, 0, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *name = theme_label(col, "", THEME_FONT_CAPTION, THEME_TEXT);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(name, LV_PCT(100));
    theme_label(col, "G-code", THEME_FONT_TINY, THEME_TEXT2);

    theme_label(row, LV_SYMBOL_RIGHT, THEME_FONT_TINY, THEME_TEXT2);

    lv_obj_add_event_cb(row, file_row_cb, LV_EVENT_CLICKED,
                        (void *)(intptr_t)index);
    lv_obj_set_hidden(row, true);

    g_file_rows[index] = row;
    g_file_names[index] = name;
}

/* ------------------------------------------------------------------ */
/* History / Queue rows                                                */
/* ------------------------------------------------------------------ */

static void build_info_row(lv_obj_t *parent, lv_obj_t **row_out,
                           lv_obj_t **name_out, lv_obj_t **status_out,
                           const char *status)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_size(row, LV_PCT(100), 40);
    lv_obj_set_style_bg_color(row, THEME_SURFACE, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(row, THEME_BORDER, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_pad_all(row, 6, 0);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *thumb = lv_obj_create(row);
    lv_obj_set_scrollable(thumb, false);
    lv_obj_set_size(thumb, 26, 26);
    lv_obj_set_style_bg_color(thumb, THEME_RAISED, 0);
    lv_obj_set_style_bg_opa(thumb, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(thumb, 5, 0);
    lv_obj_set_style_border_width(thumb, 0, 0);
    lv_obj_set_style_pad_all(thumb, 0, 0);
    lv_obj_t *icon = theme_label(thumb, LV_SYMBOL_FILE,
                                 THEME_FONT_TINY, THEME_MUTED);
    lv_obj_center(icon);

    lv_obj_t *col = lv_obj_create(row);
    lv_obj_set_scrollable(col, false);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, 0, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *name = theme_label(col, "", THEME_FONT_CAPTION, THEME_TEXT);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(name, LV_PCT(100));
    lv_obj_t *status_label = theme_label(col, status, THEME_FONT_TINY,
                                         THEME_TEXT2);

    lv_obj_set_hidden(row, true);
    *row_out = row;
    *name_out = name;
    *status_out = status_label;
}

/* ------------------------------------------------------------------ */
/* Start confirmation                                                  */
/* ------------------------------------------------------------------ */

static void confirm_close(void)
{
    if (g_confirm_root) {
        lv_obj_delete(g_confirm_root);
        g_confirm_root = NULL;
    }
}

static void confirm_no_cb(lv_event_t *e)
{
    (void)e;
    confirm_close();
}

static void confirm_yes_cb(lv_event_t *e)
{
    (void)e;
    confirm_close();
    if (g_selected_file[0])
        control_start_print(g_selected_file);
}

static void start_cb(lv_event_t *e)
{
    (void)e;
    if (g_tab == 2) {
        control_job_queue_start();
        return;
    }
    if (g_tab != 0 || !g_selected_file[0])
        return;

    confirm_close();

    lv_obj_t *root = lv_obj_create(lv_layer_top());
    g_confirm_root = root;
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

    theme_label(card, "Start print?", THEME_FONT_BODY, THEME_TEXT);
    lv_obj_t *file = theme_label(card, g_selected_file,
                                 THEME_FONT_CAPTION, THEME_TEXT2);
    lv_obj_set_width(file, LV_PCT(100));
    lv_label_set_long_mode(file, LV_LABEL_LONG_MODE_DOTS);

    lv_obj_t *row = ui_row_create(card, 8);
    lv_obj_set_height(row, 40);

    lv_obj_t *no = theme_button(row, "Cancel", false, false);
    lv_obj_set_flex_grow(no, 1);
    lv_obj_set_height(no, 40);
    lv_obj_add_event_cb(no, confirm_no_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *yes = theme_button(row, "Start", true, false);
    lv_obj_set_flex_grow(yes, 1);
    lv_obj_set_height(yes, 40);
    lv_obj_add_event_cb(yes, confirm_yes_cb, LV_EVENT_CLICKED, NULL);
}

/* ------------------------------------------------------------------ */
/* Live poll                                                           */
/* ------------------------------------------------------------------ */

static bool update_files(const kscreen_state_t *st)
{
    int count = st->file_count;
    if (count < 0)
        count = 0;
    if (count > KSCREEN_MAX_FILES)
        count = KSCREEN_MAX_FILES;

    bool changed = (count != g_file_count);
    if (!changed) {
        for (int i = 0; i < count; i++) {
            if (strncmp(g_files[i], st->files[i], KSCREEN_FILE_NAME) != 0) {
                changed = true;
                break;
            }
        }
    }
    if (!changed)
        return false;

    g_file_count = count;
    for (int i = 0; i < KSCREEN_MAX_FILES; i++) {
        if (i < count) {
            memcpy(g_files[i], st->files[i], sizeof(g_files[i]));
            g_files[i][sizeof(g_files[i]) - 1] = '\0';
            lv_label_set_text(g_file_names[i], g_files[i]);
            lv_obj_set_hidden(g_file_rows[i], false);
        } else {
            g_files[i][0] = '\0';
            lv_obj_set_hidden(g_file_rows[i], true);
        }
    }
    lv_obj_set_hidden(g_files_empty, count != 0);
    if (g_selected >= count)
        g_selected = 0;
    update_selection();
    return true;
}

static bool update_history(const kscreen_state_t *st)
{
    int count = st->history_count;
    if (count < 0)
        count = 0;
    if (count > KSCREEN_MAX_HISTORY)
        count = KSCREEN_MAX_HISTORY;

    bool changed = (count != g_hist_count);
    if (!changed) {
        for (int i = 0; i < count; i++) {
            if (strncmp(g_hist_files[i], st->history_files[i],
                        KSCREEN_FILE_NAME) != 0 ||
                strncmp(g_hist_status[i], st->history_status[i],
                        KSCREEN_HISTORY_STATUS) != 0) {
                changed = true;
                break;
            }
        }
    }
    if (!changed)
        return false;

    g_hist_count = count;
    for (int i = 0; i < KSCREEN_MAX_HISTORY; i++) {
        if (i < count) {
            memcpy(g_hist_files[i], st->history_files[i],
                   sizeof(g_hist_files[i]));
            g_hist_files[i][sizeof(g_hist_files[i]) - 1] = '\0';
            memcpy(g_hist_status[i], st->history_status[i],
                   sizeof(g_hist_status[i]));
            g_hist_status[i][sizeof(g_hist_status[i]) - 1] = '\0';
            lv_label_set_text(g_hist_names[i], g_hist_files[i]);
            lv_label_set_text(g_hist_states[i], g_hist_status[i]);
            lv_obj_set_hidden(g_hist_rows[i], false);
        } else {
            g_hist_files[i][0] = '\0';
            lv_obj_set_hidden(g_hist_rows[i], true);
        }
    }
    lv_obj_set_hidden(g_history_empty, count != 0);
    return true;
}

static bool update_queue(const kscreen_state_t *st)
{
    int count = st->queue_count;
    if (count < 0)
        count = 0;
    if (count > KSCREEN_MAX_QUEUE)
        count = KSCREEN_MAX_QUEUE;

    bool changed = (count != g_queue_count);
    if (!changed) {
        for (int i = 0; i < count; i++) {
            if (strncmp(g_queue_files[i], st->queue_files[i],
                        KSCREEN_FILE_NAME) != 0) {
                changed = true;
                break;
            }
        }
    }
    if (!changed)
        return false;

    g_queue_count = count;
    for (int i = 0; i < KSCREEN_MAX_QUEUE; i++) {
        if (i < count) {
            memcpy(g_queue_files[i], st->queue_files[i],
                   sizeof(g_queue_files[i]));
            g_queue_files[i][sizeof(g_queue_files[i]) - 1] = '\0';
            lv_label_set_text(g_queue_names[i], g_queue_files[i]);
            lv_obj_set_hidden(g_queue_rows[i], false);
        } else {
            g_queue_files[i][0] = '\0';
            lv_obj_set_hidden(g_queue_rows[i], true);
        }
    }
    lv_obj_set_hidden(g_queue_empty, count != 0);
    return true;
}

static void print_tick(lv_timer_t *timer)
{
    (void)timer;

    kscreen_state_t st;
    if (state_read(&st) != 0)
        return;

    ui_status_update_live(&g_status, &st);
    update_files(&st);
    update_history(&st);
    bool queue_changed = update_queue(&st);
    if (queue_changed || st.queue_state != g_queue_state) {
        g_queue_state = st.queue_state;
        if (g_tab == 2)
            update_hint();
    }
}

/* ------------------------------------------------------------------ */
/* Screen                                                              */
/* ------------------------------------------------------------------ */

lv_obj_t *print_create(void)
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
    lv_obj_set_style_pad_top(content, 6, 0);
    lv_obj_set_style_pad_bottom(content, 6, 0);

    theme_label(content, "Print", THEME_FONT_TITLE, THEME_TEXT);
    build_tabs(content);

    g_files_page = page_create(content);
    for (int i = 0; i < KSCREEN_MAX_FILES; i++)
        build_file_row(g_files_page, i);
    g_files_empty = theme_label(g_files_page, "No files",
                                THEME_FONT_CAPTION, THEME_TEXT2);
    lv_obj_set_width(g_files_empty, LV_PCT(100));
    lv_obj_set_style_text_align(g_files_empty, LV_TEXT_ALIGN_CENTER, 0);

    g_history_page = page_create(content);
    for (int i = 0; i < KSCREEN_MAX_HISTORY; i++)
        build_info_row(g_history_page, &g_hist_rows[i], &g_hist_names[i],
                       &g_hist_states[i], "");
    g_history_empty = theme_label(g_history_page, "No print history",
                                  THEME_FONT_CAPTION, THEME_TEXT2);
    lv_obj_set_width(g_history_empty, LV_PCT(100));
    lv_obj_set_style_text_align(g_history_empty, LV_TEXT_ALIGN_CENTER, 0);

    g_queue_page = page_create(content);
    for (int i = 0; i < KSCREEN_MAX_QUEUE; i++)
        build_info_row(g_queue_page, &g_queue_rows[i], &g_queue_names[i],
                       &g_queue_states[i], "Queued");
    g_queue_empty = theme_label(g_queue_page, "Queue empty",
                                THEME_FONT_CAPTION, THEME_TEXT2);
    lv_obj_set_width(g_queue_empty, LV_PCT(100));
    lv_obj_set_style_text_align(g_queue_empty, LV_TEXT_ALIGN_CENTER, 0);

    g_start_btn = theme_button(content, "Start print", true, false);
    lv_obj_set_size(g_start_btn, LV_PCT(100), 42);
    g_start_lbl = lv_obj_get_child(g_start_btn, 0);
    lv_obj_add_event_cb(g_start_btn, start_cb, LV_EVENT_CLICKED, NULL);

    g_hint = theme_label(content, "Selected: -", THEME_FONT_TINY,
                         THEME_TEXT2);
    lv_obj_set_width(g_hint, LV_PCT(100));
    lv_obj_set_style_text_align(g_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(g_hint, LV_LABEL_LONG_MODE_DOTS);

    g_tab = 0;
    update_tabs();

    lv_timer_create(print_tick, 500, NULL);
    ui_nav_create(scr, UI_SCREEN_PRINT);
    return scr;
}
