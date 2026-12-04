#include "touch.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

#define X_MIN     300
#define X_MAX     3800
#define Y_MIN     200     // bottom edge
#define Y_MAX     3700    // top edge
#define SCREEN_W  320
#define SCREEN_H  480

static int spi_fd;

static uint16_t xpt_read(uint8_t cmd) {
    uint8_t tx[3] = {cmd, 0x00, 0x00};
    uint8_t rx[3] = {0x00, 0x00, 0x00};
    struct spi_ioc_transfer tr = {
        .tx_buf = (unsigned long)tx,
        .rx_buf = (unsigned long)rx,
        .len = 3,
        .speed_hz = 2000000,
        .bits_per_word = 8,
    };
    if (ioctl(spi_fd, SPI_IOC_MESSAGE(1), &tr) < 0) return 0;
    uint16_t v = ((uint16_t)rx[1] << 8) | rx[2];
    return (v >> 3) & 0x0FFF;
}

int touch_init(void) {
    spi_fd = open("/dev/spidev3.1", O_RDWR);
    if (spi_fd < 0) { perror("open spidev3.1"); return -1; }
    uint8_t mode = 0, bits = 8;
    uint32_t speed = 2000000;
    ioctl(spi_fd, SPI_IOC_WR_MODE, &mode);
    ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits);
    ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed);
    return 0;
}

bool touch_read(int16_t *x, int16_t *y) {
    uint16_t rx = xpt_read(0xD0);
    uint16_t ry = xpt_read(0x90);
    //printf("raw: %4u %4u\n", rx, ry);   // DEBUG

    // idle = floating rails: X reads 0, Y reads 4095
    if (rx < 150 || rx > 3900 || ry < 100 || ry > 3950)
        return false;

    int32_t sx = ((int32_t)rx - X_MIN) * (SCREEN_W - 1) / (X_MAX - X_MIN);
    int32_t sy = (Y_MAX - (int32_t)ry) * (SCREEN_H - 1) / (Y_MAX - Y_MIN);
    if (sx < 0) sx = 0;
    if (sx >= SCREEN_W) sx = SCREEN_W - 1;
    if (sy < 0) sy = 0;
    if (sy >= SCREEN_H) sy = SCREEN_H - 1;
    *x = sx;
    *y = sy;
    return true;
}