# TileVeil UI Toolkit

Small tile-native C11 toolkit for building instrument-style UIs on the TileVeil
overlay backend: menus, settings pages, readouts, bars, plots, icons, and
sparse high-resolution overlays. Optional header-only C++ wrapper in
`ui_toolkit.hpp`.

The toolkit does **not** allocate a framebuffer. Every draw call becomes
TileVeil tilemap entries, pattern tiles, palette entries, or OAM writes through
a single register callback:

```c
typedef struct {
    void *ctx;
    void (*write)(void *ctx, uint32_t offset, uint32_t value);
    void (*commit)(void *ctx);  // optional vblank / page-flip hook
} ui_backend_t;
```

The `TileVeil` model adapter is in `sim/include/tileveil_ui_backend.hpp`. Hardware
targets use the same offsets as the TileVeil CSR/aperture map:
`rtl/tb/verilator/tileveil_hw_adapter.hpp` provides `HwTileVeil`, which sends
every CSR/aperture write through the real AXI4-Lite slave and captures
generate/overlay frames from the AXI4-Stream output (driving overlay base video
on `s_axis`). A real FPGA app only needs to expose the same
`write`/`read`/`render_frame`/`render_overlay_frame` surface over MMIO and a
stream sink.

## Files

```text
toolkit/include/ui_toolkit.h    C11 public API
toolkit/include/ui_toolkit.hpp  optional C++ convenience wrapper
toolkit/src/ui_toolkit.c        core, default kits, widgets, font
```

## Quick start (C)

```c
#include "frame.hpp"
#include "tileveil.hpp"
#include "tileveil_ui_backend.hpp"
#include "ui_toolkit.h"

TileVeil p;
Frame frame;
ui_t ui;
ui_config_t cfg;
ui_config_init(&cfg, UI_MODE_2X4BPP, 320, 240);
ui_init(&ui, UI_MODE_2X4BPP, &cfg, ui_tileveil_model_backend(p));

ui_kit_t kit;
ui_theme_t theme;
ui_theme_default(&theme);
ui_kit_init(&ui, &kit, &theme);

/* Layer 1 is the chrome map (base 0), layer 0 the content map (base 1200). */
ui_fill(&ui, 1, 0, 0, kit.cols - 1, kit.rows - 1, kit.bg, 1);
ui_panel(&ui, 1, 1, 3, 24, 25, &kit, 1);
ui_text(&ui, 0, 3, 6, "CH1 SCALE", &kit,
        ui_text_style(2, UI_ALIGN_LEFT, 0));
ui_text(&ui, 0, 22, 6, "1.00 V/DIV", &kit,
        ui_text_style(4, UI_ALIGN_RIGHT, 0));
ui_bar(&ui, 0, 27, 10, 11, 55, &kit, 1);
ui_sprite_set(&ui, 0, 18, 48, kit.spr_cursor, 8, 0);

ui_enable_generate(&ui);
p.render_frame(frame);
```

The same calls with the C++ wrapper (`ui_toolkit.hpp`):

```cpp
ui::Context ctx;
ctx.init(UI_MODE_2X4BPP, 320, 240, ui_tileveil_model_backend(p));
ctx.init_kit();
ctx.fill(1, 0, 0, ctx.kit().cols - 1, ctx.kit().rows - 1,
         ctx.kit().bg, 1);
ctx.panel(1, 1, 3, 24, 25, 1);
ctx.text(0, 3, 6, "CH1 SCALE", ui::left(2));
ctx.enable_generate();
```

## Profiles

| Mode | TileVeil mode | Tile format | Default config |
|---|---|---|---|
| `UI_MODE_2X4BPP` | EXT mode 9 | 8×8 4bpp, 2 layers | 40×30 grid at 320×240; layer 1 map base 0, layer 0 map base 1200; 2048 B sprite reserve |
| `UI_MODE_1X8BPP` | EXT mode 11 | 8×8 8bpp, 1 layer | 40×30 grid at 320×240; 192 B sprite reserve at 8000 |
| `UI_MODE_OVERLAY16` | EXT mode 10 | 16×16 4bpp, sparse overlay | `ceil(w/16) × ceil(h/16)`; 1920×1080 = 120×68 = 8160 map cells; 256 B sprite reserve at 7936; clears map to transparent tile 0 |

`ui_config_init()` derives these values; callers can override map bases,
strides, dimensions, pattern/map sizes, or sprite reserve before `ui_init()`.
`ui_init()` validates that configured map regions fit within the map aperture
and that sprite patterns fit within pattern RAM. It also clears configured map
regions to transparent tile 0 by default (`clear_map = 1`), so persistent
hardware map RAM cannot leak tiles from a previous screen; set `clear_map = 0`
before `ui_init()` to opt out on a fresh-RAM target.

## Resource model

The toolkit allocates from pattern RAM in tile/subtile order:

- 8×8 4bpp: 32 bytes per tile; tile 0 is reserved transparent.
- 8×8 8bpp: 64 bytes per tile; tile 0 is reserved transparent.
- 16×16 4bpp: four aligned 8×8 subtiles (128 bytes); tile code is a multiple
  of 4; codes 0–3 are reserved transparent.
- Sprites always use 4bpp 32-byte subtiles in a reserved top region of pattern
  RAM; 16×16 sprite allocations align to four subtiles. `ui_sprite_tile_create`
  returns `0` or a positive relative sprite tile code, or a negative error.

Allocator overflow returns a negative result and records `ui_last_error()`
(`UI_ERR_TILE_FULL`, `UI_ERR_SPRITE_FULL`, `UI_ERR_MAP_FULL`). There is no
implicit tile eviction; reserve static kit assets first, then use remaining
tiles for generated waveform/plot cells.

The default kits reproduce the four `tileveil_demo` showcase panels:

- 4bpp 8×8: panel 9-slice, bars, radio/checkbox/arrows/LEDs, 52 glyph tiles,
  cursor/marker/16×16 icon sprites.
- 8bpp 8×8: panels, graph background, bars, LEDs, 43 normal + 9 accent glyphs,
  marker sprite, leaving 53 tiles for waveform cells.
- 16×16 overlay: panel 9-slice, 52 scaled glyph tiles, cursor and crosshair
  sprites; untouched map cells remain transparent tile 0.

Palette indices for the default themes follow the showcase layouts:

- 4bpp: palette banks 1–7 select normal/title/selected/muted/green/amber/red
  styles; sprite banks 8–15 hold four two-bank sprite sets.
- 8bpp: palette entries 0–20 hold the UI theme; glyph tiles bake the panel
  background color because the mode has one opaque layer.
- Overlay: palette groups 1–7 carry alpha (170/235 default, 200/245 selected);
  sprite palettes 8 and 10 hold the opaque cursor and translucent crosshair.

## Drawing and widgets

- `ui_tile_create(ui, w, h, fn, user)` / `ui::Context::tile_create(w, h, lambda)`
  allocate and upload 8×8 or 16×16 BG tiles.
- `ui_map_put`, `ui_map_fill`, `ui_map_clear` write tilemap cells with palette
  and flip/priority flags.
- `ui_fill`, `ui_panel`, `ui_bar`, `ui_text`, `ui_softkeys` are the built-in
  simple-UI widgets. `ui_text_style_t` carries palette bank, left/center/right
  alignment, and accent-glyph selection.
- `ui_sprite_set` writes OAM position/tile/palette and flip/size/behind flags;
  `ui_sprites_clear` disables all 32 slots.
- `ui_enable_generate` / `ui_enable_overlay` write `CTRL`; `ui_commit` invokes
  the optional backend commit hook.

The toolkit writes through immediately and does not require a full-screen
shadow buffer. For state-driven interfaces, redraw only the widgets/layers
whose content changed, or place updated widgets on the content layer over a
static chrome layer. For high-resolution sparse overlays, leave `clear_map = 1`
and update only the populated cells.

Hardware notes:
- The toolkit does not allocate a framebuffer; all drawing is emitted directly
  through the backend callback.
- The current sprite attribute layout shares bit 4 between `UI_SPR_BEHIND` and
  the palette LSB; avoid `UI_SPR_BEHIND` with ordinary sprite palette values
  until that field layout is revised (see `docs/CSR.md`).
- A real FPGA integration supplies a backend that implements the same register
  offsets over AXI-Lite/MMIO and a stream/video sink; the Verilator `HwTileVeil`
  adapter is the reference implementation.

## Verification

`sim/tests/test_ui_toolkit.cpp` covers config geometry, tile/sprite allocator
capacity and overflow, mock-backend register writes, all three default kits
(including mode-11 dynamic tiles and mode-10 sparse overlay pass-through), and
the C++ wrapper. `test_tileveil_screens` renders all four showcase panels through
the toolkit and verifies pixel parity against the committed screenshots.
`rtl_tileveil_toolkit` renders the same panels (plus modified/reused states) through
`HwTileVeil` on Verilator and requires an exact pixel match with the golden
model.
