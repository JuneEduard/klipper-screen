/*
 * theme.h — dark theme tokens and shared widgets for the Klipper screen.
 * Keep the values in sync with THEME.md.
 */

#ifndef UI_THEME_H
#define UI_THEME_H

#include "lvgl.h"

/* Surfaces */
#define THEME_BG            lv_color_hex(0x0C1014)
#define THEME_SURFACE       lv_color_hex(0x14181C)
#define THEME_RAISED        lv_color_hex(0x1C2428)
#define THEME_PRESSED       lv_color_hex(0x283038)
#define THEME_BORDER        lv_color_hex(0x303840)
#define THEME_BORDER_STRONG lv_color_hex(0x404C58)

/* Text */
#define THEME_TEXT          lv_color_hex(0xF4F8FC)
#define THEME_TEXT2         lv_color_hex(0xACB8C4)
#define THEME_MUTED         lv_color_hex(0x6C7884)
#define THEME_ON_ACCENT     lv_color_hex(0x041014)

/* Accent */
#define THEME_ACCENT        lv_color_hex(0x20C4D4)
#define THEME_ACCENT_PRESSED lv_color_hex(0x10909C)
#define THEME_ACCENT_SUBTLE lv_color_hex(0x0C2C34)

/* Status */
#define THEME_SUCCESS       lv_color_hex(0x3CDC84)
#define THEME_WARNING       lv_color_hex(0xFCE044)
#define THEME_ERROR         lv_color_hex(0xFC4C50)
#define THEME_INFO          lv_color_hex(0x4C9CFC)

/* Printer-specific */
#define THEME_HOTEND        lv_color_hex(0xFC6C38)
#define THEME_BED           lv_color_hex(0xF0A020)
#define THEME_FILAMENT      lv_color_hex(0xB878FC)
#define THEME_FAN           lv_color_hex(0x4C9CFC)
#define THEME_TRACK         lv_color_hex(0x283038)

/* Fonts (enable the matching LV_FONT_MONTSERRAT_* in lv_conf.h) */
#define THEME_FONT_DISPLAY  (&lv_font_montserrat_28)
#define THEME_FONT_TITLE    (&lv_font_montserrat_20)
#define THEME_FONT_BODY     (&lv_font_montserrat_16)
#define THEME_FONT_SMALL    (&lv_font_montserrat_14)
#define THEME_FONT_CAPTION  (&lv_font_montserrat_12)
#define THEME_FONT_TINY     (&lv_font_montserrat_10)

/* Apply the base screen styling (background, no scrollbars, no padding). */
void theme_apply_screen(lv_obj_t *scr);

/* Card container: surface fill, subtle border, rounded corners, flex column. */
lv_obj_t *theme_card(lv_obj_t *parent);

/* Label helper. */
lv_obj_t *theme_label(lv_obj_t *parent, const char *text,
                      const lv_font_t *font, lv_color_t color);

/*
 * Button helper.
 *   primary: filled accent button with dark text.
 *   danger:  dark surface button with a red outline and red text.
 */
lv_obj_t *theme_button(lv_obj_t *parent, const char *text,
                       bool primary, bool danger);

#endif /* UI_THEME_H */
