// tileveil.hpp — golden C++ model for TileVeil.
//
// Implements the sparse EXT overlay profile: modes 8-11, per-layer map
// geometry/stride/wrap, H/V flip, tile code 0 transparent tile, 8-bit layer
// and palette alpha, 512-entry banked palette, 32 4bpp sprites, generate mode,
// and overlay blending.

#pragma once

#include "frame.hpp"
#include "tileveil_regmap.hpp"

#include <cstdint>
#include <vector>

namespace tileveil {

class TileVeil {
public:
    TileVeil();

    // CSR / aperture access (matches rtl/cheby/tileveil_regs.cheby).
    void     write(uint32_t offset, uint32_t value);
    uint32_t read(uint32_t offset) const;

    // Render an active generate-mode frame using the latched config.
    void render_frame(Frame& out);
    // Render an overlay-mode frame: blend the latched overlay config over base.
    void render_overlay_frame(const Frame& base, Frame& out);

    // Current STATUS register value.
    uint32_t status() const;

private:
    struct LayerCfg {
        bool     enable   = false;
        bool     tile16   = false;
        uint32_t map_base = 0;
        uint32_t pat_base = 0;
        int32_t  scroll_x = 0;
        int32_t  scroll_y = 0;
        uint32_t map_w    = 0;
        uint32_t map_h    = 0;
        uint32_t stride   = 0;
        uint8_t  alpha    = 0;
        uint8_t  pal_bank = 0;
    };

    struct ActiveCfg {
        bool     enable    = false;
        bool     overlay   = false;
        bool     bypass    = false;
        bool     sprite_en = false;
        bool     spr_bank  = false;
        uint32_t mode_sel  = 0;  // 0..3 => modes 8..11
        int      w         = 0;
        int      h         = 0;
        uint32_t spr_pat_base = 0;
        LayerCfg bg[2];
    };

    struct LayerPix {
        bool     valid = false;
        bool     high  = false;
        uint32_t rgb   = 0;
        uint8_t  alpha = 0;
    };

    struct SpritePix {
        bool     valid  = false;
        bool     behind = false;
        uint32_t rgb    = 0;
        uint8_t  alpha  = 0;
    };

    void latch_active();
    void compute_layer(const ActiveCfg& cfg, int layer, int x, int y,
                       LayerPix& out) const;
    uint32_t pattern_pixel(int bpp, int pat_base, int tile, int row,
                           int col) const;
    void rasterize_sprites(const ActiveCfg& cfg, int y,
                           std::vector<SpritePix>& line) const;
    void render_rgba(const Frame& base, Frame& out, bool overlay_mode);

    // Shadow CSR registers.
    uint32_t ctrl_ = 0;
    uint32_t geom_w_ = 0;
    uint32_t geom_h_ = 0;
    uint32_t bg_enable_ = 0;
    uint32_t sprite_ctrl_ = 0;
    uint32_t spr_pat_base_ = 0;
    uint32_t bg_regs_[2][8] = {};
    uint32_t clut_idx_ = 0, map_idx_ = 0, pat_idx_ = 0;
    uint32_t oam_idx_ = 0, oam_attr_idx_ = 0;

    // Working set.
    std::vector<uint16_t> map_;
    std::vector<uint8_t>  pattern_;
    std::vector<uint32_t> palette_;   // {alpha8, RGB888}
    std::vector<uint32_t> oam_xy_;    // {tile8, signed_y12, signed_x12}
    std::vector<uint32_t> oam_attr_;

    ActiveCfg active_;
    uint32_t  frame_toggle_ = 0;
};

}  // namespace tileveil
