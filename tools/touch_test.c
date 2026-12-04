// touch_test.c — prove the HR2046/XPT2046 answers back
#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

static int spi_fd;

static uint16_t xpt2046_read(uint8_t cmd) {
    uint8_t tx[3] = {cmd, 0x00, 0x00};
    uint8_t rx[3] = {0x00, 0x00, 0x00};
    struct spi_ioc_transfer tr = {
        .tx_buf = (unsigned long)tx,
        .rx_buf = (unsigned long)rx,   // <-- full-duplex: we read the answer here
        .len = 3,
        .speed_hz = 2000000,           // XPT2046 max is 2 MHz (it's a 125 kHz ADC)
        .bits_per_word = 8,
    };
    if (ioctl(spi_fd, SPI_IOC_MESSAGE(1), &tr) < 0) {
        perror("spi transfer");
        return 0;
    }
    uint16_t v = ((uint16_t)rx[1] << 8) | rx[2];
    return (v >> 3) & 0x0FFF;          // 12-bit answer: skip 1 leading + 3 trailing bits
}

int main(void) {
    spi_fd = open("/dev/spidev3.1", O_RDWR);
    if (spi_fd < 0) { perror("open spidev3.1"); return 1; }
    uint8_t mode = 0, bits = 8;
    uint32_t speed = 2000000;
    ioctl(spi_fd, SPI_IOC_WR_MODE, &mode);
    ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits);
    ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed);

    while (1) {
        uint16_t a = xpt2046_read(0xD0);
        uint16_t b = xpt2046_read(0x90);
        printf("0xD0=%4u  0x90=%4u\n", a, b);
        usleep(100 * 1000);   // 10 Hz
    }
    return 0;
}