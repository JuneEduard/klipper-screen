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

void send_data(uint8_t* data, uint8_t len) {
    digitalWrite(13, 1);
    for (uint8_t i = 0; i < len; i++) {
        //printf("%x\n", *(data + i));
        write(fd, data + i, 1);
    }
    
}

void fill() {
    uint8_t cmd1[] = {0x00, 0x00, 0x01, 0xDF};
    uint8_t cmd2[] = {0x00, 0x00, 0x01, 0x3F}; 
    
    send_cmd(0x2A); // CASET: Column Address Set
    send_data(cmd1, 4); // start: 0x1234, end: 0x5678
    send_cmd(0x2B); // PASET: Page/Row Address Set 
    send_data(cmd2, 4); // start: 0x1234, end: 0x5678
    send_cmd(0x2C); // row addr
    digitalWrite(13, 1);
    uint8_t red[] = {0x00, 0x00, 0xFF};

    for(int i = 0; i < 480*320; i++) {
        send_data(red, 3);
    }
}

void init() {
    wiringPiSetup();
    pinMode(13, OUTPUT);
    pinMode(8, OUTPUT);

    digitalWrite(8, 0);
    delay(20);
    digitalWrite(8, 1);
    delay(150);

    send_cmd(0x01);
    delay(150);

    uint8_t cmd1[] = {0x00,0x03,0x09,0x08,0x16,0x0A,0x3F,0x78,0x4C,0x09,0x0A,0x08,0x16,0x1A,0x0F}; // 0xe0
    uint8_t cmd2[] = {0x00,0x16,0x19,0x03,0x0F,0x05,0x32,0x45,0x46,0x04,0x0E,0x0D,0x35,0x37,0x0F}; // 0xe1
    uint8_t cmd3[] = {0x17,0x15}; // 0xc0
    uint8_t cmd4[] = {0x41}; // 0xc1
    uint8_t cmd5[] = {0x00,0x12,0x80}; // 0xc5
    uint8_t cmd6[] = {0x28}; // 0x36
    uint8_t cmd7[] = {0x66}; // 0x66
    uint8_t cmd8[] = {0x00}; // 0xB0
    uint8_t cmd9[] = {0xA0}; // 0xB1
    uint8_t cmd10[] = {0x02}; // 0xB4
    uint8_t cmd11[] = {0x02, 0x02, 0x3B}; // 0xB6
    uint8_t cmd12[] = {0xC6}; // 0xB7
    uint8_t cmd13[] = {0xA9, 0x51, 0x2C, 0x82}; // 0xF7
    
    send_cmd(0xE0);
    send_data(cmd1, 15);
    send_cmd(0xE1);
    send_data(cmd2, 15);
    send_cmd(0xC0);
    send_data(cmd3, 2);
    send_cmd(0xC1);
    send_data(cmd4, 1);
    send_cmd(0xC5);
    send_data(cmd5, 3);
    send_cmd(0x36);
    send_data(cmd6, 1);
    send_cmd(0x3A);
    send_data(cmd7, 1);
    send_cmd(0xB0);
    send_data(cmd8, 1);
    send_cmd(0xB1);
    send_data(cmd9, 1);
    send_cmd(0xB4);
    send_data(cmd10, 1);
    send_cmd(0xB6);
    send_data(cmd11, 3);
    send_cmd(0xB7);
    send_data(cmd12, 1);
    send_cmd(0xF7);
    send_data(cmd13, 4);

    send_cmd(0x11);
    delay(150);
    send_cmd(0x29);
    delay(30);
    
    fill();
}

int main(void) {
    fd = open("/dev/spidev3.0", O_RDWR);
    if (fd < 0) {
        perror("open failed");
        return 1;
    }
    // Setup
    init();


    printf("done\n");
    close(fd);
    return 0;
}