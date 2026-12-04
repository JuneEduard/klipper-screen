#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <wiringPi.h>
#include <stdint.h>

int fd;

void send_cmd(uint8_t byte) {
    digitalWrite(13, 0);
    write(fd, &byte, 1);
}

void send_data(uint8_t byte) {
    digitalWrite(13, 1);
    write(fd, &byte, 1);
}

int main(void) {
    fd = open("/dev/spidev3.0", O_RDWR);
    if (fd < 0) {
        perror("open failed");
        return 1;
    }
    wiringPiSetup();
    pinMode(13, OUTPUT);

    send_cmd(0x01);
    send_data(0x01);
    printf("done\n");
    close(fd);
    return 0;
}