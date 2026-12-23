# TileVeil VGA Demo Output

`tileveil_vga_top` / `tileveil_vga_bridge` provide a small, generation-only
AXI4-Stream-to-VGA bridge for standalone demos. They are optional and do not
change `tileveil_top`; production overlay or panel designs should continue to
use the platform's AXI4-Stream-to-Video Out + VTC path.

## Files

- `rtl/tileveil_vga_bridge.v` — stream-to-VGA line-buffer bridge and timing
  generator.
- `rtl/tileveil_vga_top.v` — `tileveil_top` with `MAX_W=640`, exposed AXI4-Lite
  control, and VGA outputs (`vga_r/g/b`, `vga_hsync`, `vga_vsync`, `vga_de`).
- `rtl/tb/verilator/tb_vga.cpp` — integration test (`rtl_tileveil_vga`).

## Timing

Default parameters implement standard 640×480@60-style timing:

| Parameter | Value |
|---|---:|
| `H_ACTIVE` | 640 |
| `H_FP` | 16 |
| `H_SYNC` | 96 |
| `H_BP` | 48 |
| Horizontal total | 800 |
| `V_ACTIVE` | 480 |
| `V_FP` | 10 |
| `V_SYNC` | 2 |
| `V_BP` | 33 |
| Vertical total | 525 |

- HSYNC is low for 96 clocks starting at `H_ACTIVE + H_FP = 656`.
- VSYNC is low for 2 lines (1600 clocks) starting at `V_ACTIVE + V_FP = 490`.
- `vga_de` is high for `H_ACTIVE × V_ACTIVE` active pixels.
- Nominal pixel clock for 640×480@60 is **25.175 MHz**; at 25.0 MHz the timing
  still produces a valid raster at a slightly lower refresh rate. The bridge is
  fully synchronous to `clk` and does not measure frequency.

## Data path and backpressure

The bridge expects the regular generation-mode stream from `tileveil_top`:

- `GEOM_W = 640`, `GEOM_H = 480`, `CTRL.MODE = 0` (generate), `CTRL.ENABLE = 1`.
- `tuser` on the first pixel of a frame.
- `tlast` on the last active pixel of each line.

Two 640×24-bit line buffers absorb TileVeil's active-line gaps and blanking:

- Input writes one line while VGA reads the other.
- A line buffer is released after its last active pixel.
- At the end of a line, the bridge prefetches the next active line. If the
  producer has not delivered it yet, the bridge holds the end of the blanking
  interval until it is ready rather than corrupting active video.
- At a frame boundary the bridge waits for a line marked with `tuser` before
  starting the next frame; frame-to-frame latency can therefore stretch on
  underrun, but active-line timing remains standard once a frame starts.

The bridge consumes only generation-mode pixels. `tileveil_vga_top` ties off
the core's `s_axis` overlay input.

## Integration

Instantiate `tileveil_vga_top` and connect its AXI4-Lite slave to the host
control bus. Configure the core through the normal CSRs, for example:

1. Upload palette, pattern, and map data through the apertures.
2. Set `GEOM_W=640`, `GEOM_H=480`.
3. Configure BG0/BG1 geometry and enable the desired layer(s).
4. Set `CTRL.MODE=0` (generate), `MODE_SEL` for the desired EXT mode, then set
   `CTRL.ENABLE=1`.
5. Route `vga_r`, `vga_g`, `vga_b`, `vga_hsync`, `vga_vsync`, and `vga_de` to
   the VGA DAC/connector; drive `clk` from the 25 MHz pixel-clock source.

The bridge timing parameters can be overridden if `tileveil_vga_bridge` is
instantiated directly; `tileveil_vga_top` defaults the core `MAX_W` to 640 to
match the bridge timing.

## Synthesis

The Artix-7 script includes the VGA files and defaults to `tileveil_top`:

```sh
# In a Vivado Tcl session:
set ::env(TILEVEIL_TOP) tileveil_vga_top
set ::env(TILEVEIL_CLOCK_NS) 39.722
set ::env(TILEVEIL_IMPLEMENT) 1
source fpga/synth_artix7.tcl
```

`TILEVEIL_CLOCK_NS=39.722` corresponds to 25.175 MHz. The default flow clock
(6.734 ns, 148.5 MHz) is intended for the core and may still be used for
functionality closure if the clock domain is faster than the pixel clock.

## Verification

`rtl_tileveil_vga` configures a 640×480 mode-8 generation frame through
AXI4-Lite, captures the VGA active pixels, compares the entire 640×480 frame to
`TileVeil` model output, and checks:

- active line width = 640;
- line period = 800 clocks and HSYNC width = 96 clocks;
- VSYNC width = 1600 clocks;
- frame-to-frame active start overlap = 420,000 clocks.

Run it with:

```sh
cmake --build build --target rtl_tileveil_vga_build -j
./build/sim/verilator/rtl_tileveil_vga/Vtileveil_vga_top
```

## Limitations

- Generation mode only; no overlay base-stream input in this demo wrapper.
- Fixed 640×480 active geometry in `tileveil_vga_top`.
- No clock-domain crossing: `clk` is the pixel clock and CSR clock.
- Not a replacement for a production video timing controller; use the standard
  AXI4-Stream-to-Video Out + VTC path for real panel integration.
