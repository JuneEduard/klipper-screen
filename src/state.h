/*
 * state.h — shared-memory snapshot written by the Python bridge and read by
 * the C/LVGL app.
 *
 * Layout must match bridge/moonraker_bridge.py exactly:
 *   <26i128s128s16s16s   (392 bytes, little-endian)
 *
 * The bridge uses a seqlock: seq is odd while a write is in progress, even
 * when the snapshot is stable.
 */

#ifndef KSCREEN_STATE_H
#define KSCREEN_STATE_H

#include <stdint.h>

#define KSCREEN_SHM_NAME "/kscreen_state"
#define KSCREEN_MAGIC    0x4B534352 /* "KSCR" */
#define KSCREEN_VERSION  6

#define KSCREEN_MAX_FILES 8
#define KSCREEN_FILE_NAME 96
#define KSCREEN_MAX_MACROS 8
#define KSCREEN_MACRO_NAME 48
#define KSCREEN_MAX_HISTORY 5
#define KSCREEN_MAX_QUEUE 5
#define KSCREEN_HISTORY_STATUS 16
#define KSCREEN_MAX_MESH 9

typedef struct {
    int32_t magic;
    int32_t version;
    int32_t seq;

    int32_t connected;        /* bridge is connected to Moonraker */
    int32_t klippy_state;     /* 0 unknown, 1 ready, 2 startup, 3 error,
                                 4 shutdown, 5 disconnected */
    int32_t print_state;      /* 0 standby, 1 printing, 2 paused, 3 complete,
                                 4 error, 5 cancelled */

    int32_t progress_permille;/* 0..1000 */
    int32_t print_sec;        /* print_duration */
    int32_t total_sec;        /* total_duration */
    int32_t eta_sec;          /* estimated remaining seconds */
    int32_t filament_mm;

    int32_t nozzle_temp_c10;
    int32_t nozzle_target_c10;
    int32_t bed_temp_c10;
    int32_t bed_target_c10;

    int32_t fan_pct;
    int32_t speed_pct;
    int32_t flow_pct;
    int32_t z_offset_um;

    int32_t pos_um[3];        /* X, Y, Z in micrometres */
    int32_t homed_axes;       /* bit0 X, bit1 Y, bit2 Z */

    int32_t layer_current;
    int32_t layer_total;

    int32_t update_ms;

    char filename[128];
    char state_message[128];
    char eta_text[16];
    char layer_text[16];

    int32_t file_count;
    char files[KSCREEN_MAX_FILES][KSCREEN_FILE_NAME];

    int32_t macro_count;
    char macros[KSCREEN_MAX_MACROS][KSCREEN_MACRO_NAME];

    int32_t history_count;
    char history_files[KSCREEN_MAX_HISTORY][KSCREEN_FILE_NAME];
    char history_status[KSCREEN_MAX_HISTORY][KSCREEN_HISTORY_STATUS];

    int32_t queue_count;
    char queue_files[KSCREEN_MAX_QUEUE][KSCREEN_FILE_NAME];

    int32_t mesh_rows;
    int32_t mesh_cols;
    int32_t mesh_z_um[KSCREEN_MAX_MESH][KSCREEN_MAX_MESH];

    int32_t filament_present; /* -1 unknown, 0 runout, 1 detected */
    int32_t queue_state;      /* 0 unknown, 1 ready, 2 paused, 3 printing */
} kscreen_state_t;

/* Open the shared-memory segment. Returns 0 on success, -1 if absent. */
int state_open(void);
void state_close(void);

/*
 * Copy a stable snapshot. Returns 0 on success, -1 if the bridge is not
 * running, the magic/version is wrong, or the seqlock never settled.
 */
int state_read(kscreen_state_t *out);

#endif /* KSCREEN_STATE_H */
