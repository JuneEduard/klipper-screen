/*
 * control.h — commands from the C app to the Python bridge.
 *
 * One newline-delimited JSON object per connection over a Unix socket.
 * The bridge maps ops to Moonraker JSON-RPC calls.
 */

#ifndef KSCREEN_CONTROL_H
#define KSCREEN_CONTROL_H

#define KSCREEN_CONTROL_SOCKET "/tmp/kscreen-control.sock"

/* Print control. */
int control_pause(void);
int control_resume(void);
int control_cancel(void);
int control_estop(void);
int control_start_print(const char *filename);

/* G-code and typed helpers. */
int control_gcode(const char *script);
int control_home(const char *axes);       /* "" = all, or "X", "X Y", ... */
int control_jog(char axis, double distance, double speed);
int control_set_heat(const char *heater, double target);
int control_disable_steppers(void);
int control_z_adjust(double delta);
int control_fan(int percent);
int control_speed(int percent);
int control_flow(int percent);

/* System actions. */
int control_firmware_restart(void);
int control_reboot(void);
int control_shutdown(void);
int control_job_queue_start(void);

#endif /* KSCREEN_CONTROL_H */
