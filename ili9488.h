#ifndef ILI9488_H
#define ILI9488_H
#include <stdint.h>

int  ili9488_init(void);   // GPIO + SPI + panel init, returns 0 on success
void ili9488_flush(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                   const uint8_t *rgb666, uint32_t nbytes);
#endif
