#include "ili9488.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <wiringPi.h>

#define DC_PIN  13
#define RST_PIN 8

/* 40 MHz gave the best stable throughput on this board; drop back to
 * 32000000 if the panel shows noise or corruption. */
#define SPI_SPEED_HZ 40000000u
#define SPI_CHUNK    4096

static int spi_fd;

static void spi_write(const uint8_t *buf, int len) {
    while (len > 0) {
        int n = len > SPI_CHUNK ? SPI_CHUNK : len;
        ssize_t written = write(spi_fd, buf, n);
        if (written != (ssize_t)n) { perror("spi write"); return; }
        buf += n;
        len -= n;
    }
}

static void cmd(uint8_t c) { digitalWrite(DC_PIN, LOW);  spi_write(&c, 1); }
static void data(const uint8_t *d, int len) { digitalWrite(DC_PIN, HIGH); spi_write(d, len); }

static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    cmd(0x2A); { uint8_t d[] = {x0>>8, x0&0xFF, x1>>8, x1&0xFF}; data(d, 4); }
    cmd(0x2B); { uint8_t d[] = {y0>>8, y0&0xFF, y1>>8, y1&0xFF}; data(d, 4); }
}

int ili9488_init(void) {
    if (wiringPiSetup() == -1) { fprintf(stderr, "wiringPi init failed\n"); return -1; }
    pinMode(DC_PIN, OUTPUT);
    pinMode(RST_PIN, OUTPUT);
    digitalWrite(DC_PIN, HIGH);
    digitalWrite(RST_PIN, HIGH);
    spi_fd = open("/dev/spidev3.0", O_RDWR);
    if (spi_fd < 0) { perror("open spidev"); return -1; }
    uint8_t mode = 0, bits = 8;
    uint32_t speed = SPI_SPEED_HZ;
    ioctl(spi_fd, SPI_IOC_WR_MODE, &mode);
    ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits);
    if (ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed) < 0)
        perror("ili9488: SPI speed");

    /* Let spidev accept 4 KB transfers instead of the 1 KB default
     * userspace chunking this driver used to do. */
#ifdef SPI_IOC_WR_BUFSIZ
    {
        uint32_t bufsiz = 65536;
        if (ioctl(spi_fd, SPI_IOC_WR_BUFSIZ, &bufsiz) < 0)
            fprintf(stderr, "ili9488: SPI bufsiz (using 4 KB writes)\n");
    }
#endif

    digitalWrite(RST_PIN, LOW);  usleep(20 * 1000);
    digitalWrite(RST_PIN, HIGH); usleep(150 * 1000);
    cmd(0x01); usleep(150 * 1000);

    cmd(0xE0); { uint8_t d[] = {0x00,0x03,0x09,0x08,0x16,0x0A,0x3F,0x78,0x4C,0x09,0x0A,0x08,0x16,0x1A,0x0F}; data(d, 15); }
    cmd(0xE1); { uint8_t d[] = {0x00,0x16,0x19,0x03,0x0F,0x05,0x32,0x45,0x46,0x04,0x0E,0x0D,0x35,0x37,0x0F}; data(d, 15); }
    cmd(0xC0); { uint8_t d[] = {0x17,0x15}; data(d, 2); }
    cmd(0xC1); { uint8_t d[] = {0x41}; data(d, 1); }
    cmd(0xC5); { uint8_t d[] = {0x00,0x12,0x80}; data(d, 3); }
    cmd(0x36); { uint8_t d[] = {0x88}; data(d, 1); }
    cmd(0x3A); { uint8_t d[] = {0x66}; data(d, 1); }
    cmd(0xB0); { uint8_t d[] = {0x00}; data(d, 1); }
    cmd(0xB1); { uint8_t d[] = {0xA0}; data(d, 1); }
    cmd(0xB4); { uint8_t d[] = {0x02}; data(d, 1); }
    cmd(0xB6); { uint8_t d[] = {0x02,0x02,0x3B}; data(d, 3); }
    cmd(0xB7); { uint8_t d[] = {0xC6}; data(d, 1); }

    cmd(0x11); usleep(150 * 1000);
    cmd(0x29); usleep(30 * 1000);

    ili9488_set_brightness(0xFF);
    return 0;
}

void ili9488_set_brightness(uint8_t level) {
    uint8_t ctrl = 0x24;  /* BCTRL on (bit 5), dimming off (bit 3), BL on (bit 2) */
    cmd(0x53); data(&ctrl, 1);
    cmd(0x51); data(&level, 1);
}

void ili9488_flush(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                   const uint8_t *rgb666, uint32_t nbytes) {
    set_window(x0, y0, x1, y1);
    cmd(0x2C);
    digitalWrite(DC_PIN, HIGH);
    spi_write(rgb666, nbytes);
}