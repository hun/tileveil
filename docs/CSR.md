# TileVeil CSR and Memory Map

TileVeil exposes one AXI4-Lite 32-bit slave port (`0x000–0xFFF`) and five
auto-incrementing write apertures. The generated RTL/header are committed:

- `rtl/cheby/tileveil_regs.cheby`
- `rtl/cheby/gen/tileveil_regs.v`
- `rtl/cheby/gen/tileveil_regs.h`
- C++ mirror: `sim/include/tileveil_regmap.hpp`

Byte writes (`WSTRB`) are not supported; use aligned 32-bit writes. Reads return
zero for write-only registers and reserved fields. Reset clears all writable
registers; `ID` is a constant.

## Global registers

| Offset | Name | Access | Reset | Contents |
|---|---|---|---|---|
| `0x00` | `ID` | RO | `0x54494C45` | Identity register (`"TILE"` ASCII constant) |
| `0x04` | `CTRL` | RW | 0 | See `CTRL` fields below |
| `0x08` | `STATUS` | RO | 0 | bit0 ACTIVE, bit1 BUSY, bit2 FRAME toggle |
| `0x0C` | `GEOM_W` | RW | 0 | Active width in pixels, `1..MAX_W` |
| `0x10` | `GEOM_H` | RW | 0 | Active height in lines, `1..MAX_H` (default max 4095) |
| `0x14` | `BG_ENABLE` | RW | 0 | Layer enables and 16×16 selects |
| `0x18` | `SPRITE_CTRL` | RW | 0 | bit0 sprite layer enable, bit1 global sprite palette bank |
| `0x1C` | `SPR_PAT_BASE` | RW | 0 | Sprite pattern byte base; low 3 bits forced to 0 |

### `CTRL`

| Bits | Field | Meaning |
|---|---|---|
| 0 | `ENABLE` | Enables the core. Configuration is latched after `ENABLE` goes high. |
| 1 | `MODE` | `0` = generate, `1` = overlay |
| 2 | `BYPASS` | In overlay mode, pass `s_axis` straight to `m_axis` |
| 5:4 | `MODE_SEL` | `0`=mode 8, `1`=mode 9, `2`=mode 10, `3`=mode 11 |

Disable the core (`CTRL.ENABLE=0`) before reconfiguring persistent working-set
RAMs or geometry.

### `BG_ENABLE`

| Bit | Field | Meaning |
|---|---|---|
| 0 | `BG0` | Enable layer 0 |
| 1 | `BG1` | Enable layer 1 (mode 9 only) |
| 4 | `BG0_TILE16` | Select 16×16 tiles on layer 0 (mode 11) |
| 5 | `BG1_TILE16` | Reserved/ignored (mode 11 is single-layer) |

Mode 10 always uses 16×16 4bpp tiles on layer 0; modes 8 and 9 use 8×8 4bpp
tiles.

## Per-layer blocks

Each layer has eight 16-bit registers at a 0x20-byte stride:

| Offset from BG0 `0x20` / BG1 `0x40` | Name | Contents |
|---|---|---|
| `+0x00` | `MAP_BASE` | Tilemap entry index base (`0..8191`) |
| `+0x04` | `PAT_BASE` | Pattern byte base; low 3 bits forced to 0 |
| `+0x08` | `SCROLL_X` | Signed 16-bit horizontal scroll in pixels |
| `+0x0C` | `SCROLL_Y` | Signed 16-bit vertical scroll in pixels |
| `+0x10` | `MAP_W` | Map width in tiles |
| `+0x14` | `MAP_H` | Map height in tiles |
| `+0x18` | `STRIDE` | Map row stride in entries; `0` means `MAP_W` |
| `+0x1C` | `ALPHA` | bits7:0 layer alpha `0..255`; bits9:8 `PAL_BANK` high palette-bank bits |

## Write apertures

Each aperture has an index register and a data register. Writing the index
selects the starting entry. Writing the data register stores the payload and
increments the index by one. Out-of-range data writes are ignored while the
index still increments. Index values are not masked.

| Index / data offsets | Name | Entry memory | Data format |
|---|---|---|---|
| `0x100` / `0x104` | `CLUT_WR` / `CLUT_DATA` | 512 entries | `{alpha8, R[7:0], G[7:0], B[7:0]}` |
| `0x200` / `0x204` | `MAP_WR` / `MAP_DATA` | 8192 entries | 16-bit tilemap entry (`MAP_DATA[15:0]`) |
| `0x300` / `0x304` | `PAT_WR` / `PAT_DATA` | 8192 bytes | 8-bit pattern byte (`PAT_DATA[7:0]`) |
| `0x400` / `0x404` | `OAM_WR` / `OAM_DATA` | 32 entries | `{tile[7:0], Y[11:0], X[11:0]}` |
| `0x408` / `0x40C` | `OAM_ATTR_WR` / `OAM_ATTR_DATA` | 32 entries | Sprite attribute word |

Aperture writes are registered in the RTL and commit to the target memory on
the following clock; allow the aperture write to complete before changing
`CTRL.ENABLE` if exact commit ordering is required.

## Tilemap entry format

Map entries are 16 bits wide, matching EXT-style tilemap entries:

| Bits | Field | Meaning |
|---|---|---|
| 9:0 | `TILE` | Tile code; `0` = fully transparent cell |
| 12:10 | `PAL` | 3-bit 4bpp palette bank (ignored for 8bpp) |
| 13 | `PRIO` | High-priority BG layer when set |
| 14 | `HFLIP` | Horizontal flip |
| 15 | `VFLIP` | Vertical flip |

Tile code `0` is the sparse-overlay fast path: no pattern or palette read is
performed for that cell.

Palette bank bits come from the per-layer `ALPHA` register (`BGn_ALPHA[9:8]`,
two bits per layer) and extend the map entry palette field:

- **4bpp:** 9-bit palette index
  `{BGn_PAL_BANK[1:0], MAP.PAL[2:0], pixel[3:0]}` — 32 banks of 16 colors
  (512 entries).
- **8bpp mode 11:** 9-bit palette index `{BGn_PAL_BANK[0], pixel[7:0]}` — the
  layer selects the lower or upper 256 entries; `MAP.PAL` and `PAL_BANK[1]`
  are ignored.
- **Sprites:** 9-bit palette index
  `{SPRITE_CTRL.PAL_BANK, OAM_ATTR.PAL[3:0], pixel[3:0]}` — the global
  `PAL_BANK` selects the lower or upper 256 entries for all sprites.

### Pattern RAM packing

Patterns are packed in pixel order, **MSB first**, with 8 pixels per row:

- 8×8 4bpp tile: 32 bytes; two pixels per byte, high nibble first.
- 8×8 8bpp tile: 64 bytes; one pixel per byte.
- 16×16 tile: four 8×8 subtiles in row-major order (`top-left`, `top-right`,
  `bottom-left`, `bottom-right`). 4bpp 16×16 tile codes must be multiples of 4;
  codes 0–3 are reserved for the transparent tile group in the toolkit.

`PAT_BASE` is byte-addressed and rounded down to an 8-byte boundary.

## Sprite OAM formats

### XY/tile word (`OAM_DATA`)

| Bits | Field | Meaning |
|---|---|---|
| 11:0 | `X` | Signed 12-bit screen X |
| 23:12 | `Y` | Signed 12-bit screen Y |
| 31:24 | `TILE` | Sprite pattern subtile code |

### Attribute word (`OAM_ATTR_DATA`)

| Bits | Field | Meaning |
|---|---|---|
| 0 | `ENABLE` | Enable this OAM slot |
| 1 | `HFLIP` | Horizontal flip |
| 2 | `VFLIP` | Vertical flip |
| 3 | `SIZE16` | `0` = 8×8, `1` = 16×16 |
| 7:4 | `PAL` | 4-bit sprite palette bank |
| 8 | `BEHIND` | Draw behind BG layers |
| 31:9 | — | Reserved, ignored (not stored) |

Sprite pixel value `0` is transparent (color key). Lower OAM index overwrites
higher OAM index when sprites overlap. Palette entries provide sprite alpha via
their alpha byte. `SPRITE_CTRL.PAL_BANK` selects the lower or upper 256 palette
entries for all sprites; per-sprite palette selection remains 4 bits.

## Status and busy behavior

- `STATUS.ACTIVE` reflects a valid enabled frame configuration.
- `STATUS.BUSY` is high while the scanline render/output engine is busy.
- `STATUS.FRAME` toggles at frame boundaries and can be polled for vblank /
  frame synchronization.
- Overlay mode uses `s_axis` as the base stream and `m_axis` as the composed
  stream; generate mode ignores `s_axis`.
- `tuser` marks the first pixel of a frame; `tlast` marks the last active pixel
  of a line. There are no HSYNC/VSYNC/DE signals in the core itself.
