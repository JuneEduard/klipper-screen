#ifndef TOUCH_H
#define TOUCH_H
#include <stdint.h>
#include <stdbool.h>

int  touch_init(void);                      // open spidev3.1
bool touch_read(int16_t *x, int16_t *y);    // true if pressed; fills screen coords
#endif