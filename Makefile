CC = gcc
CFLAGS = -O2 -Wall -I. -I../lvgl/include/lvgl
LDFLAGS = -lwiringPi -lm

LVGL_SRC := $(shell find ../lvgl/src -name '*.c')
SRC := main.c ili9488.c $(LVGL_SRC)
OBJ := $(SRC:.c=.o)

klipper_screen: $(OBJ)
    $(CC) -o $@ $(OBJ) $(LDFLAGS)

%.o: %.c
    $(CC) $(CFLAGS) -c -o $@ $<

clean:
    rm -f $(OBJ) klipper_screen