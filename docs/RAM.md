# RAM Sizing and Efficiency

This note records how TileVeil's memories map onto FPGA block and distributed
RAM, how much of each block is useful for the current RTL, and the vendor
guidelines behind the sizing choices.

Counts below are Yosys synthesis estimates, not placed-and-routed vendor
reports. Recheck in Vivado/Quartus/Gowin EDA after RTL changes; packing can
change between tools, especially for small arrays and half-height blocks.

## Vendor building blocks

| Family | Native RAM | Supported data widths | Notes |
|---|---:|---|---|
| Gowin GW2A/GW2AR | 18 Kb BSRAM | x9 / x18 (and deeper x36-style modes) | 46 BSRAMs on GW2AR-18; `synth_gowin -family gw2a` |
| AMD 7-series / UltraScale | 36 Kb Block RAM (`RAMB36E1`/`RAMB18E1`) | x9 / x18 / x36 / x72 | 50 36 Kb tiles on `xc7a35t`; `synth_xilinx -family xc7` |
| Intel/Altera | 20 Kb M20K | x5 / x10 / x20 / x40 | Widths are multiples of 5; x5 is the deep mode. Mapping here is a geometry estimate, not Quartus output. |

The practical rule shared by all three families: **round the logical width up
to the block's width granularity** (9 bits for Gowin/AMD, 5 bits for Intel).
Depth is also quantized to the mode's power-of-two depth. A memory that barely
exceeds a width boundary doubles in block cost even if the extra bits are
unused.

## Current TileVeil core on Gowin

Default `tileveil_top`, `MAX_W = 1920`, synthesized with
`synth_gowin -family gw2a`. Raw bits are 18,432 per 18 Kb BSRAM.

| RAM | Logical shape | BSRAM | Raw bits | Useful bits (declared) | Efficiency | Ports |
|---|---:|---:|---:|---:|---:|---|
| Map | 8192 × 16 | 8 | 147,456 | 131,072 | 88.9% | 1W + 1R |
| Pattern | 1024 × 64 | 4 | 73,728 | 65,536 | 88.9% | 1W + 1R |
| Palette | 512 × 32 | 1 | 18,432 | 16,384 | 88.9% | 1W + 1R |
| Line buffer | 4096 × 32 | 8 | 147,456 | 131,072 | 88.9% | 1W + 1R |
| Sprite line RAM | 4096 × 9 | 2 | 36,864 | 36,864 | 100% | 1W + 1R |
| **Total** | | **23** | **423,936** | **380,928** | **89.9%** | |

The line and sprite buffers allocate two banks of 2048 entries; at an active
width of 1920 the live pixels use 122,880 line-buffer bits and 34,560
sprite-line bits, or **370,432 / 423,936 = 87.4%** of raw BSRAM bits.

Port utilization matters differently per array:

- **Map and pattern RAMs** are capacity-bound. Their read ports are active only
  for opaque tiles, but sharing ports or using true-dual-port modes would not
  remove any blocks. The sparse transparent-tile path saves read power, not
  storage.
- **Line buffer** is the port-hot memory: both banks are written during render
  and read during output, so simple dual-port (1W + 1R) operation is required.
- **Sprite line RAM** is read during active emission and written only during
  sprite fill. Its read enable is gated when sprites are disabled (power
  saving, no block saving).
- **Palette** needs one read per opaque output pixel. The 512-entry palette
  still fits in one block, so both ports remain available as SDP.

### Profiles and block count

| Build | Line width | Line-buffer blocks | Core BSRAM | Notes |
|---|---:|---:|---:|---|
| Core default, `MAX_W=1920` | 32 bits (`RGB + alpha`) | 8 | 23 | Full alpha overlay |
| Core `GENERATE_ONLY=1`, `MAX_W=1920` | 24 bits (`RGB`) | 6 | 21 | No per-pixel overlay alpha |
| `tileveil_vga_top` (`MAX_W=640`, generation only) | 24 bits | — | 20 total | Includes 3 blocks in the VGA bridge |

## Current Artix-7 mapping

Yosys `synth_xilinx -family xc7` on the same default core produces:

| Resource | Result |
|---|---:|
| `RAMB36E1` | 11 |
| `RAMB18E1` | 1 |
| Equivalent 18 Kb blocks | 23 |
| Raw RAM bits | 423,936 |
| LUT2–LUT6 cells | 4,019 |
| FFs | 3,991 |
| DSPs | 0 |
| Distributed RAM | 30 × `RAM32M` |

The 36 Kb mapping gives the same useful-bit ratio as Gowin because 9/18-bit
widths divide both block sizes evenly. The palette lands in the half-height
`RAMB18E1`; the rest pack into eleven 36 Kb tiles.

## Cross-vendor geometry estimate

Estimated block counts for the default core at `MAX_W=1920`:

| RAM | Gowin 18 Kb | AMD 36 Kb | Intel 20 Kb |
|---|---:|---:|---:|
| Map | 8 | 4 `RAMB36` | 8 M20K |
| Pattern | 4 | 2 `RAMB36` | 4 M20K |
| Palette | 1 | 1 `RAMB18` | 1 M20K |
| Line buffer | 8 | 4 `RAMB36` | 7 M20K |
| Sprite line | 2 | 1 `RAMB36` | 2 M20K |
| **Total** | **23** | **11 `RAMB36` + 1 `RAMB18`** | **22 M20K** |

Intel's 20 Kb blocks have a 5-bit width granularity. The x5 deep mode packs a
134 Kb line-buffer pair into seven blocks, but 16-bit map words and 9-bit
sprite-line entries waste bits at that granularity; expected useful-bit
efficiency is roughly 84% declared / 82% active at 1920. Treat the M20K column
as a design estimate until it is synthesized in Quartus.

## TileVeil's small / distributed arrays

Gowin maps the small non-BSRAM arrays to 53 `RAM16SDP4` cells (64 physical
bits each): 3,392 physical bits, or about 8% of GW2AR-18 distributed RAM.

| Array | Logical shape | Useful bits | `RAM16SDP4` cells | Physical bits | Efficiency |
|---|---:|---:|---:|---:|---:|
| OAM XY/tile | 32 × 32 | 1,024 | 16 | 1,024 | 100% |
| OAM attributes | 32 × 9 | 288 | 6 | 384 | 75% |
| Stream output FIFO | 4 × 26 | 104 | 7 | 448 | 23% |
| `job_left32` | 2 × 32 | 64 | 8 | 512 | 12.5% |
| `job_left64` | 2 × 64 | 128 | 16 | 1,024 | 12.5% |
| **Total** | | **1,608** | **53** | **3,392** | **47.4%** |

These low ratios look inefficient, but the absolute cost is tiny. Replacing
depth-2/4 LUTRAM with flip-flops and read muxes would consume more LUTs than it
saves. Keep small FIFOs/control state in distributed RAM or registers.

## Sizing rules learned in this design

### Width rounding and alpha

- Gowin/AMD width granularity is 9 bits; Intel is 5 bits. Always count the
  rounded width, not the declared width.
- Line buffer default: 24-bit RGB + 8-bit alpha = 32 bits → 4 blocks per bank.
  `GENERATE_ONLY` drops alpha (24 bits → 3 blocks per bank), saving **2 BSRAMs**
  at 1920 width.
- A narrower alpha only helps if it crosses the rounding boundary. On Gowin,
  24-bit RGB + 3-bit alpha = 27 bits → 3 blocks/bank (same 2-block saving), but
  24-bit RGB + 4-bit alpha = 28 bits → still 4 blocks/bank. If a 3-bit alpha
  profile is added later, it needs dithering to hide 8-level banding; keep the
  8-bit default otherwise.
- Trimming palette alpha from 8 bits saves **no** blocks: the palette is one
  block regardless, and the remaining width still fits one 18 Kb/x36 block.
- `GENERATE_ONLY` is the clean resource knob because dropping overlay alpha
  requires no per-pixel bit reduction tradeoff.

### Exploit spare depth and width before adding blocks

- The palette block is 512 entries deep; the original 256-entry palette used
  only half of it. Adding BG palette bank bits (`BGn_ALPHA[9:8]`) and a global
  sprite bank bit (`SPRITE_CTRL.PAL_BANK`) exposes all 512 entries at **zero
  extra BSRAM**.
- The map array declares 16 bits per entry, but Gowin rounds it to an 18-bit
  physical width. Two spare bits per map entry exist physically; using them
  would still cost 8 blocks. For BG palette selection, CSR bank bits are more
  flexible and keep the 16-bit map format vendor-portable.
- If a 9-bit BG palette index requires a wider map entry later, check the
  vendor's rounded width first: 17–18 bits still fit the same Gowin/AMD block
  count, while Intel M20K would see a different packing boundary.

### Prefer SDP and avoid unnecessary tags

- Use one write port and one read port where the workload permits. Map/pattern
  are capacity-bound, while line buffers are genuinely port-bound; do not
  merge arrays unless their ports and clocks truly allow it.
- Per-pixel tags are expensive because they widen the hottest memory. The
  original sprite line RAM carried a 12-bit line tag per pixel; double-buffering
  the 9-bit sprite line (`{behind, palette[3:0], pixel[3:0]}`) and clearing the
  inactive bank during emission removed the tag and cut the sprite line RAM
  from 3 BSRAMs to 2. The clear uses the otherwise-idle write port in the
  emitter, so it costs no extra line cycles.
- In BRAM, a width reduction only pays when it crosses a block granularity.
  With LUTRAM, even a small field-width reduction can change the cell count
  (OAM attributes 32×8 → 4 cells vs 32×9 → 6 cells), but the area is still
  negligible; trim fields for correctness and collision avoidance first.

### Keep the inference clean

- `rtl/tileveil_ram_sdp.v` is the single SDP BRAM wrapper: registered write
  request and registered synchronous read output. Map, palette, line buffers,
  sprite line, and OAM all use it.
- `rtl/tileveil_pattern_ram.v` is separate because CPU pattern writes need
  byte enables inside a 64-bit word. Trying to share the SDP wrapper by doing
  read-modify-write would add ports and latency for no block saving.
- Do not add asynchronous reset to inferred RAM arrays or split a RAM's write
  across multiple always blocks; keep one synchronous write process and one
  read process per wrapper so tools infer the intended primitive.
- Gate read enables (`spr_lb_re` with `cfg_sprite_en_q`) for power when the
  consumer is idle; expect no block count change.
- After memory-width/shape changes, resynthesize with the target vendor tool.
  Yosys is useful for quick sizing, but final block packing and timing belong
  in Gowin EDA, Vivado, or Quartus.
