# klipper-screen — LVGL display application
#
#   make          build ./klipper_screen
#   make clean    remove build/ and the binary
#
# LVGL is expected at ../lvgl (a sibling of this repository).

CC      ?= gcc
CFLAGS  ?= -O2 -g -Wall -Wextra -I. -Isrc -I../lvgl/include/lvgl
LDFLAGS ?=
LDLIBS  ?= -lwiringPi -lm

APP_SRC  := src/main.c src/ili9488.c src/touch.c \
            src/state.c src/control.c \
            src/ui/theme.c src/ui/ui.c src/ui/home.c src/ui/print.c \
            src/ui/prepare.c src/ui/tune.c src/ui/more.c
LVGL_SRC := $(shell find ../lvgl/src -name '*.c')

APP_OBJ  := $(patsubst src/%.c,build/src/%.o,$(APP_SRC))
LVGL_OBJ := $(patsubst ../lvgl/%.c,build/lvgl/%.o,$(LVGL_SRC))

.PHONY: all clean

all: klipper_screen

klipper_screen: $(APP_OBJ) $(LVGL_OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

build/lvgl/%.o: ../lvgl/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

-include $(APP_OBJ:.o=.d) $(LVGL_OBJ:.o=.d)

clean:
	rm -rf build klipper_screen
