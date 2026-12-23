// tileveil_regmap.hpp — single source of truth for the TileVeil CSR/memory map.
// Mirrors rtl/cheby/tileveil_regs.cheby and is checked by the RTL smoke test.

#pragma once

#include <cstdint>

namespace tileveil {
namespace regs {

constexpr int kMaxW          = 1920;
constexpr int kMaxH          = 4095;
constexpr int kMapEntries    = 8192;   // 16 KB, 16-bit entries
constexpr int kPatternBytes  = 8192;   // 8 KB, packed tile patterns
constexpr int kPaletteEntries= 512;
constexpr int kNumSprites    = 32;

constexpr uint32_t kId = 0x54494C45u;  // "TILE"

// Register byte offsets.
constexpr uint32_t kRegId        = 0x00;
constexpr uint32_t kRegCtrl      = 0x04;
constexpr uint32_t kRegStatus    = 0x08;
constexpr uint32_t kRegGeomW     = 0x0C;
constexpr uint32_t kRegGeomH     = 0x10;
constexpr uint32_t kRegBgEnable  = 0x14;
constexpr uint32_t kRegSpriteCtrl= 0x18;
constexpr uint32_t kRegSprPatBase= 0x1C;

constexpr uint32_t kRegBgBase    = 0x20;
constexpr uint32_t kRegBgStride  = 0x20;
constexpr uint32_t kRegBg1Base   = 0x40;
constexpr uint32_t kRegBgMapBase = 0x00;
constexpr uint32_t kRegBgPatBase = 0x04;
constexpr uint32_t kRegBgScrollX = 0x08;
constexpr uint32_t kRegBgScrollY = 0x0C;
constexpr uint32_t kRegBgMapW    = 0x10;
constexpr uint32_t kRegBgMapH    = 0x14;
constexpr uint32_t kRegBgStrideReg = 0x18;
constexpr uint32_t kRegBgAlpha   = 0x1C;
constexpr int      kBgAlphaBankShift = 8;
constexpr uint32_t kBgAlphaBankMask  = 3u << kBgAlphaBankShift;

constexpr uint32_t kRegClutWr    = 0x100;
constexpr uint32_t kRegClutData  = 0x104;
constexpr uint32_t kRegMapWr     = 0x200;
constexpr uint32_t kRegMapData   = 0x204;
constexpr uint32_t kRegPatWr     = 0x300;
constexpr uint32_t kRegPatData   = 0x304;
constexpr uint32_t kRegOamWr     = 0x400;
constexpr uint32_t kRegOamData   = 0x404;
constexpr uint32_t kRegOamAttrWr = 0x408;
constexpr uint32_t kRegOamAttrData = 0x40C;

// CTRL fields.
constexpr uint32_t kCtrlEnable   = 1u << 0;
constexpr uint32_t kCtrlOverlay  = 1u << 1;
constexpr uint32_t kCtrlBypass   = 1u << 2;
constexpr uint32_t kCtrlModeMask = 3u << 4;
constexpr int      kCtrlModeShift = 4;
constexpr uint32_t kCtrlMask     = kCtrlEnable | kCtrlOverlay | kCtrlBypass |
                                   kCtrlModeMask;

constexpr uint32_t kMode8  = 0;
constexpr uint32_t kMode9  = 1;
constexpr uint32_t kMode10 = 2;
constexpr uint32_t kMode11 = 3;

// BG_ENABLE bits.
constexpr uint32_t kBgEn0       = 1u << 0;
constexpr uint32_t kBgEn1       = 1u << 1;
constexpr uint32_t kBgTile16_0  = 1u << 4;
constexpr uint32_t kBgTile16_1  = 1u << 5;
constexpr uint32_t kBgEnableMask = kBgEn0 | kBgEn1 | kBgTile16_0 | kBgTile16_1;

// SPRITE_CTRL bits.
constexpr uint32_t kSpriteCtrlEnable  = 1u << 0;
constexpr uint32_t kSpriteCtrlPalBank = 1u << 1;
constexpr uint32_t kSpriteCtrlMask = kSpriteCtrlEnable | kSpriteCtrlPalBank;

// STATUS bits.
constexpr uint32_t kStatusActive = 1u << 0;
constexpr uint32_t kStatusBusy   = 1u << 1;
constexpr uint32_t kStatusFrame  = 1u << 2;

// OAM_ATTR bits.
constexpr uint32_t kSprAttrEnable = 1u << 0;
constexpr uint32_t kSprAttrHFlip  = 1u << 1;
constexpr uint32_t kSprAttrVFlip  = 1u << 2;
constexpr uint32_t kSprAttrSize16 = 1u << 3;
constexpr uint32_t kSprAttrBehind = 1u << 8;
constexpr int      kSprAttrPalShift = 4;

// Palette index high bits supplied by the per-layer and sprite bank fields.
constexpr int      kBgPalBankShift = 7;   // 4bpp: bank[1:0]<<7 | map PAL<<4 | pixel
constexpr uint32_t kBgPalBankMask = 3u << kBgPalBankShift;

// Tilemap entry bits (EXT/SNES format), with tile code 0 reserved as the
// transparent-tile sentinel in TileVeil.
constexpr uint16_t kMapTileMask  = 0x03FFu;
constexpr int      kMapPalShift  = 10;
constexpr uint16_t kMapPalMask   = 0x07u << kMapPalShift;
constexpr uint16_t kMapPrioBit   = 1u << 13;
constexpr uint16_t kMapHFlipBit  = 1u << 14;
constexpr uint16_t kMapVFlipBit  = 1u << 15;

}  // namespace regs
}  // namespace tileveil
