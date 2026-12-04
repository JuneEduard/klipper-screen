#ifndef ILI9488_H
#define ILI9488_H
#include <stdint.h>

int  ili9488_init(void);   // GPIO + SPI + panel init, returns 0 on success
void ili9488_flush(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                   const uint8_t *rgb666, uint32_t nbytes);

/*
 * Backlight brightness, 0 (off) to 255 (max).
 * Uses WRCTRLD (0x53) + WRDISBV (0x51). Only has an effect if the module
 * routes the controller's PWM_OUT to its backlight driver; many MSP4021
 * boards tie the LED pin to 3.3 V / 5 V instead, in which case this is a
 * no-op and brightness is fixed by the wiring.
 */
void ili9488_set_brightness(uint8_t level);
#endif
