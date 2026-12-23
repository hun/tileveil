#include "tileveil.hpp"

#include <algorithm>
#include <cstdint>

namespace tileveil {

namespace {

inline int sign_extend12(uint32_t v) {
    int x = static_cast<int>(v & 0xFFFu);
    if (x & 0x800) x -= 0x1000;
    return x;
}

inline int16_t s16(uint32_t v) {
    return static_cast<int16_t>(v & 0xFFFFu);
}

inline int wrap_mod_signed(int value, int mod) {
    if (mod <= 0) return 0;
    int r = value % mod;
    if (r < 0) r += mod;
    return r;
}

inline uint8_t min_u8(uint8_t a, uint8_t b) {
    return a < b ? a : b;
}

inline uint32_t blend_channel(uint32_t base, uint32_t ov, uint8_t alpha) {
    if (alpha == 0) return base;
    if (alpha == 255) return ov;
    return (ov * alpha + base * (256u - alpha)) >> 8;
}

}  // namespace

TileVeil::TileVeil()
    : map_(regs::kMapEntries, 0),
      pattern_(regs::kPatternBytes, 0),
      palette_(regs::kPaletteEntries, 0),
      oam_xy_(regs::kNumSprites, 0),
      oam_attr_(regs::kNumSprites, 0) {}

void TileVeil::latch_active() {
    ActiveCfg a;
    a.enable    = (ctrl_ & regs::kCtrlEnable) != 0;
    a.overlay   = (ctrl_ & regs::kCtrlOverlay) != 0;
    a.bypass    = (ctrl_ & regs::kCtrlBypass) != 0;
    a.sprite_en = (sprite_ctrl_ & regs::kSpriteCtrlEnable) != 0;
    a.spr_bank  = (sprite_ctrl_ & regs::kSpriteCtrlPalBank) != 0;
    a.mode_sel  = (ctrl_ & regs::kCtrlModeMask) >> regs::kCtrlModeShift;
    a.w = static_cast<int>(geom_w_);
    a.h = static_cast<int>(geom_h_);
    a.spr_pat_base = spr_pat_base_;

    for (int l = 0; l < 2; ++l) {
        LayerCfg& b = a.bg[l];
        b.enable   = (bg_enable_ & (1u << l)) != 0;
        b.tile16   = (bg_enable_ & (1u << (4 + l))) != 0;
        b.map_base = bg_regs_[l][0] & 0xFFFFu;
        b.pat_base = bg_regs_[l][1] & 0xFFFFu;
        b.scroll_x = s16(bg_regs_[l][2]);
        b.scroll_y = s16(bg_regs_[l][3]);
        b.map_w    = bg_regs_[l][4] & 0xFFFFu;
        b.map_h    = bg_regs_[l][5] & 0xFFFFu;
        b.stride   = bg_regs_[l][6] & 0xFFFFu;
        b.alpha    = static_cast<uint8_t>(bg_regs_[l][7] & 0xFFu);
        b.pal_bank = static_cast<uint8_t>(
            (bg_regs_[l][7] >> regs::kBgAlphaBankShift) & 3u);
    }
    active_ = a;
}

void TileVeil::write(uint32_t offset, uint32_t value) {
    // Apertures first (addresses are unique).
    if (offset == regs::kRegClutWr)   { clut_idx_ = value; return; }
    if (offset == regs::kRegClutData) {
        if (clut_idx_ < static_cast<uint32_t>(regs::kPaletteEntries))
            palette_[clut_idx_] = value;
        ++clut_idx_;
        return;
    }
    if (offset == regs::kRegMapWr)    { map_idx_ = value; return; }
    if (offset == regs::kRegMapData) {
        if (map_idx_ < static_cast<uint32_t>(regs::kMapEntries))
            map_[map_idx_] = static_cast<uint16_t>(value & 0xFFFFu);
        ++map_idx_;
        return;
    }
    if (offset == regs::kRegPatWr)    { pat_idx_ = value; return; }
    if (offset == regs::kRegPatData) {
        if (pat_idx_ < static_cast<uint32_t>(regs::kPatternBytes))
            pattern_[pat_idx_] = static_cast<uint8_t>(value & 0xFFu);
        ++pat_idx_;
        return;
    }
    if (offset == regs::kRegOamWr)    { oam_idx_ = value; return; }
    if (offset == regs::kRegOamData) {
        if (oam_idx_ < static_cast<uint32_t>(regs::kNumSprites))
            oam_xy_[oam_idx_] = value;
        ++oam_idx_;
        return;
    }
    if (offset == regs::kRegOamAttrWr) { oam_attr_idx_ = value; return; }
    if (offset == regs::kRegOamAttrData) {
        if (oam_attr_idx_ < static_cast<uint32_t>(regs::kNumSprites))
            oam_attr_[oam_attr_idx_] = value;
        ++oam_attr_idx_;
        return;
    }

    switch (offset) {
        case regs::kRegCtrl: {
            bool was_en = (ctrl_ & regs::kCtrlEnable) != 0;
            ctrl_ = value & regs::kCtrlMask;
            bool now_en = (ctrl_ & regs::kCtrlEnable) != 0;
            if (now_en && !was_en) latch_active();
            break;
        }
        case regs::kRegGeomW:      geom_w_ = value; break;
        case regs::kRegGeomH:      geom_h_ = value; break;
        case regs::kRegBgEnable:   bg_enable_ = value & regs::kBgEnableMask; break;
        case regs::kRegSpriteCtrl: sprite_ctrl_ = value & regs::kSpriteCtrlMask; break;
        case regs::kRegSprPatBase: spr_pat_base_ = value & 0xFFFFu; break;
        default:
            if (offset >= regs::kRegBgBase && offset < regs::kRegBgBase + 0x40) {
                uint32_t l = (offset >= regs::kRegBgBase + regs::kRegBgStride) ? 1u : 0u;
                uint32_t off = (offset - regs::kRegBgBase) % regs::kRegBgStride;
                uint32_t reg = off / 4u;
                if (reg < 8u) {
                    uint32_t mask = (reg == 7u)
                        ? (0xFFu | regs::kBgAlphaBankMask) : 0xFFFFu;
                    bg_regs_[l][reg] = value & mask;
                }
            }
            break;
    }
}

uint32_t TileVeil::read(uint32_t offset) const {
    switch (offset) {
        case regs::kRegId:         return regs::kId;
        case regs::kRegCtrl:       return ctrl_;
        case regs::kRegStatus:     return status();
        case regs::kRegGeomW:      return geom_w_;
        case regs::kRegGeomH:      return geom_h_;
        case regs::kRegBgEnable:   return bg_enable_;
        case regs::kRegSpriteCtrl: return sprite_ctrl_;
        case regs::kRegSprPatBase: return spr_pat_base_;
        default:
            if (offset >= regs::kRegBgBase && offset < regs::kRegBgBase + 0x40) {
                uint32_t l = (offset >= regs::kRegBgBase + regs::kRegBgStride) ? 1u : 0u;
                uint32_t off = (offset - regs::kRegBgBase) % regs::kRegBgStride;
                uint32_t reg = off / 4u;
                if (reg < 8u) return bg_regs_[l][reg];
            }
            return 0;
    }
}

uint32_t TileVeil::status() const {
    uint32_t st = 0;
    if (active_.enable && active_.w > 0 && active_.w <= regs::kMaxW &&
        active_.h > 0 && active_.h <= regs::kMaxH)
        st |= regs::kStatusActive;
    st |= (frame_toggle_ & 1u) << 2;
    return st;
}

uint32_t TileVeil::pattern_pixel(int bpp, int pat_base, int tile, int row,
                                int col) const {
    // Packed layout: bpp bits per pixel, 8 pixels per row, MSB first.
    const int bitpos = (row * 8 + col) * bpp;
    const int tile_bytes = 8 * bpp;
    const int addr = pat_base + tile * tile_bytes + (bitpos >> 3);
    if (addr < 0 || addr >= regs::kPatternBytes) return 0;
    const uint8_t b = pattern_[static_cast<size_t>(addr)];
    const int shift = 8 - bpp - (bitpos & 7);
    const uint32_t mask = (1u << bpp) - 1u;
    return (static_cast<uint32_t>(b) >> shift) & mask;
}

void TileVeil::compute_layer(const ActiveCfg& cfg, int layer, int x, int y,
                            LayerPix& out) const {
    out = LayerPix{};
    const LayerCfg& bg = cfg.bg[layer];
    if (!bg.enable || bg.map_w == 0 || bg.map_h == 0) return;

    const bool mode11 = (cfg.mode_sel == regs::kMode11);
    const bool tile16 = (cfg.mode_sel == regs::kMode10) ||
                        (mode11 && bg.tile16);
    const int bpp = mode11 ? 8 : 4;
    const int tile_px = tile16 ? 16 : 8;
    const int map_px_w = static_cast<int>(bg.map_w) * tile_px;
    const int map_px_h = static_cast<int>(bg.map_h) * tile_px;
    const int stride = (bg.stride != 0) ? static_cast<int>(bg.stride)
                                        : static_cast<int>(bg.map_w);
    if (map_px_w <= 0 || map_px_h <= 0) return;

    const int wx = wrap_mod_signed(x + static_cast<int>(bg.scroll_x), map_px_w);
    const int wy = wrap_mod_signed(y + static_cast<int>(bg.scroll_y), map_px_h);
    const int tx = wx / tile_px;
    const int ty = wy / tile_px;
    int lx = wx % tile_px;
    int ly = wy % tile_px;

    const int64_t mi = static_cast<int64_t>(bg.map_base) +
                       static_cast<int64_t>(ty) * stride + tx;
    if (mi < 0 || mi >= regs::kMapEntries) return;
    const uint16_t e = map_[static_cast<size_t>(mi)];
    int tile = static_cast<int>(e & regs::kMapTileMask);
    if (tile == 0) return;  // TileVeil transparent-tile sentinel.
    const int pal = static_cast<int>((e >> regs::kMapPalShift) & 7u);
    const bool prio = (e & regs::kMapPrioBit) != 0;
    if (e & regs::kMapHFlipBit) lx = tile_px - 1 - lx;
    if (e & regs::kMapVFlipBit) ly = tile_px - 1 - ly;

    int px = lx, py = ly;
    int t = tile;
    if (tile16) {
        const int sub_x = lx / 8;
        const int sub_y = ly / 8;
        px = lx % 8;
        py = ly % 8;
        t = (tile & ~3) + sub_y * 2 + sub_x;
    }
    const int pat_base = static_cast<int>(bg.pat_base & ~7u);
    const uint32_t p = pattern_pixel(bpp, pat_base, t, py, px);
    if (p == 0) return;

    const int cidx = (bpp == 4)
        ? (static_cast<int>(bg.pal_bank) * 128 + pal * 16 + static_cast<int>(p))
        : (static_cast<int>(bg.pal_bank & 1u) * 256 + static_cast<int>(p));
    const uint32_t entry = palette_[static_cast<size_t>(cidx & 0x1FF)];
    out.valid = true;
    out.high  = prio;
    out.rgb   = entry & 0xFFFFFFu;
    out.alpha = min_u8(bg.alpha, static_cast<uint8_t>((entry >> 24) & 0xFFu));
}

void TileVeil::rasterize_sprites(const ActiveCfg& cfg, int y,
                                std::vector<SpritePix>& line) const {
    line.assign(static_cast<size_t>(cfg.w), SpritePix{});
    if (!cfg.sprite_en) return;
    const int pat_base = static_cast<int>(cfg.spr_pat_base & ~7u);

    // Draw highest OAM index first; lower indices overwrite => OAM order priority.
    for (int i = regs::kNumSprites - 1; i >= 0; --i) {
        const uint32_t attr = oam_attr_[static_cast<size_t>(i)];
        if (!(attr & regs::kSprAttrEnable)) continue;
        const uint32_t xy = oam_xy_[static_cast<size_t>(i)];
        const int sx0 = sign_extend12(xy & 0xFFFu);
        const int sy0 = sign_extend12((xy >> 12) & 0xFFFu);
        const int tile = static_cast<int>((xy >> 24) & 0xFFu);
        const int size = (attr & regs::kSprAttrSize16) ? 16 : 8;
        if (y < sy0 || y >= sy0 + size) continue;
        int row = y - sy0;
        if (attr & regs::kSprAttrVFlip) row = size - 1 - row;
        const bool hflip = (attr & regs::kSprAttrHFlip) != 0;
        const bool behind = (attr & regs::kSprAttrBehind) != 0;
        const int pal = static_cast<int>((attr >> regs::kSprAttrPalShift) & 0xFu);

        int tile_sub_base = tile;
        int py = row;
        if (size == 16) {
            const int sub_y = row / 8;
            py = row % 8;
            tile_sub_base = (tile & ~3) + sub_y * 2;
        }
        for (int col = 0; col < size; ++col) {
            const int sx = sx0 + col;
            if (sx < 0 || sx >= cfg.w) continue;
            const int c = hflip ? (size - 1 - col) : col;
            int tile_sub = tile_sub_base;
            int px = c;
            if (size == 16) {
                tile_sub += c / 8;
                px = c % 8;
            }
            const uint32_t p = pattern_pixel(4, pat_base, tile_sub, py, px);
            if (p == 0) continue;
            const int pidx = (cfg.spr_bank ? 256 : 0) + pal * 16 +
                             static_cast<int>(p);
            const uint32_t entry = palette_[static_cast<size_t>(pidx & 0x1FF)];
            SpritePix sp;
            sp.valid  = true;
            sp.behind = behind;
            sp.rgb    = entry & 0xFFFFFFu;
            sp.alpha  = static_cast<uint8_t>((entry >> 24) & 0xFFu);
            line[static_cast<size_t>(sx)] = sp;
        }
    }
}

void TileVeil::render_rgba(const Frame& base, Frame& out, bool overlay_mode) {
    const ActiveCfg& cfg = active_;
    if (!cfg.enable || cfg.w <= 0 || cfg.h <= 0 ||
        cfg.w > regs::kMaxW || cfg.h > regs::kMaxH) {
        out.resize(std::max(0, cfg.w), std::max(0, cfg.h));
        return;
    }
    out.resize(cfg.w, cfg.h);

    if (overlay_mode && cfg.bypass) {
        for (int y = 0; y < cfg.h; ++y)
            for (int x = 0; x < cfg.w; ++x)
                out.set(x, y, base.get(x, y));
        frame_toggle_ ^= 1u;
        return;
    }

    const uint32_t backdrop = palette_[0] & 0xFFFFFFu;
    std::vector<SpritePix> sprite_line;

    for (int y = 0; y < cfg.h; ++y) {
        rasterize_sprites(cfg, y, sprite_line);
        for (int x = 0; x < cfg.w; ++x) {
            LayerPix lp[2];
            compute_layer(cfg, 0, x, y, lp[0]);
            if (cfg.mode_sel == regs::kMode9)
                compute_layer(cfg, 1, x, y, lp[1]);
            else
                lp[1] = LayerPix{};
            const SpritePix& sp = sprite_line[static_cast<size_t>(x)];

            bool got = false;
            bool got_sprite = false;
            uint32_t color = backdrop;
            uint8_t alpha = 0;

            // High-priority BG layers, layer 0 before layer 1.
            if (lp[0].valid && lp[0].high) {
                color = lp[0].rgb; alpha = lp[0].alpha; got = true;
            } else if (lp[1].valid && lp[1].high) {
                color = lp[1].rgb; alpha = lp[1].alpha; got = true;
            } else if (sp.valid && !sp.behind) {
                color = sp.rgb; alpha = sp.alpha; got = true; got_sprite = true;
            } else if (lp[0].valid && !lp[0].high) {
                color = lp[0].rgb; alpha = lp[0].alpha; got = true;
            } else if (lp[1].valid && !lp[1].high) {
                color = lp[1].rgb; alpha = lp[1].alpha; got = true;
            } else if (sp.valid && sp.behind) {
                color = sp.rgb; alpha = sp.alpha; got = true; got_sprite = true;
            }
            (void)got;
            (void)got_sprite;

            if (!overlay_mode) {
                out.set(x, y, got ? (color & 0xFFFFFFu) : backdrop);
            } else {
                const Pixel bp = base.get(x, y);
                uint32_t r = (bp >> 16) & 0xFFu;
                uint32_t g = (bp >> 8) & 0xFFu;
                uint32_t b = bp & 0xFFu;
                if (got) {
                    r = blend_channel(r, (color >> 16) & 0xFFu, alpha);
                    g = blend_channel(g, (color >> 8) & 0xFFu, alpha);
                    b = blend_channel(b, color & 0xFFu, alpha);
                }
                out.set(x, y, rgb(r, g, b));
            }
        }
    }
    frame_toggle_ ^= 1u;
}

void TileVeil::render_frame(Frame& out) {
    Frame dummy;
    const bool ov = active_.overlay;
    render_rgba(dummy, out, ov);
}

void TileVeil::render_overlay_frame(const Frame& base, Frame& out) {
    render_rgba(base, out, true);
}

}  // namespace tileveil
