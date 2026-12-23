# TileVeil Architecture

TileVeil is a scanline tile/sprite compositor for FPGA video passthrough and
embedded UI. It is designed around data-driven screens rather than a frame
buffer: software uploads tilemap entries, packed patterns, palette entries, and
a small OAM table; hardware composes active pixels one scanline at a time and
either generates video or blends over an input video stream.

## Scope

Supported display formats are the EXT-style modes 8–11:

| Mode | Layers | Format | Tile size |
|---|---|---|---|
| 8 | 1 | 4bpp | 8×8 |
| 9 | 2 | 4bpp | 8×8 |
| 10 | 1 | 4bpp | 16×16 |
| 11 | 1 | 8bpp | 8×8 or 16×16 selectable (BG0) |

Each layer has programmable map base, pattern base, map width/height, row
stride, signed scroll X/Y, tile flips, priority, and 8-bit layer alpha. A
512-entry RGBA palette supplies RGB888 plus 8-bit alpha. Up to 32 4bpp sprites
(8×8 or 16×16) provide cursors, markers, and small UI icons.

Out of scope: SNES modes 0–7, mode 7, offset-per-tile, mosaic, windows, color
math, HDMA, arbitrary sprite sizes, a frame buffer, and an integrated panel
timing/PLL block.

## Top-level blocks

```text
 AXI4-Lite ──► tileveil_regs ──► tileveil_aperture
                                         │ writes
                                         ▼
                    ┌──────────────────────────────────────────┐
                    │ map RAM 8192×16   pattern RAM 1024×64    │
                    │ palette RAM 512×32   OAM 32×32 + 32×9   │
                    └─────────────────────┬────────────────────┘
                                          │ read ports
 AXI4-Stream base ────────────────────────┤
 (overlay mode)                           ▼
                    ┌──────────────────────────────────────────┐
                    │ tileveil_core                            │
                    │  coordinate setup / line state           │
                    │  tile prefetch + layer FIFOs             │
                    │  sprite line fill + OAM priority         │
                    │  emitter + palette lookup                │
                    │  2 × line RAM + output reader            │
                    │  generate / overlay / bypass blender     │
                    └─────────────────────┬────────────────────┘
                                          ▼
                               tileveil_stream_out → m_axis
```

`tileveil_top` bundles the CSR block, working-set RAMs, `tileveil_core`, and
the output stream FIFO. `tileveil_vga_top` is an optional demo wrapper that
brings out a fixed 640×480 VGA raster through `tileveil_vga_bridge`; it does not
alter the core.

## Memory map and interfaces

| Memory | Size | Purpose |
|---|---:|---|
| Map RAM | 8192 × 16-bit (16 KB) | Tilemap entries |
| Pattern RAM | 8192 bytes (8 KB), 1024 × 64-bit words | Packed 4bpp/8bpp tile patterns |
| Palette RAM | 512 × 32-bit | `{alpha8, RGB888}` |
| OAM XY/tile | 32 × 32-bit | `{tile8, signed_y12, signed_x12}` |
| OAM attributes | 32 × 9-bit | enable/flip/size/palette/behind |
| Line buffers | 2 × `MAX_W` × 32-bit (24-bit if `GENERATE_ONLY`) | `{alpha8, RGB888}` composed lines |
| Sprite line RAM | 2 × `MAX_W` × 9-bit | double-buffered: behind, palette, 4-bit pixel |

The default `MAX_W` is 1920, which covers a 1080p active width; line storage is
two lines, not a frame. Setting `GENERATE_ONLY=1` on `tileveil_top` (or using
`tileveil_vga_top`) drops the per-pixel line alpha and stores 24-bit RGB lines.
`tileveil_ram_sdp` wraps the SDP BRAMs (map, palette, line buffers, sprite
line, and OAM) with registered write request and synchronous read output;
`tileveil_pattern_ram` provides the 64-bit pattern RAM with byte write enables.
Pattern and palette reads are skipped for transparent tile map entries.

See [RAM sizing and efficiency](RAM.md) for block counts, per-vendor width
granularity, port utilization, and sizing tradeoffs.

The software-visible register block and aperture formats are documented in
[CSR.md](CSR.md).

## Coordinate setup

On `CTRL.ENABLE` rising, the core latches configuration and runs a sequential
setup unit for each layer:

- signed scroll is reduced modulo the map dimensions in pixels;
- the initial tile column/row and pixel offset are computed;
- the map row base is computed as `map_base + ty * stride` with a shift-add
  multiply;
- line-to-line updates use compare-and-add counters rather than a per-pixel or
  per-line divider.

Out-of-range map and pattern addresses are treated as transparent.

## Tile prefetch and composition

Each enabled layer has a two-entry tile-row FIFO and one in-flight job slot.
A shared scheduler services map and pattern read ports:

1. Read the map entry for the next tile.
2. Decode tile code, palette bank, flips, and priority.
3. If tile code is `0` or the address is out of range, push a transparent row
   without a pattern read.
4. Otherwise read the packed 4bpp/8bpp pattern row and push it into the layer
   FIFO.

The emitter consumes one pixel per clock and selects a pixel in this priority
order:

1. High-priority BG layer 0, then high-priority BG layer 1
2. Front sprite
3. Low-priority BG layer 0, then low-priority BG layer 1
4. Behind-BG sprite
5. Transparent/backdrop

In generate mode, transparent pixels use palette entry 0's RGB as the
backdrop. In overlay mode, transparent pixels leave the base stream untouched.
The alpha blender implements

```text
out = base + ((overlay - base) * alpha) >> 8
```

using registered nibble partial products and add/clamp stages, with no DSP
multipliers. A transparent-tile fast path is the main mechanism that makes a
mostly empty 1080p overlay inexpensive.

## Sprites

Sprites are scanned per output line in reverse OAM index order; lower OAM
indices overwrite higher indices, giving slot order priority. The sprite line
RAM is double-buffered: the inactive bank is cleared during line emission, so
no per-pixel line tag is stored. Sprite pixels with pattern value `0` are
transparent. Sprite palettes come from the same 512-entry palette RAM and
support per-entry alpha; `SPRITE_CTRL.PAL_BANK` selects the lower or upper
256-entry half globally.

Each sprite is 4bpp and 8×8 or 16×16. OAM X/Y are signed 12-bit coordinates, so
sprites can be partially off-screen. The full field layout is in
[CSR.md](CSR.md).

## Output and streaming

`tileveil_top` exposes two AXI4-Stream ports:

- **`m_axis`**: composed output, 24-bit RGB888. `tuser` marks the first active
  pixel of a frame; `tlast` marks the last active pixel of a line.
- **`s_axis`**: base video for overlay mode. Generate mode ignores it; bypass
  mode passes it through.

Generate and overlay output share double-buffered line RAM so the renderer can
build line `n+1` while the output engine drains line `n`. There is no frame
buffer and no internal horizontal/vertical blanking generation.

For production video, use the platform's normal AXI4-Stream video path and an
external AXI4-Stream-to-Video Out + Video Timing Controller (for example Xilinx
`v_axi4s_vid_out` + `v_tc`) with the usual clock-domain crossing.

The optional generation-only demo bridge in `tileveil_vga_bridge.v` inserts
fixed 640×480 VGA timing and line storage for standalone demos; see
[VGA_DEMO.md](VGA_DEMO.md).

## Software model and toolkit

- `sim/include/tileveil.hpp` / `sim/src/tileveil.cpp` provide the golden C++
  model (`tileveil::TileVeil`) implementing the same CSR map, apertures,
  memory sizes, rendering rules, and overlay blend.
- `toolkit/` provides the tile-native C11 UI library. Widgets emit tilemap
  entries, generated tiles, palette values, and OAM writes through one
  `write(offset, value)` callback. The same screen code runs against the model
  and the Verilator RTL backend (`HwTileVeil`).
- `sim/include/tileveil_screens.hpp` builds four interactive showcase panels
  used by `tileveil_demo` and the HIL tests: menu, measurement, sprites, and
  sparse overlay; `B` switches them between base and upper palette banks, and
  the SDL/HIL demo renders the upper-bank theme by default. The panels exercise
  the full 512-entry palette: bank swatches, heat/aurora waveform ramps, a
  156-entry spectrum strip and eight upper sprite palettes.

See [toolkit/README.md](../toolkit/README.md) for toolkit profiles and API
details.

## Constraints and known limits

- **Single working set:** one map RAM and one palette RAM with no page-flip
  banks (palette-index bank bits select entries inside that single palette).
  Reconfigure or update assets while the core is disabled or within vertical
  blanking.
- **CPU loading only:** asset writes go through the apertures; there is no DMA
  or stream loader in this revision.
- **Stream timing only:** HSYNC/VSYNC/DE timing and CDC are external for the
  core. The VGA bridge is a generation-only demo, not a general video timing
  block.
- **Resolution:** `MAX_W` defaults to 1920 and can be reduced at synthesis;
  active height is constrained by register width and internal geometry checks.
- **No gamedev extras:** no rotation, scaling, mosaic, windows, effects, or
  arbitrary sprite sizes.

## Reference implementation results

Core-only synthesis on Artix-7 (`xc7a35tcsg324-1`) with Yosys
`synth_xilinx -family xc7` (default `MAX_W=1920` core, no place-and-route):

| Metric | Result |
|---|---:|
| LUT2–LUT6 cells | 4,019 |
| FFs | 3,991 |
| BRAM | 11 × RAMB36E1 + 1 × RAMB18E1 (23 × 18 Kb equivalent) |
| Distributed RAM | 30 × RAM32M |
| DSPs | 0 |

Run `fpga/synth_artix7.tcl` in Vivado for current place-and-route utilization
and timing closure; routed WNS has not been rerun for this RTL revision.

The sparse 1920×1080 overlay test completes in 2,089,623 cycles/frame, within
the 2,376,000-cycle budget for a 1080p60 line period (2200 clocks × 1080 lines
at 148.5 MHz). The VGA bridge is not part of these core-only numbers.

## Verification

The test suite and models are in `sim/`, `rtl/tb/verilator/`, and
`sim/tests/`. It includes a golden model test, four interactive screen tests,
toolkit tests, Verilator golden-frame diffs (including a sparse 1080p overlay),
toolkit-on-RTL HIL comparisons, SDL backend smoke tests, and the VGA bridge
timing/frame test. See the root README for the full test table and commands.

## License

MIT. See [LICENSE](../LICENSE).
