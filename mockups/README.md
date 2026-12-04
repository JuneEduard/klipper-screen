# Mockups & Screenshots

Two sets:

| Directory | What it is |
| :--- | :--- |
| `design/` | Generated locally by `tools/render_mockups.py`; gitignored |
| `live/` | Real LVGL output captured from `./klipper_screen --render` with live Moonraker data; committed |

## Live screenshots

| File | Screen |
| :--- | :--- |
| `live/home.png` | Home with live state, progress, time remaining, layer, and E-stop |
| `live/prepare.png` | Prepare with live XYZ position |
| `live/tune.png` | Tune with live temperatures, sliders, and Z-offset |
| `live/print-files.png` | Files tab |
| `live/print-history.png` | History tab |
| `live/print-queue.png` | Queue tab |
| `live/more.png` | More menu |
| `live/macros.png` | Macros modal |
| `live/mesh.png` | Bed mesh heatmap |
| `live/cancel-confirm.png` | Cancel confirmation dialog |

## Design sheets

- `design/ui-preview.png` — all five screens at 2× plus the palette
- `design/1x/*.png` — exact 320×480 design panels
- `design/2x/*.png` — 640×960 design panels

Palette and tokens live in [../src/ui/theme.h](../src/ui/theme.h). Feature and
API overview: [../README.md](../README.md).

## Regenerating

Design sheets:

```bash
pip install pillow
MONTSERRAT_TTF=/path/to/Montserrat.ttf python3 tools/render_mockups.py
```

Live renders (bridge should be running; this writes PPM, then converts to PNG):

```bash
./klipper_screen --render home /tmp/home.ppm
python3 -c "from PIL import Image; Image.open('/tmp/home.ppm').save('mockups/live/home.png')"
```

Available screen names: `home`, `prepare`, `tune`, `print`, `print-history`,
`print-queue`, `more`, `macros`, `mesh`, `cancel-confirm`.

## Caveats

- The PNGs are RGB888, while the hardware path is LVGL RGB565 → 18-bit RGB666.
  Small text and flat colours will look slightly different on the panel.
- Live renders use the fonts and layout from the current C build.
- Values shown in `design/` are illustrative; `live/` uses real printer data.
