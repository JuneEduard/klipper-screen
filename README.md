# Klipper Screen — Ender 3 S1

A custom 4-inch touchscreen UI for a Klipper-powered Creality Ender 3 S1. The UI is
written in C with **LVGL 9**; a small **dependency-free Python bridge** connects to
Moonraker, publishes printer state to shared memory, and forwards UI commands.

![Home screen](mockups/live/home.png)

> **Status:** working prototype on the target hardware. All five screens are live,
> including motion, temperature, print control, macros, and bed-mesh visualization.

---

## Highlights

- **Home** — live state, progress, elapsed time, remaining time, current layer,
  filament status, nozzle/bed temperatures, and Pause / Cancel / E-STOP.
- **Print** — file browser, recent history, job queue, and a start confirmation.
- **Prepare** — home all/axis, jog with 0.1–100 mm steps, disable steppers, and a
  live X/Y/Z readout.
- **Tune** — nozzle/bed targets, fan/speed/flow sliders with −/+ buttons, and live
  Z-offset adjustment.
- **More** — user macros, filament helpers, bed-mesh heatmap, restart/shutdown,
  and an About panel.
- **Safety** — confirmation dialogs for cancel, start, and E-stop; the cancel
  macro parks the toolhead at the slicer’s end position.
- **Live plumbing** — Moonraker’s Unix socket, shared memory, no third-party
  Python packages.

## Screens

| Home | Prepare | Tune |
| :---: | :---: | :---: |
| ![Home](mockups/live/home.png) | ![Prepare](mockups/live/prepare.png) | ![Tune](mockups/live/tune.png) |

| Files | History | More |
| :---: | :---: | :---: |
| ![Files](mockups/live/print-files.png) | ![History](mockups/live/print-history.png) | ![More](mockups/live/more.png) |

| Macros | Bed mesh | Cancel confirmation |
| :---: | :---: | :---: |
| ![Macros](mockups/live/macros.png) | ![Mesh](mockups/live/mesh.png) | ![Cancel](mockups/live/cancel-confirm.png) |

Design sheets and additional renders live in [`mockups/`](mockups/).

---

## Hardware

| Part | Details |
| :--- | :--- |
| Printer | Creality Ender 3 S1 — Sprite direct drive, CR-Touch, dual Z |
| Host | Orange Pi Zero 3W — Allwinner A733, Armbian vendor kernel `6.6.98-vendor-sun60iw2` |
| Display | MSP4021 — 4.0", 480×320, ILI9488, 18-bit RGB666 over SPI |
| Touch | HR2046 (XPT2046-compatible), resistive |
| UI | Portrait 320×480, LVGL 9, RGB565 → RGB666 conversion |

The UI is portrait because that matches the current touch calibration. The panel
supports both orientations.

## Wiring

SPI3 is enabled with the `spi3-cs0-cs1-spidev` overlay, giving
`/dev/spidev3.0` (display) and `/dev/spidev3.1` (touch).

| Signal | Header pin |
| :--- | :--- |
| MOSI / SDI / T_DIN | 19 |
| MISO / SDO / T_DO | 21 |
| CLK / SCK / T_CLK | 23 |
| CS0 (display) | 24 |
| CS1 (touch) | 26 |
| DC | 22 (PD0 / wPi 13) |
| RST | 15 (PE11 / wPi 8) |
| T_IRQ | optional free GPIO, e.g. 16 (PL2) |
| VCC / LED | 5 V |

**Display SDO stays disconnected.** The ILI9488 never tristates MISO, so on a
shared bus it would fight the touch controller. Only the touch `T_DO` drives MISO.

---

## Architecture

```
Klipper ──► Moonraker ──Unix socket / JSON-RPC──► Python bridge ──shm──► C/LVGL app
                                                        ▲                     │
                                                        └── /tmp/kscreen-control.sock
                                                                              │
                                                                     spidev3.0 → ILI9488
```

- **Moonraker bridge** — [`bridge/moonraker_bridge.py`](bridge/moonraker_bridge.py)
  subscribes to printer objects over Moonraker’s Unix socket, writes a versioned
  snapshot to `/dev/shm/kscreen_state` using a seqlock, and serves commands on
  `/tmp/kscreen-control.sock`.
- **C app** — [`src/main.c`](src/main.c) sets up the ILI9488 and touch input,
  renders with LVGL, polls shared memory every 250 ms, and never parses JSON or
  opens a network socket.
- **Commands** — pause/resume/cancel, E-stop, start print, macros, home/jog,
  heating, fan/speed/flow, Z-offset, mesh calibration/profiles, and system restarts.

The snapshot layout is defined in [`src/state.h`](src/state.h) and must match the
Python packer in the bridge.

## Moonraker API

| Action | Method / object |
| :--- | :--- |
| State stream | `printer.objects.subscribe` → `notify_status_update` |
| Print control | `printer.print.start` / `.pause` / `.resume` / `.cancel` |
| Emergency stop | `printer.emergency_stop` |
| Restarts | `printer.firmware_restart`, `machine.reboot`, `machine.shutdown` |
| Files | `server.files.list`, `server.files.metadata` |
| History / queue | `server.history.list`, `server.job_queue.status/start/pause` |
| Macros / G-code | `printer.gcode.help`, `printer.gcode.script` |
| Live values | `extruder`, `heater_bed`, `fan`, `gcode_move`, `toolhead` objects |

Moonraker exposes JSON-RPC over its Unix socket with ETX (`0x03`) framing. The
bridge subscribes once and receives status notifications; the C app never speaks
JSON.

## Repository layout

```text
klipper-screen/
├── README.md
├── LICENSE
├── Makefile                  ← builds klipper_screen; objects in build/
├── lv_conf.h                 ← LVGL 9 configuration
├── .gitignore
├── src/
│   ├── main.c                ← LVGL/display/touch setup + headless renderer
│   ├── ili9488.c/.h          ← SPI display driver
│   ├── touch.c/.h            ← HR2046 reader
│   ├── state.c/.h            ← shared-memory snapshot reader
│   ├── control.c/.h          ← command socket client
│   └── ui/                   ← theme, shared status/nav, five screens
├── bridge/
│   └── moonraker_bridge.py   ← Moonraker → shm + command socket
├── tools/                    ← standalone bring-up programs and mockups
└── mockups/
    ├── design/               ← generated design sheets
    └── live/                 ← real LVGL screenshots
```

---

## Quick start

### Prerequisites

- GCC, Make
- **wiringPi** (Orange Pi fork; Debian’s `libwiringpi-dev` is BCM-only)
- **LVGL v9.x** at `../lvgl` (sibling of this repo)
- Klipper + Moonraker running on the same board
- Python 3.10+ (standard library only)

### Host setup (summary)

1. Install Klipper + Moonraker (KIAUH is the least error-prone path) and a web UI
   (Mainsail or Fluidd).
2. Enable the `spi3-cs0-cs1-spidev` overlay and reboot; confirm `/dev/spidev3.0`
   and `/dev/spidev3.1` exist.
3. Wire the panel per the table above and run an SPI loopback test before
   connecting it.
4. If migrating an existing printer, restore `printer.cfg` and set `[mcu] serial:`
   to the current `/dev/serial/by-id/...` path.
5. Tune pressure advance and input shaping separately — they are printer settings,
   not display settings.

### Build

```bash
make            # builds ./klipper_screen, objects in build/
make clean
```

The Makefile expects LVGL at `../lvgl/` and reads `lv_conf.h` from the repo root.

### Run

Start the bridge as the Moonraker user, then the display:

```bash
python3 bridge/moonraker_bridge.py
sudo ./klipper_screen
```

`sudo` is required on this board because wiringPi needs `/dev/mem` and the spidev
nodes are root-only. The bridge and commands run as your normal user; the C app
reads the shared memory as root.

### Headless preview

No panel required — useful for UI work or screenshots:

```bash
./klipper_screen --render home /tmp/home.ppm
# optional PNG conversion
python3 -c "from PIL import Image; Image.open('/tmp/home.ppm').save('home.png')"
```

Available screens: `home`, `prepare`, `tune`, `print`, `print-history`,
`print-queue`, `more`, `macros`, `mesh`, `cancel-confirm`. With the bridge running,
the render uses live printer data.

### Start at boot

Add a systemd unit that starts the bridge as the Moonraker user and the display as
root, with `WorkingDirectory` set to this repository. The display currently runs as
root due to the GPIO requirement.

---

## Configuration

The bridge and app use these paths; override with environment variables where
noted.

| Setting | Default |
| :--- | :--- |
| Moonraker socket | `~/printer_data/comms/moonraker.sock` (`MOONRAKER_SOCK`) |
| G-code root | `~/printer_data/gcodes` (`KSCREEN_GCODE_ROOT`) |
| Shared memory | `/dev/shm/kscreen_state` (`KSCREEN_SHM`) |
| Command socket | `/tmp/kscreen-control.sock` (`KSCREEN_CONTROL_SOCK`) |

The bridge has no Python dependencies outside the standard library.

### Klipper integration

The **Cancel** action calls Moonraker’s `printer.print.cancel`, which runs
Mainsail’s `CANCEL_PRINT` macro. To make cancel end in the same position as a
finished print, this repo adds a `CANCEL_PARK` macro through Mainsail’s
`user_cancel_macro` hook:

```ini
[gcode_macro _CLIENT_VARIABLE]
variable_user_cancel_macro: "CANCEL_PARK"
gcode:

[gcode_macro CANCEL_PARK]
description: Park the toolhead at the slicer end position after cancel
gcode:
  {% set park_z = [printer.toolhead.position[2] + 2, 120]|max %}
  G90
  G1 Z{park_z} F900
  G1 X5 Y160 F30000
  M84 X Y E
```

Klipper requires `gcode:` even for a variable-only macro. Adjust the `X5 Y160`
and `Z` target to match your slicer’s end G-code.

## Theme

The palette lives as tokens in [`src/ui/theme.h`](src/ui/theme.h):

| Token | Hex | Use |
| :--- | :--- | :--- |
| Background | `#0C1014` | Screen |
| Surface | `#14181C` | Cards, rows |
| Raised | `#1C2428` | Dialogs, inputs |
| Border | `#303840` | Dividers |
| Text | `#F4F8FC` | Values, headings |
| Text secondary | `#ACB8C4` | Labels, units |
| Accent | `#20C4D4` | Primary actions, progress |
| Success | `#3CDC84` | Ready, complete |
| Warning | `#FCE044` | Paused, attention |
| Error | `#FC4C50` | Error, E-stop |
| Hotend | `#FC6C38` | Nozzle |
| Bed | `#F0A020` | Bed |
| Filament | `#B878FC` | Filament |
| Mesh ramp | blue → gray → red | Bed-mesh heatmap |

---

## Notes and limitations

- **18-bit colour:** the panel is RGB666 (`0x3A=0x66`, 3 bytes/pixel). 16-bit
  mode produces a blank screen.
- **MISO:** the display SDO is deliberately disconnected; the ILI9488 never
  tristates it.
- **SPI:** 40 MHz, 4 KB transfers, partial redraws. A full 480×320 frame is
  still roughly 9–11 FPS.
- **Tearing:** the MSP4021 does not expose the ILI9488 TE/VSYNC pin, so some
  tearing is unavoidable. Faster SPI shortens the window; partial updates reduce
  the affected area.
- **Progress:** matches Mainsail’s default **file-relative** mode (`gcode_start_byte`
  / `gcode_end_byte`), not raw `virtual_sdcard.progress`.
- **Layer:** derived from `;LAYER_CHANGE` byte offsets because the slicer does
  not emit `SET_PRINT_STATS_INFO`.
- **Backlight:** the LED pin is hardwired to 5 V; the 5-minute screen timeout is a
  black overlay, not a backlight dim.
- **Not a config editor:** use Mainsail/Fluidd for printer configuration, PID,
  and input shaping.
- **Print start** runs the selected file directly after a confirmation dialog.
  Make sure the bed is clear.
- **E-stop** is on-screen only; this printer has no physical E-stop. Treat it as
  a convenience, not a safety-rated device.

## Troubleshooting

| Symptom | Likely cause / fix |
| :--- | :--- |
| Blank panel | RGB666 not set (`0x3A = 0x66`); check RST/DC wiring |
| Colours wrong | MADCTL/BGR bit; try `0x28` vs `0x20` |
| `open spidev: Permission denied` | Run as root or install a spidev udev rule |
| `wiringPiSetup` fails | Run as root or add GPIO access (`/dev/mem`) |
| Bridge says Offline | Moonraker not running or wrong `MOONRAKER_SOCK` |
| Values frozen | Bridge crashed; check `/tmp/bridge.log` |
| Progress differs from Mainsail | Mainsail is in a non-default progress mode |
| Klipper halted after config edit | Check `klippy.log`; every `gcode_macro` needs `gcode:` |
| Touch offset | Portrait calibration in `src/touch.c` (`SCREEN_W/H`) |

## References

- [Klipper](https://www.klipper3d.org)
- [Moonraker API](https://moonraker.readthedocs.io)
- [LVGL](https://lvgl.io)
- [KIAUH](https://github.com/dw-0/kiauh)
- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) — ILI9488 init reference
- [Mockup/screenshot guide](mockups/README.md)

## Roadmap

- Temperature history graph
- File thumbnails
- Queue pause/resume
- Preheat presets
- Error/notification toasts
- Unit tests for the shared-memory bridge contract

## License

[MIT](LICENSE) © 2026 June Eduard Talledo

## Acknowledgements

[Klipper](https://www.klipper3d.org), [Moonraker](https://moonraker.readthedocs.io),
[LVGL](https://lvgl.io), and the Mainsail macro set for `CANCEL_PRINT` / `PAUSE` /
`RESUME`. The wiring and ILI9488 init sequence were verified on real hardware.
