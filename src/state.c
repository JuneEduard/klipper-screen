#define _GNU_SOURCE

#include "state.h"

#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static kscreen_state_t *g_state;
static int g_fd = -1;

int state_open(void)
{
    if (g_state)
        return 0;

    g_fd = shm_open(KSCREEN_SHM_NAME, O_RDONLY, 0);
    if (g_fd < 0)
        return -1;

    void *p = mmap(NULL, sizeof(kscreen_state_t), PROT_READ, MAP_SHARED,
                   g_fd, 0);
    if (p == MAP_FAILED) {
        close(g_fd);
        g_fd = -1;
        return -1;
    }

    g_state = (kscreen_state_t *)p;
    return 0;
}

void state_close(void)
{
    if (g_state) {
        munmap(g_state, sizeof(kscreen_state_t));
        g_state = NULL;
    }
    if (g_fd >= 0) {
        close(g_fd);
        g_fd = -1;
    }
}

int state_read(kscreen_state_t *out)
{
    if (!g_state && state_open() < 0)
        return -1;

    volatile kscreen_state_t *shared = g_state;

    for (int attempt = 0; attempt < 8; attempt++) {
        int32_t s1 = shared->seq;
        if (s1 & 1)
            continue;

        __sync_synchronize();
        memcpy(out, g_state, sizeof(*out));
        __sync_synchronize();

        int32_t s2 = shared->seq;
        if (s1 == s2 && !(s2 & 1)) {
            if (out->magic != KSCREEN_MAGIC ||
                out->version != KSCREEN_VERSION)
                return -1;
            return 0;
        }
    }
    return -1;
}
