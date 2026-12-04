#ifndef UI_UI_H
#define UI_UI_H

#include "lvgl.h"
#include "state.h"

typedef enum {
    UI_SCREEN_HOME = 0,
    UI_SCREEN_PRINT,
    UI_SCREEN_PREPARE,
    UI_SCREEN_TUNE,
    UI_SCREEN_MORE,
    UI_SCREEN_COUNT
} ui_screen_t;

typedef struct {
    const char *state_label;   /* e.g. "Printing" */
    lv_color_t state_color;    /* dot color */
    const char *progress;      /* "42%", or NULL to show "Klipper" */
    const char *nozzle;        /* "210 / 210°" */
    const char *bed;           /* "60 / 60°" */
    const char *eta;           /* "ETA 1h 12m" */
    const char *layer;         /* "Layer 3/10" */
} ui_status_t;

/* Optional output pointers so a screen can update live values. */
typedef struct {
    lv_obj_t *dot;
    lv_obj_t *state;
    lv_obj_t *progress;
    lv_obj_t *nozzle;
    lv_obj_t *bed;
    lv_obj_t *eta;
    lv_obj_t *layer;
} ui_status_widgets_t;

/* Shared layout pieces. */
lv_obj_t *ui_screen_create(void);
lv_obj_t *ui_content_create(lv_obj_t *parent);
lv_obj_t *ui_row_create(lv_obj_t *parent, int32_t gap);
lv_obj_t *ui_spacer_create(lv_obj_t *parent);
lv_obj_t *ui_status_bar_create(lv_obj_t *parent, const ui_status_t *st,
                               ui_status_widgets_t *out);
lv_obj_t *ui_nav_create(lv_obj_t *parent, ui_screen_t active);

/* Apply a live bridge snapshot to a status bar. */
void ui_status_update_live(ui_status_widgets_t *w, const kscreen_state_t *st);

/* Logs "[ui] <name>" — used by demo buttons until the bridge exists. */
void ui_action_cb(lv_event_t *e);

/* Screen manager. */
void ui_init(void);
void ui_show(ui_screen_t screen);

/* Screen constructors (each returns a screen, does not load it). */
lv_obj_t *home_create(void);
lv_obj_t *print_create(void);
lv_obj_t *prepare_create(void);
lv_obj_t *tune_create(void);
lv_obj_t *more_create(void);

/* Test hooks for headless previews. */
void home_open_cancel_confirm(void);
void more_open_macros(void);
void more_open_mesh_view(void);
void print_set_tab(int tab);

#endif /* UI_UI_H */
