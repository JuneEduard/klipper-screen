#define _GNU_SOURCE

#include "control.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int control_send(const char *json)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, KSCREEN_CONTROL_SOCKET,
            sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(fd);
        return -1;
    }

    size_t len = strlen(json);
    char buf[1024];
    if (len + 1 > sizeof(buf)) {
        close(fd);
        return -1;
    }
    memcpy(buf, json, len);
    buf[len] = '\n';

    ssize_t sent = write(fd, buf, len + 1);
    close(fd);
    return sent == (ssize_t)(len + 1) ? 0 : -1;
}

static int json_escape(const char *src, char *dst, size_t dst_size)
{
    size_t out = 0;

    for (; *src; src++) {
        unsigned char ch = (unsigned char)*src;
        const char *rep = NULL;
        char tmp[8];

        switch (ch) {
        case '"':  rep = "\\\""; break;
        case '\\': rep = "\\\\"; break;
        case '\n': rep = "\\n";  break;
        case '\r': rep = "\\r";  break;
        case '\t': rep = "\\t";  break;
        default:
            if (ch < 0x20) {
                snprintf(tmp, sizeof(tmp), "\\u%04x", ch);
                rep = tmp;
            } else {
                if (out + 1 >= dst_size)
                    return -1;
                dst[out++] = (char)ch;
                continue;
            }
        }

        size_t n = strlen(rep);
        if (out + n >= dst_size)
            return -1;
        memcpy(dst + out, rep, n);
        out += n;
    }

    if (out >= dst_size)
        return -1;
    dst[out] = '\0';
    return 0;
}

int control_gcode(const char *script)
{
    char escaped[384];
    char json[448];

    if (!script || json_escape(script, escaped, sizeof(escaped)) < 0)
        return -1;

    int len = snprintf(json, sizeof(json),
                       "{\"op\":\"gcode\",\"script\":\"%s\"}", escaped);
    if (len < 0 || (size_t)len >= sizeof(json))
        return -1;
    return control_send(json);
}

int control_pause(void) { return control_send("{\"op\":\"pause\"}"); }
int control_resume(void) { return control_send("{\"op\":\"resume\"}"); }
int control_cancel(void) { return control_send("{\"op\":\"cancel\"}"); }
int control_estop(void) { return control_send("{\"op\":\"estop\"}"); }

int control_start_print(const char *filename)
{
    char escaped[192];
    char json[256];

    if (!filename || json_escape(filename, escaped, sizeof(escaped)) < 0)
        return -1;

    int len = snprintf(json, sizeof(json),
                       "{\"op\":\"start_print\",\"filename\":\"%s\"}",
                       escaped);
    if (len < 0 || (size_t)len >= sizeof(json))
        return -1;
    return control_send(json);
}

int control_home(const char *axes)
{
    char script[32];
    if (axes && axes[0])
        snprintf(script, sizeof(script), "G28 %s", axes);
    else
        snprintf(script, sizeof(script), "G28");
    return control_gcode(script);
}

int control_jog(char axis, double distance, double speed)
{
    char script[96];
    snprintf(script, sizeof(script),
             "G91\nG1 %c%.3f F%.0f\nG90", axis, distance, speed);
    return control_gcode(script);
}

int control_set_heat(const char *heater, double target)
{
    char script[96];
    snprintf(script, sizeof(script),
             "SET_HEATER_TEMPERATURE HEATER=%s TARGET=%.1f",
             heater, target);
    return control_gcode(script);
}

int control_disable_steppers(void)
{
    return control_gcode("M84");
}

int control_z_adjust(double delta)
{
    char script[96];
    snprintf(script, sizeof(script),
             "SET_GCODE_OFFSET Z_ADJUST=%.3f MOVE=1", delta);
    return control_gcode(script);
}

int control_fan(int percent)
{
    if (percent <= 0)
        return control_gcode("M107");
    if (percent > 100)
        percent = 100;

    char script[32];
    int value = (percent * 255 + 50) / 100;
    snprintf(script, sizeof(script), "M106 S%d", value);
    return control_gcode(script);
}

int control_speed(int percent)
{
    char script[32];
    snprintf(script, sizeof(script), "M220 S%d", percent);
    return control_gcode(script);
}

int control_flow(int percent)
{
    char script[32];
    snprintf(script, sizeof(script), "M221 S%d", percent);
    return control_gcode(script);
}

int control_firmware_restart(void)
{
    return control_send("{\"op\":\"firmware_restart\"}");
}

int control_reboot(void)
{
    return control_send("{\"op\":\"reboot\"}");
}

int control_shutdown(void)
{
    return control_send("{\"op\":\"shutdown\"}");
}

int control_job_queue_start(void)
{
    return control_send("{\"op\":\"job_queue_start\"}");
}
