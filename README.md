# TileVeil

A compact, framebuffer-free tile and sprite overlay engine for FPGA video
passthrough, with a C11 UI toolkit, golden C++ model, and Verilator + SDL
hardware-in-the-loop demos.

TileVeil targets embedded instrument UIs and sparse high-resolution overlays
over live video. It is intentionally smaller than a game console PPU: one or
two tile layers, 32 sprites, transparent-tile skipping, and stream-timed video
I/O.

- **No framebuffer:** scanline rendering into two line buffers.
- **Sparse transparent-tile fast path:** tile code `0` skips pattern/palette
  reads; a 1080p overlay can be mostly transparent map cells.
- **AXI4-Stream video passthrough:** blend the overlay over a live base stream
  (`s_axis` → `m_axis`), or generate frames without a base stream.
- **Sprites as cursors:** up to 32 4bpp 8×8/16×16 sprites with signed 12-bit
  X/Y, flips, palettes, color-key transparency, priority, and alpha.
- **C11 UI toolkit:** tile-native API (optional C++ wrapper) emitting
  tilemaps, tiles, palettes, and OAM sprites through one register callback.
- **Portable RTL:** Verilog-2001, SDP BRAM inference wrappers, zero DSPs.
  See [RAM sizing and efficiency](docs/RAM.md) for utilization and vendor mapping.
- **Generation demo output:** optional 640×480 VGA bridge at ~25 MHz.

## Documentation

- [Architecture and implementation](docs/ARCHITECTURE.md) — rendering
  pipeline, memories, interfaces, timing, and limits.
- [CSR and memory map](docs/CSR.md) — AXI4-Lite registers, apertures, tile and
  sprite entry formats.
- [VGA demo bridge](docs/VGA_DEMO.md) — generation-only 640×480 output wrapper.
- [RAM sizing and efficiency](docs/RAM.md) — vendor granularity, utilization,
  port use, and sizing tips.
- [UI toolkit](toolkit/README.md) — C/C++ API, profiles, widgets, and resource
  budgets.

## Reference implementation

The TileVeil core has been simulated against a golden model and has an
Artix-7 out-of-context implementation flow. Current RTL synthesis for
`xc7a35tcsg324-1` (default core, `MAX_W=1920`) with Yosys
`synth_xilinx -family xc7`:

| Metric | Result |
|---|---:|
| LUT2–LUT6 cells | 4,019 |
| FFs | 3,991 |
| BRAM | 11 × RAMB36E1 + 1 × RAMB18E1 (23 × 18 Kb equivalent) |
| Distributed RAM | 30 × RAM32M |
| DSPs | 0 |

Place-and-route timing was not rerun after the palette and sprite-line RAM
changes; run `fpga/synth_artix7.tcl` in Vivado for current routed WNS. A sparse
1920×1080 overlay runs in 2,089,623 cycles/frame, within the
1080×2200 = 2,376,000-cycle 1080p60 line budget. The optional VGA bridge is not
included in the core resource numbers above.

## Repository layout

```text
rtl/
  tileveil_top.v            top: CSRs, RAMs, stream output
  tileveil_core.v           scanline tile/sprite renderer + overlay blender
  tileveil_aperture.v       auto-incrementing CSR write apertures
  tileveil_ram_sdp.v        BRAM inference wrapper
  tileveil_pattern_ram.v    packed pattern RAM
  tileveil_stream_out.v     AXI4-Stream output FIFO
  tileveil_vga_bridge.v     demo-only AXI4-Stream to VGA line buffers
  tileveil_vga_top.v        generation-only VGA wrapper around tileveil_top
  cheby/
    tileveil_regs.cheby     CSR source
    gen/{tileveil_regs.v,h} generated CSR RTL/header
    gen_regs.sh             regeneration script
  tb/verilator/             Verilator benches and HwTileVeil adapter
toolkit/
  include/ui_toolkit.h      C11 API
  include/ui_toolkit.hpp    C++ convenience wrapper
  src/ui_toolkit.c          core, default kits, glyphs, widgets
  README.md
sim/
  include/                  golden model, backend, screens, frame/upscale helpers
  src/                      model implementation
  apps/tileveil_demo.cpp    interactive / headless SDL viewer
  tests/                    model, screen, toolkit, and upscale tests
fpga/
  synth_artix7.tcl          out-of-context Artix-7 synthesis/implementation
  artix7_200mhz.xdc         default clock constraint
docs/
  ARCHITECTURE.md, CSR.md, VGA_DEMO.md
  images/                   showcase screenshots
```

## Build and test

Requires CMake 3.16+, a C11/C++17 compiler, and optionally:

- `pkg-config` + SDL2 for the interactive `tileveil_demo` app;
- Verilator for RTL simulation tests and `tileveil_demo_rtl`.

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure -j
```

Tests:

| Test | Coverage |
|---|---|
| `test_tileveil_model` | Golden model: CSR/aperture access, modes 8–11, tiles, sprites, alpha, overlay |
| `test_tileveil_screens` | Four toolkit showcase panels and interactive state redraws |
| `test_ui_toolkit` | Tile allocator, default kits, backend writes, C++ wrapper |
| `test_upscale` | Nearest/bilinear SDL output scaling |
| `rtl_tileveil` | Verilator RTL golden-frame diff, including sparse 1080p overlay |
| `rtl_tileveil_toolkit` | Toolkit on real RTL CSRs/apertures vs model, pixel-exact |
| `rtl_tileveil_demo_hil` | Headless `tileveil_demo_rtl` all-panel frame compare |
| `rtl_tileveil_demo_sdl` | SDL dummy-video smoke of the RTL HIL app |
| `rtl_tileveil_vga` | 640×480 VGA bridge: model pixel match and timing checks |

## Interactive demo

```sh
# Golden model backend
./build/sim/tileveil_demo --help
./build/sim/tileveil_demo
./build/sim/tileveil_demo --screen overlay
./build/sim/tileveil_demo --screen measure --scale 3 --aa

# Verilator RTL backend (requires SDL2 + Verilator)
./build/sim/verilator/tileveil_demo_rtl/tileveil_demo_rtl
./build/sim/verilator/tileveil_demo_rtl/tileveil_demo_rtl --screen overlay
```

Controls:

- **Common:** `1`–`4` or Tab/Shift+Tab switch panels; `B` toggles the base and
  upper palette banks (BG bank bits plus the global sprite bank);
  `[`/`]` or `-`/`+` scale (`x1`–`x4`); `f`/`F5` toggles nearest/anti-aliased
  bilinear; `Esc`/`Q` quits. `F3`/Backspace returns to Menu from sub-panels;
  on Menu it quits.
- **Menu:** arrows/WASD move selection; Left/Right/Enter/F2 cycle the value;
  F1 toggles RUN/HOLD.
- **Measure:** Left/Right changes frequency; Up/Down changes amplitude;
  F1 toggles HOLD/RUN; F2 toggles AUTO/NORM trigger.
- **Sprites:** arrows/WASD move the selected 16×16 icon; Enter cycles flips;
  `P` cycles palette; F1/F2 run/stop animation.
- **Overlay:** Up/Down selects OVERLAY/CURSOR/CROSS; Left/Right/Enter toggles
  settings; F1/F2 toggle overlay/cursor; WASD moves the translucent crosshair
  over the synthetic live-video base.

The demo starts in the upper palette bank set: 4bpp panels use BG bank bits
`2`, 8bpp measurement uses BG bank bit `0` above 128, and sprites use the
global upper 256-entry half. `B` switches back to the base lower banks. The
menu shows a BG palette-bank swatch strip, the measurement screen renders the
waveform with the upper heat/aurora ramps plus a 156-entry spectrum swatch,
and the sprite panel shows eight upper sprite palettes. The overlay uses
color-coded ember glass cards.

Headless screenshot dump:

```sh
./build/sim/tileveil_demo --headless --screen all --outdir build/screens
./build/sim/tileveil_demo --headless --screen overlay --scale 2 --aa \
    --outdir build/screens
```

## Showcase panels

| Menu — mode 9, two 4bpp layers | Measure — mode 11, 8bpp |
|---|---|
| ![menu](docs/images/menu.png) | ![measure](docs/images/measure.gif) |
| **Sprites — 8×8/16×16, flips, palettes** | **Sparse 16×16 overlay over video** |
| ![sprites](docs/images/sprites.gif) | ![overlay](docs/images/overlay.png) |

## Core capabilities

- **EXT modes 8–11:** one or two 4bpp layers or one 8bpp layer; 8×8/16×16 tiles;
  programmable map width/height/stride/base, pattern base, signed scroll,
  flips, priority, and per-layer alpha.
- **Sparse overlay:** map cell tile code `0` is fully transparent and skips
  pattern/palette reads.
- **Palette:** 512 entries of `{alpha8, RGB888}`; BG bank bits select the
  upper palette, sprites have a global palette-bank bit. Built-in toolkit
  themes populate the upper half with calibration ramps, spectrum colors and
  extra sprite palettes. Effective alpha is `min(layer_alpha, palette_alpha)`.
- **Sprites:** 32 entries, 4bpp, 8×8/16×16, signed 12-bit X/Y, color key,
  flips, palette bank select, behind-BG priority, and OAM-order priority.
- **Output:** generate, overlay (blend over AXI4-Stream base video), or bypass.
- **Blend:** shift-add/nibble-pipelined alpha blender with zero DSPs.
- **CSR:** AXI4-Lite slave with auto-incrementing palette, map, pattern, and
  OAM apertures.
- **Resolution:** default `MAX_W = 1920`; two line buffers, no frame buffer.

The core has one map RAM and one palette RAM working set (no page-flip banks)
and no DMA/stream loader; CPU loading uses the apertures. See
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for constraints and pipeline
details.

## Video timing

TileVeil is stream-timed: `m_axis` carries active pixels with `tuser` at frame
start and `tlast` at active-line end. Production systems should keep their
normal video path:

- **Overlay:** connect `s_axis`/`m_axis` around TileVeil and use the platform's
  AXI4-Stream-to-Video Out + Video Timing Controller (for example Xilinx
  `v_axi4s_vid_out` + `v_tc`) with normal CDC/clocking.
- **Generate:** use the same AXI4-Stream-to-Video Out + VTC path with TileVeil's
  `m_axis` as the pixel source.

For a standalone generation demo, `rtl/tileveil_vga_bridge.v` and
`rtl/tileveil_vga_top.v` provide a fixed 640×480@60-style VGA output at a
nominal 25.175 MHz pixel clock. See [docs/VGA_DEMO.md](docs/VGA_DEMO.md).

## Toolkit

The toolkit is tile-native: widgets emit tilemaps, pattern tiles, palette
entries, and OAM writes through one callback:

```c
typedef struct {
    void *ctx;
    void (*write)(void *ctx, uint32_t offset, uint32_t value);
    void (*commit)(void *ctx);
} ui_backend_t;
```

See [toolkit/README.md](toolkit/README.md) for profiles, resource budgets,
widgets, and the C++ wrapper.

```c
ui_config_t cfg;
ui_config_init(&cfg, UI_MODE_2X4BPP, 320, 240);
ui_init(&ui, UI_MODE_2X4BPP, &cfg, ui_tileveil_model_backend(p));

ui_kit_t kit;
ui_theme_t theme;
ui_theme_default(&theme);
ui_kit_init(&ui, &kit, &theme);

ui_panel(&ui, 1, 1, 3, 24, 25, &kit, 1);
ui_text(&ui, 0, 3, 6, "CH1 SCALE", &kit,
        ui_text_style(2, UI_ALIGN_LEFT, 0));
ui_sprite_set(&ui, 0, 18, 48, kit.spr_cursor, 8, 0);
ui_enable_generate(&ui);
```

## FPGA synthesis

```sh
# In a Vivado Tcl session:
source fpga/synth_artix7.tcl
set ::env(TILEVEIL_IMPLEMENT) 1
```

Environment variables: `TILEVEIL_TOP` (default `tileveil_top`),
`TILEVEIL_PART` (default `xc7a35tcsg324-1`), `TILEVEIL_CLOCK_NS` (default
6.734 ns), `TILEVEIL_IMPLEMENT` (0/1), and `TILEVEIL_OUT` (default
`build/vivado_artix7`).

Set `TILEVEIL_TOP=tileveil_vga_top` to synthesize the 640×480 VGA demo wrapper.

The CSR block is generated from `rtl/cheby/tileveil_regs.cheby`; generated files
are committed. Regenerate only when the Cheby source changes:

```sh
python3 -m venv .venv && .venv/bin/pip install cheby-hdl
rtl/cheby/gen_regs.sh
```

## License

MIT — see [`LICENSE`](LICENSE).
