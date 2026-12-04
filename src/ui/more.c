/*
 * more.c — More screen: macros, filament, bed mesh, system, settings.
 * Opens modal action lists; commands go through the bridge.
 */

#include "ui/ui.h"
#include "ui/theme.h"
#include "control.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static ui_status_widgets_t g_status;

static lv_obj_t *g_conn_dot;
static lv_obj_t *g_conn_label;
static lv_obj_t *g_filament_label;

static lv_obj_t *g_modal_root;
static void (*g_modal_cb)(int);
static char g_modal_items[KSCREEN_MAX_MACROS][KSCREEN_MACRO_NAME];
static const char *g_modal_ptrs[KSCREEN_MAX_MACROS];

/* ------------------------------------------------------------------ */
/* Modal list                                                          */
/* ------------------------------------------------------------------ */

static void modal_close(void)
{
    if (g_modal_root) {
        lv_obj_delete(g_modal_root);
        g_modal_root = NULL;
    }
    g_modal_cb = NULL;
}

static void modal_item_cb(lv_event_t *e)
{
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    void (*callback)(int) = g_modal_cb;
    modal_close();
    if (callback)
        callback(index);
}

static void modal_close_cb(lv_event_t *e)
{
    (void)e;
    modal_close();
}

static void open_modal(const char *title, const char *message,
                       const char *const *items, int count,
                       void (*callback)(int))
{
    modal_close();

    lv_obj_t *root = lv_obj_create(lv_layer_top());
    g_modal_root = root;
    g_modal_cb = callback;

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
    lv_obj_set_style_pad_row(card, 6, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    theme_label(card, title, THEME_FONT_BODY, THEME_TEXT);

    if (message) {
        lv_obj_t *msg = theme_label(card, message, THEME_FONT_TINY,
                                    callback ? THEME_WARNING : THEME_TEXT2);
        lv_obj_set_width(msg, LV_PCT(100));
        lv_label_set_long_mode(msg, LV_LABEL_LONG_MODE_WRAP);
    }

    for (int i = 0; i < count; i++) {
        lv_obj_t *btn = lv_button_create(card);
        lv_obj_set_scrollable(btn, false);
        lv_obj_set_size(btn, LV_PCT(100), 34);
        lv_obj_set_style_bg_color(btn, THEME_RAISED, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(btn, THEME_PRESSED, LV_STATE_PRESSED);
        lv_obj_set_style_border_width(btn, 0, 0);
        lv_obj_set_style_radius(btn, 8, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);

        lv_obj_t *label = theme_label(btn, items[i], THEME_FONT_CAPTION,
                                      THEME_TEXT);
        lv_obj_set_width(label, LV_PCT(100));
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_center(label);

        lv_obj_add_event_cb(btn, modal_item_cb, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    lv_obj_t *close = theme_button(card, "Cancel", false, false);
    lv_obj_set_size(close, LV_PCT(100), 34);
    lv_obj_add_event_cb(close, modal_close_cb, LV_EVENT_CLICKED, NULL);
}

/* ------------------------------------------------------------------ */
/* Actions                                                             */
/* ------------------------------------------------------------------ */

static void macro_action(int index)
{
    if (index >= 0 && index < KSCREEN_MAX_MACROS && g_modal_ptrs[index])
        control_gcode(g_modal_ptrs[index]);
}

void more_open_macros(void)
{
    kscreen_state_t st;
    if (state_read(&st) != 0 || st.macro_count <= 0) {
        open_modal("Macros", "No user macros found.", NULL, 0, NULL);
        return;
    }

    int count = st.macro_count;
    if (count > KSCREEN_MAX_MACROS)
        count = KSCREEN_MAX_MACROS;
    for (int i = 0; i < count; i++) {
        memcpy(g_modal_items[i], st.macros[i], KSCREEN_MACRO_NAME);
        g_modal_items[i][KSCREEN_MACRO_NAME - 1] = '\0';
        g_modal_ptrs[i] = g_modal_items[i];
    }
    open_modal("Macros", NULL, g_modal_ptrs, count, macro_action);
}

static void open_filament(void)
{
    static const char *wanted[] = {
        "LOAD_FILAMENT", "UNLOAD_FILAMENT", "M600"
    };
    kscreen_state_t st;

    if (state_read(&st) != 0 || st.macro_count <= 0) {
        open_modal("Filament", "No filament macros configured.",
                   NULL, 0, NULL);
        return;
    }

    int count = 0;
    for (int w = 0; w < 3; w++) {
        for (int i = 0; i < st.macro_count && i < KSCREEN_MAX_MACROS; i++) {
            if (strcmp(st.macros[i], wanted[w]) == 0) {
                memcpy(g_modal_items[count], st.macros[i],
                       KSCREEN_MACRO_NAME);
                g_modal_items[count][KSCREEN_MACRO_NAME - 1] = '\0';
                g_modal_ptrs[count] = g_modal_items[count];
                count++;
                break;
            }
        }
    }

    if (count == 0) {
        open_modal("Filament",
                   "Add LOAD_FILAMENT / UNLOAD_FILAMENT macros to printer.cfg.",
                   NULL, 0, NULL);
        return;
    }
    open_modal("Filament", NULL, g_modal_ptrs, count, macro_action);
}

static lv_color_t mesh_color(int32_t z, int32_t lo, int32_t hi)
{
    if (hi <= lo)
        return lv_color_hex(0x444C54);

    int t = (int)(((int64_t)(z - lo) * 100) / (hi - lo));
    if (t < 20) return lv_color_hex(0x3070FC);
    if (t < 40) return lv_color_hex(0x6C9CFC);
    if (t < 60) return lv_color_hex(0xA8C8FC);
    if (t < 80) return lv_color_hex(0xFC9C58);
    return lv_color_hex(0xFC5444);
}

void more_open_mesh_view(void)
{
    kscreen_state_t st;
    if (state_read(&st) != 0 || st.mesh_rows <= 0 || st.mesh_cols <= 0) {
        open_modal("Bed mesh",
                   "No mesh data. Run a calibration or load a profile.",
                   NULL, 0, NULL);
        return;
    }

    int rows = st.mesh_rows;
    int cols = st.mesh_cols;
    if (rows > KSCREEN_MAX_MESH)
        rows = KSCREEN_MAX_MESH;
    if (cols > KSCREEN_MAX_MESH)
        cols = KSCREEN_MAX_MESH;

    int32_t lo = st.mesh_z_um[0][0];
    int32_t hi = st.mesh_z_um[0][0];
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int32_t z = st.mesh_z_um[r][c];
            if (z < lo) lo = z;
            if (z > hi) hi = z;
        }
    }

    modal_close();

    lv_obj_t *root = lv_obj_create(lv_layer_top());
    g_modal_root = root;
    g_modal_cb = NULL;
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
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    theme_label(card, "Bed mesh", THEME_FONT_BODY, THEME_TEXT);

    lv_obj_t *grid = lv_obj_create(card);
    lv_obj_set_size(grid, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_set_style_pad_row(grid, 2, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_COLUMN);

    for (int r = 0; r < rows; r++) {
        lv_obj_t *row = lv_obj_create(grid);
        lv_obj_set_scrollable(row, false);
        lv_obj_set_size(row, LV_SIZE_CONTENT, 24);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_pad_column(row, 2, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);

        for (int c = 0; c < cols; c++) {
            lv_obj_t *cell = lv_obj_create(row);
            lv_obj_set_scrollable(cell, false);
            lv_obj_set_size(cell, 24, 24);
            lv_obj_set_style_bg_color(
                cell, mesh_color(st.mesh_z_um[r][c], lo, hi), 0);
            lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
            lv_obj_set_style_radius(cell, 3, 0);
            lv_obj_set_style_border_width(cell, 0, 0);
            lv_obj_set_style_pad_all(cell, 0, 0);
        }
    }

    char range[64];
    snprintf(range, sizeof(range), "min %+.2f mm   max %+.2f mm",
             lo / 1000.0, hi / 1000.0);
    lv_obj_t *range_label = theme_label(card, range, THEME_FONT_TINY,
                                        THEME_TEXT2);
    lv_obj_set_width(range_label, LV_PCT(100));
    lv_obj_set_style_text_align(range_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *close = theme_button(card, "Close", false, false);
    lv_obj_set_size(close, LV_PCT(100), 34);
    lv_obj_add_event_cb(close, modal_close_cb, LV_EVENT_CLICKED, NULL);
}

static void mesh_action(int index)
{
    switch (index) {
    case 0: more_open_mesh_view(); break;
    case 1: control_gcode("BED_MESH_CALIBRATE"); break;
    case 2: control_gcode("BED_MESH_PROFILE SAVE=default\nSAVE_CONFIG"); break;
    case 3: control_gcode("BED_MESH_PROFILE LOAD=default"); break;
    case 4: control_gcode("BED_MESH_CLEAR"); break;
    default: break;
    }
}

static void open_mesh(void)
{
    static const char *items[] = {
        "Show current mesh",
        "Calibrate mesh",
        "Save 'default' profile",
        "Load 'default' profile",
        "Clear mesh"
    };
    open_modal("Bed mesh",
               "Calibration moves the toolhead. Keep the bed clear.",
               items, 5, mesh_action);
}

static void system_action(int index)
{
    if (index == 0)
        control_firmware_restart();
    else if (index == 1)
        control_reboot();
    else if (index == 2)
        control_shutdown();
}

static void open_system(void)
{
    static const char *items[] = {
        "Firmware restart",
        "Host reboot",
        "Host shutdown"
    };
    open_modal("System", "This interrupts Klipper or the host.",
               items, 3, system_action);
}

static void open_settings(void)
{
    kscreen_state_t st;
    bool online = state_read(&st) == 0 && st.connected;
    char message[160];

    snprintf(message, sizeof(message),
             "klipper-screen\nLVGL 9.6 | 320x480 portrait\nBridge: %s",
             online ? "connected" : "offline");
    open_modal("Settings", message, NULL, 0, NULL);
}

/* ------------------------------------------------------------------ */
/* Menu rows                                                           */
/* ------------------------------------------------------------------ */

static void menu_row(lv_obj_t *parent, const char *symbol, const char *name,
                     lv_event_cb_t cb)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_scrollable(row, false);
    lv_obj_set_clickable(row, true);
    lv_obj_set_size(row, LV_PCT(100), 42);
    lv_obj_set_style_bg_color(row, THEME_SURFACE, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row, THEME_PRESSED, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(row, THEME_BORDER, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_pad_all(row, 8, 0);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *icon = lv_obj_create(row);
    lv_obj_set_scrollable(icon, false);
    lv_obj_set_size(icon, 24, 24);
    lv_obj_set_style_bg_color(icon, THEME_RAISED, 0);
    lv_obj_set_style_bg_opa(icon, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(icon, 6, 0);
    lv_obj_set_style_border_width(icon, 0, 0);
    lv_obj_set_style_pad_all(icon, 0, 0);
    lv_obj_t *glyph = theme_label(icon, symbol, THEME_FONT_TINY,
                                  THEME_ACCENT);
    lv_obj_center(glyph);

    lv_obj_t *label = theme_label(row, name, THEME_FONT_CAPTION, THEME_TEXT);
    lv_obj_set_flex_grow(label, 1);

    theme_label(row, LV_SYMBOL_RIGHT, THEME_FONT_CAPTION, THEME_TEXT2);

    lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, NULL);
}

static void macros_cb(lv_event_t *e) { (void)e; more_open_macros(); }
static void filament_cb(lv_event_t *e) { (void)e; open_filament(); }
static void mesh_cb(lv_event_t *e) { (void)e; open_mesh(); }
static void system_cb(lv_event_t *e) { (void)e; open_system(); }
static void settings_cb(lv_event_t *e) { (void)e; open_settings(); }

/* ------------------------------------------------------------------ */
/* Live poll                                                           */
/* ------------------------------------------------------------------ */

static void more_tick(lv_timer_t *timer)
{
    (void)timer;

    kscreen_state_t st;
    int ok = state_read(&st);
    if (ok == 0)
        ui_status_update_live(&g_status, &st);

    bool online = ok == 0 && st.connected;
    if (g_conn_dot)
        lv_obj_set_style_bg_color(g_conn_dot,
                                  online ? THEME_SUCCESS : THEME_MUTED, 0);
    if (g_conn_label)
        lv_label_set_text(g_conn_label, online ? "Moonraker connected"
                                               : "Moonraker offline");

    if (g_filament_label) {
        if (ok != 0 || st.filament_present < 0) {
            lv_label_set_text(g_filament_label, "Filament n/a");
            lv_obj_set_style_text_color(g_filament_label, THEME_MUTED, 0);
        } else if (st.filament_present == 0) {
            lv_label_set_text(g_filament_label, "Filament runout");
            lv_obj_set_style_text_color(g_filament_label, THEME_WARNING, 0);
        } else {
            lv_label_set_text(g_filament_label, "Filament OK");
            lv_obj_set_style_text_color(g_filament_label, THEME_SUCCESS, 0);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Screen                                                              */
/* ------------------------------------------------------------------ */

lv_obj_t *more_create(void)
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

    theme_label(content, "More", THEME_FONT_TITLE, THEME_TEXT);

    menu_row(content, LV_SYMBOL_PLAY, "Macros", macros_cb);
    menu_row(content, LV_SYMBOL_DRIVE, "Filament", filament_cb);
    menu_row(content, LV_SYMBOL_LIST, "Bed mesh", mesh_cb);
    menu_row(content, LV_SYMBOL_POWER, "System", system_cb);
    menu_row(content, LV_SYMBOL_SETTINGS, "Settings", settings_cb);

    lv_obj_t *footer = ui_row_create(content, 6);
    lv_obj_set_height(footer, 14);

    g_conn_dot = lv_obj_create(footer);
    lv_obj_set_scrollable(g_conn_dot, false);
    lv_obj_set_size(g_conn_dot, 7, 7);
    lv_obj_set_style_radius(g_conn_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(g_conn_dot, THEME_SUCCESS, 0);
    lv_obj_set_style_bg_opa(g_conn_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_conn_dot, 0, 0);
    lv_obj_set_style_pad_all(g_conn_dot, 0, 0);

    g_conn_label = theme_label(footer, "Moonraker connected",
                               THEME_FONT_TINY, THEME_TEXT2);
    g_filament_label = theme_label(footer, "Filament n/a",
                                   THEME_FONT_TINY, THEME_MUTED);
    ui_spacer_create(footer);
    theme_label(footer, "v0.12", THEME_FONT_TINY, THEME_MUTED);

    lv_timer_create(more_tick, 500, NULL);
    ui_nav_create(scr, UI_SCREEN_MORE);
    return scr;
}
