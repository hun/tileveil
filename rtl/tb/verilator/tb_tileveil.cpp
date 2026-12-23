// tb_tileveil.cpp — Verilator golden-diff tests for tileveil_top.
#include "tileveil_tb.hpp"
#include "tileveil_regs.h"
#include "tileveil.hpp"
#include "tileveil_regmap.hpp"

#include <cstdint>
#include <cstdio>
#include <vector>

using namespace tileveil;
using namespace tileveil::regs;

#define CHECK_ADDR(hdr, reg) \
    static_assert((hdr) == static_cast<uint32_t>(tileveil::regs::reg), #hdr " != " #reg)

CHECK_ADDR(TILEVEIL_REGS_ID, kRegId);
CHECK_ADDR(TILEVEIL_REGS_CTRL, kRegCtrl);
CHECK_ADDR(TILEVEIL_REGS_STATUS, kRegStatus);
CHECK_ADDR(TILEVEIL_REGS_GEOM_W, kRegGeomW);
CHECK_ADDR(TILEVEIL_REGS_GEOM_H, kRegGeomH);
CHECK_ADDR(TILEVEIL_REGS_BG_ENABLE, kRegBgEnable);
CHECK_ADDR(TILEVEIL_REGS_SPRITE_CTRL, kRegSpriteCtrl);
CHECK_ADDR(TILEVEIL_REGS_SPR_PAT_BASE, kRegSprPatBase);
CHECK_ADDR(TILEVEIL_REGS_BG0_MAP_BASE, kRegBgBase + 0);
CHECK_ADDR(TILEVEIL_REGS_BG0_PAT_BASE, kRegBgBase + 4);
CHECK_ADDR(TILEVEIL_REGS_BG0_SCROLL_X, kRegBgBase + 8);
CHECK_ADDR(TILEVEIL_REGS_BG0_SCROLL_Y, kRegBgBase + 12);
CHECK_ADDR(TILEVEIL_REGS_BG0_MAP_W, kRegBgBase + 16);
CHECK_ADDR(TILEVEIL_REGS_BG0_MAP_H, kRegBgBase + 20);
CHECK_ADDR(TILEVEIL_REGS_BG0_STRIDE, kRegBgBase + 24);
CHECK_ADDR(TILEVEIL_REGS_BG0_ALPHA, kRegBgBase + 28);
CHECK_ADDR(TILEVEIL_REGS_BG1_MAP_BASE, kRegBgBase + kRegBgStride + 0);
CHECK_ADDR(TILEVEIL_REGS_BG1_ALPHA, kRegBgBase + kRegBgStride + 28);
CHECK_ADDR(TILEVEIL_REGS_CLUT_WR, kRegClutWr);
CHECK_ADDR(TILEVEIL_REGS_CLUT_DATA, kRegClutData);
CHECK_ADDR(TILEVEIL_REGS_MAP_WR, kRegMapWr);
CHECK_ADDR(TILEVEIL_REGS_MAP_DATA, kRegMapData);
CHECK_ADDR(TILEVEIL_REGS_PAT_WR, kRegPatWr);
CHECK_ADDR(TILEVEIL_REGS_PAT_DATA, kRegPatData);
CHECK_ADDR(TILEVEIL_REGS_OAM_WR, kRegOamWr);
CHECK_ADDR(TILEVEIL_REGS_OAM_DATA, kRegOamData);
CHECK_ADDR(TILEVEIL_REGS_OAM_ATTR_WR, kRegOamAttrWr);
CHECK_ADDR(TILEVEIL_REGS_OAM_ATTR_DATA, kRegOamAttrData);

static_assert(TILEVEIL_REGS_ID_PRESET == kId, "ID preset mismatch");
static_assert(TILEVEIL_REGS_CTRL_ENABLE_MASK == kCtrlEnable, "CTRL.ENABLE mismatch");
static_assert(TILEVEIL_REGS_CTRL_MODE_MASK == kCtrlOverlay, "CTRL.MODE mismatch");
static_assert(TILEVEIL_REGS_CTRL_BYPASS_MASK == kCtrlBypass, "CTRL.BYPASS mismatch");
static_assert(TILEVEIL_REGS_BG_ENABLE_BG0_MASK == kBgEn0, "BG_ENABLE.BG0 mismatch");
static_assert(TILEVEIL_REGS_BG_ENABLE_BG1_MASK == kBgEn1, "BG_ENABLE.BG1 mismatch");
static_assert(TILEVEIL_REGS_BG_ENABLE_BG0_TILE16_MASK == kBgTile16_0, "BG0 tile16 mismatch");
static_assert(TILEVEIL_REGS_SPRITE_CTRL_ENABLE_MASK == kSpriteCtrlEnable, "SPRITE_CTRL.ENABLE mismatch");
static_assert(TILEVEIL_REGS_SPRITE_CTRL_PAL_BANK_MASK == kSpriteCtrlPalBank, "SPRITE_CTRL.PAL_BANK mismatch");
static_assert(TILEVEIL_REGS_BG0_ALPHA_PAL_BANK_MASK == kBgAlphaBankMask, "BG0_ALPHA.PAL_BANK mismatch");

static uint32_t palette_rgb(int idx) {
    uint32_t r = (idx * 37 + 11) & 0xFF;
    uint32_t g = (idx * 53 + 23) & 0xFF;
    uint32_t b = (idx * 71 + 41) & 0xFF;
    return rgb(r, g, b);
}

static std::vector<uint8_t> tile4(uint8_t v) {
    std::vector<uint8_t> out(32, 0);
    for (int i = 0; i < 32; ++i)
        out[i] = static_cast<uint8_t>((v << 4) | v);
    return out;
}

static std::vector<uint8_t> tile4_rows(const std::vector<std::vector<uint8_t>>& px) {
    std::vector<uint8_t> out(32, 0);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; x += 2)
            out[y * 4 + x / 2] = static_cast<uint8_t>(((px[y][x] & 0xF) << 4) |
                                                       (px[y][x + 1] & 0xF));
    return out;
}

static std::vector<uint8_t> tile8(uint8_t base) {
    std::vector<uint8_t> out(64, 0);
    for (int i = 0; i < 64; ++i)
        out[i] = static_cast<uint8_t>((base + i) & 0xFF);
    return out;
}

struct Rig {
    TileVeil model;
    TileVeilTb tb;
    Rig() { tb.reset(); }

    void wr(uint32_t addr, uint32_t val) {
        tb.write(addr, val);
        model.write(addr, val);
    }
    void pal(int idx, uint32_t rgbv, uint8_t a = 255) {
        wr(kRegClutWr, static_cast<uint32_t>(idx));
        wr(kRegClutData, (static_cast<uint32_t>(a) << 24) | (rgbv & 0xFFFFFFu));
    }
    void fill_pal() {
        for (int i = 0; i < 256; ++i) pal(i, palette_rgb(i), 255);
    }
    void pat(int base, const std::vector<uint8_t>& bytes) {
        wr(kRegPatWr, static_cast<uint32_t>(base));
        for (uint8_t b : bytes) wr(kRegPatData, b);
    }
    void map(int idx, uint16_t e) {
        wr(kRegMapWr, static_cast<uint32_t>(idx));
        wr(kRegMapData, e);
    }
    void bg(int layer, uint32_t map_base, uint32_t pat_base,
            uint16_t sx, uint16_t sy, uint16_t mw, uint16_t mh,
            uint16_t stride, uint16_t alpha = 255) {
        uint32_t b = kRegBgBase + layer * kRegBgStride;
        wr(b + kRegBgMapBase, map_base);
        wr(b + kRegBgPatBase, pat_base);
        wr(b + kRegBgScrollX, sx);
        wr(b + kRegBgScrollY, sy);
        wr(b + kRegBgMapW, mw);
        wr(b + kRegBgMapH, mh);
        wr(b + kRegBgStrideReg, stride);
        wr(b + kRegBgAlpha, alpha);
    }
    void oam(int idx, uint32_t xy, uint32_t attr) {
        wr(kRegOamWr, static_cast<uint32_t>(idx));
        wr(kRegOamData, xy);
        wr(kRegOamAttrWr, static_cast<uint32_t>(idx));
        wr(kRegOamAttrData, attr);
    }
};

static void capture_generate(Rig& rig, int w, int h, int ready_mode,
                             const char* name) {
    Frame model_out;
    TileVeil copy = rig.model;
    copy.render_frame(model_out);

    std::vector<uint32_t> out;
    out.reserve(static_cast<size_t>(w) * h);
    int cycles = 0;
    const int max_cycles = w * h * 4 + 100000;
    while (static_cast<int>(out.size()) < w * h && cycles < max_cycles) {
        ++cycles;
        bool rdy = true;
        if (ready_mode == 1) rdy = (cycles % 8) < 5;
        else if (ready_mode == 2) rdy = ((cycles / 50) % 2) == 0;
        rig.tb.dut->m_axis_tready = rdy;
        rig.tb.settle();
        bool v = rig.tb.dut->m_axis_tvalid;
        uint32_t d = rig.tb.dut->m_axis_tdata;
        bool u = rig.tb.dut->m_axis_tuser;
        bool l = rig.tb.dut->m_axis_tlast;
        bool hs = v && rdy;
        int idx = static_cast<int>(out.size());
        if (hs) {
            if (d != model_out.get(idx % w, idx / w) && out.size() < 20) {
                int ox = idx % w, oy = idx / w;
                std::fprintf(stderr, "gen mismatch %s at (%d,%d): got %06x exp %06x\n",
                             name, ox, oy, d, model_out.get(ox, oy));
            }
            tileveil_check(d == model_out.get(idx % w, idx / w), name);
            if (idx == 0) tileveil_check(u, "generate tuser on first pixel");
            else tileveil_check(!u, "generate tuser not asserted mid-frame");
            bool want_last = ((idx % w) == (w - 1));
            tileveil_check(l == want_last, "generate tlast at active line end");
            out.push_back(d);
        }
        rig.tb.rise();
        rig.tb.low();
    }
    tileveil_check(static_cast<int>(out.size()) == w * h, "generate capture timeout");
    rig.tb.dut->m_axis_tready = 0;
    rig.tb.settle();
}

static void capture_overlay(Rig& rig, const Frame& base,
                            const Frame& expected, int w, int h,
                            bool stall_in, bool stall_out, const char* name,
                            int* cycles_out = nullptr) {
    int src_x = 0, src_y = 0;
    bool src_done = false;
    int out_idx = 0;
    int cycles = 0;
    const int max_cycles = w * h * 6 + 200000;
    bool prev_m_stall = false;
    uint32_t held_data = 0;
    bool held_user = false, held_last = false;

    while ((!src_done || out_idx < w * h) && cycles < max_cycles) {
        ++cycles;
        bool in_valid = !src_done;
        if (stall_in && (cycles % 11) < 2) in_valid = false;
        rig.tb.dut->s_axis_tvalid = in_valid;
        rig.tb.dut->s_axis_tdata  = base.get(src_x, src_y);
        rig.tb.dut->s_axis_tuser  = (src_x == 0 && src_y == 0);
        rig.tb.dut->s_axis_tlast  = (src_x == w - 1);

        bool out_rdy = !(stall_out && (cycles % 13) < 3);
        rig.tb.dut->m_axis_tready = out_rdy;

        rig.tb.settle();
        bool s_hs = rig.tb.dut->s_axis_tvalid && rig.tb.dut->s_axis_tready;
        bool v = rig.tb.dut->m_axis_tvalid;
        uint32_t d = rig.tb.dut->m_axis_tdata;
        bool u = rig.tb.dut->m_axis_tuser;
        bool l = rig.tb.dut->m_axis_tlast;
        bool m_hs = v && out_rdy;

        if (prev_m_stall) {
            tileveil_check(v, "overlay m_axis tvalid held while stalled");
            tileveil_check(d == held_data && u == held_user && l == held_last,
                       "overlay m_axis payload held while stalled");
        }
        prev_m_stall = v && !out_rdy;
        if (prev_m_stall) { held_data = d; held_user = u; held_last = l; }

        if (m_hs) {
            int ox = out_idx % w;
            int oy = out_idx / w;
            if (out_idx < w * h) {
                uint32_t exp = expected.get(ox, oy);
                if (d != exp) {
                    std::fprintf(stderr, "overlay mismatch %s at (%d,%d): got %06x exp %06x\n",
                                 name, ox, oy, d, exp);
                    tileveil_check(false, name);
                }
                if (out_idx == 0) tileveil_check(u, "overlay tuser first pixel");
                tileveil_check(l == (ox == w - 1), "overlay tlast line end");
            }
            ++out_idx;
        }

        rig.tb.rise();
        rig.tb.low();

        if (s_hs) {
            if (src_x == w - 1) {
                src_x = 0;
                if (src_y == h - 1) src_done = true;
                else ++src_y;
            } else ++src_x;
        }
    }
    if (cycles_out) *cycles_out = cycles;
    tileveil_check(src_done, name);
    tileveil_check(out_idx == w * h, "overlay capture count");
    rig.tb.dut->s_axis_tvalid = 0;
    rig.tb.dut->m_axis_tready = 0;
    rig.tb.settle();
}

static void test_smoke_regs() {
    TileVeilTb tb;
    tb.reset();
    tileveil_check(tb.read(kRegId) == kId, "RTL ID read");
    tileveil_check(tb.read(kRegCtrl) == 0, "RTL CTRL reset");
    tb.write(kRegCtrl, 0xFFFFFFFFu);
    tileveil_check(tb.read(kRegCtrl) == kCtrlMask, "RTL CTRL mask");
    tb.write(kRegBgEnable, 0xFFFFFFFFu);
    tileveil_check(tb.read(kRegBgEnable) == kBgEnableMask, "RTL BG_ENABLE mask");
    tb.write(kRegSpriteCtrl, 0xFFFFFFFFu);
    tileveil_check(tb.read(kRegSpriteCtrl) == kSpriteCtrlMask,
                   "RTL SPRITE_CTRL mask");
    tb.write(kRegBgBase + kRegBgAlpha, 0x3FFu);
    tileveil_check(tb.read(kRegBgBase + kRegBgAlpha) == 0x3FFu,
                   "RTL BG_ALPHA alpha+bank readback");
    tb.write(kRegGeomW, 320);
    tb.write(kRegGeomH, 180);
    tileveil_check(tb.read(kRegGeomW) == 320, "RTL GEOM_W");
    tileveil_check(tb.read(kRegGeomH) == 180, "RTL GEOM_H");
    tb.write(kRegCtrl, 0);
}

static void test_mode8_generate() {
    Rig rig;
    rig.fill_pal();
    auto t1 = tile4_rows({
        {1,2,3,4,5,6,7,0}, {0,1,2,3,4,5,6,7},
        {7,6,5,4,3,2,1,0}, {1,1,1,1,2,2,2,2},
        {3,3,3,3,4,4,4,4}, {5,5,5,5,6,6,6,6},
        {7,7,7,7,8,8,8,8}, {9,9,9,9,10,10,10,10}});
    rig.pat(0, tile4(9));   // tile code 0 sentinel pattern (must be ignored)
    rig.pat(32, t1);
    rig.map(0, 1);
    rig.bg(0, 0, 0, 0, 0, 2, 1, 2, 255);
    rig.wr(kRegGeomW, 16);
    rig.wr(kRegGeomH, 8);
    rig.wr(kRegBgEnable, kBgEn0);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    capture_generate(rig, 16, 8, 1, "mode8 generate");
}

static void test_mode10_tile16_generate() {
    Rig rig;
    rig.fill_pal();
    rig.pat(0, tile4(0));
    rig.pat(4 * 32, tile4(2));
    rig.pat(5 * 32, tile4(3));
    rig.pat(6 * 32, tile4(4));
    rig.pat(7 * 32, tile4(5));
    rig.map(0, 4 | kMapHFlipBit | kMapVFlipBit);
    rig.bg(0, 0, 0, 0xFFFF, 0xFFFF, 1, 1, 1, 255);
    rig.wr(kRegGeomW, 16);
    rig.wr(kRegGeomH, 16);
    rig.wr(kRegBgEnable, kBgEn0);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode10 << kCtrlModeShift));
    capture_generate(rig, 16, 16, 0, "mode10 tile16 generate");
}

static void test_mode11_8bpp_tile16_generate() {
    Rig rig;
    rig.fill_pal();
    rig.pat(0, tile8(0));
    for (int s = 0; s < 4; ++s)
        rig.pat(s == 0 ? 0 : (4 + s) * 64, tile8(static_cast<uint8_t>((s == 0 ? 4 : 4 + s) * 10)));
    // Rewrite tile 4..7 cleanly.
    rig.pat(4 * 64, tile8(40));
    rig.pat(5 * 64, tile8(50));
    rig.pat(6 * 64, tile8(60));
    rig.pat(7 * 64, tile8(70));
    rig.map(0, 4);
    rig.bg(0, 0, 0, 0, 0, 1, 1, 1, 255);
    rig.wr(kRegGeomW, 16);
    rig.wr(kRegGeomH, 16);
    rig.wr(kRegBgEnable, kBgEn0 | kBgTile16_0);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode11 << kCtrlModeShift));
    capture_generate(rig, 16, 16, 0, "mode11 8bpp tile16 generate");
}

static void test_mode9_overlay() {
    Rig rig;
    rig.fill_pal();
    rig.pat(0, tile4(0));
    rig.pat(32, tile4(1));
    rig.pat(64, tile4(2));
    rig.pat(96, tile4(3));
    rig.pat(128, tile4(4));
    rig.map(0, 1);
    rig.map(2, 2 | (1u << 10) | kMapPrioBit);
    rig.map(4, 3 | (2u << 10));
    rig.map(6, 4 | (3u << 10) | kMapPrioBit);
    rig.bg(0, 0, 0, 0, 0, 4, 2, 4, 255);
    rig.bg(1, 0, 0, 0, 0, 4, 2, 4, 200);
    rig.wr(kRegGeomW, 32);
    rig.wr(kRegGeomH, 16);
    rig.wr(kRegBgEnable, kBgEn0 | kBgEn1);
    rig.wr(kRegCtrl, kCtrlEnable | kCtrlOverlay | (kMode9 << kCtrlModeShift));
    Frame base(32, 16), exp;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 32; ++x)
            base.set(x, y, rgb((x * 7 + y * 3) & 0xFF, (x * 5) & 0xFF, (y * 9) & 0xFF));
    rig.model.render_overlay_frame(base, exp);
    capture_overlay(rig, base, exp, 32, 16, true, true, "mode9 overlay");
}

static void test_mode9_layer1_generate() {
    Rig rig;
    rig.fill_pal();
    rig.pat(0, tile4(0));
    rig.pat(32, tile4(6));
    rig.map(0, 1);
    rig.map(1, 1 | (1u << 10));
    rig.bg(1, 0, 0, 0, 0, 2, 1, 2, 255);
    rig.wr(kRegGeomW, 16);
    rig.wr(kRegGeomH, 8);
    rig.wr(kRegBgEnable, kBgEn1);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode9 << kCtrlModeShift));
    capture_generate(rig, 16, 8, 0, "mode9 BG1-only generate");
}

static void test_sprites_generate() {
    Rig rig;
    rig.fill_pal();
    rig.pat(512, tile4(1));
    rig.pat(512 + 32, tile4(2));
    for (int s = 0; s < 4; ++s)
        rig.pat(512 + (4 + s) * 32, tile4(static_cast<uint8_t>(s + 3)));
    rig.wr(kRegSprPatBase, 512);
    // Sprite 5 behind, sprite 2 front over it, sprite 7 16x16 hflip.
    rig.oam(5, (0u << 24) | (2u << 12) | 4u,
            kSprAttrEnable | kSprAttrBehind | (2u << kSprAttrPalShift));
    rig.oam(2, (1u << 24) | (2u << 12) | 4u,
            kSprAttrEnable | (1u << kSprAttrPalShift));
    rig.oam(7, (4u << 24) | (0u << 12) | 12u,
            kSprAttrEnable | kSprAttrSize16 | kSprAttrHFlip | (3u << kSprAttrPalShift));
    rig.wr(kRegGeomW, 32);
    rig.wr(kRegGeomH, 16);
    rig.wr(kRegSpriteCtrl, 1);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    capture_generate(rig, 32, 16, 1, "sprites generate");
}


static void test_map_geometry_stride_wrap_generate() {
    Rig rig;
    rig.fill_pal();
    rig.pat(0, tile4(0));
    rig.pat(32, tile4(6));
    rig.pat(64, tile4(7));
    // map_w=2, map_h=2, stride=4, base=1; row0 entries 1,2; row1 entries 5,6.
    rig.map(1, 1);
    rig.map(2, 1);
    rig.map(5, 2 | (3u << 10));
    rig.map(6, 2 | (3u << 10));
    // Signed scroll wrap: -1 in X, 8 in Y.
    rig.bg(0, 1, 0, 0xFFFF, 8, 2, 2, 4, 255);
    rig.wr(kRegGeomW, 16);
    rig.wr(kRegGeomH, 16);
    rig.wr(kRegBgEnable, kBgEn0);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    capture_generate(rig, 16, 16, 0, "map geometry/stride/wrap generate");
}

static void test_overlay_bypass_and_transparent() {
    Rig rig;
    rig.fill_pal();
    rig.pat(0, tile4(9));   // tile 0 sentinel must be ignored
    rig.pat(32, tile4(2));
    rig.map(0, 1);
    rig.bg(0, 0, 0, 0, 0, 2, 1, 2, 255);
    rig.wr(kRegGeomW, 16);
    rig.wr(kRegGeomH, 8);
    rig.wr(kRegBgEnable, kBgEn0);
    rig.wr(kRegCtrl, kCtrlEnable | kCtrlOverlay | kCtrlBypass |
                      (kMode8 << kCtrlModeShift));
    Frame base(16, 8), exp;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 16; ++x)
            base.set(x, y, rgb((x * 11 + y * 5) & 0xFF, y * 13 & 0xFF, x * 7 & 0xFF));
    rig.model.render_overlay_frame(base, exp);
    capture_overlay(rig, base, exp, 16, 8, true, true, "overlay bypass");

    // Transparent overlay only: tile map entry 0 everywhere; output must pass base.
    Rig tr;
    tr.fill_pal();
    tr.bg(0, 0, 0, 0, 0, 2, 1, 2, 255);
    tr.wr(kRegGeomW, 16);
    tr.wr(kRegGeomH, 8);
    tr.wr(kRegBgEnable, kBgEn0);
    tr.wr(kRegCtrl, kCtrlEnable | kCtrlOverlay | (kMode8 << kCtrlModeShift));
    Frame texp;
    tr.model.render_overlay_frame(base, texp);
    capture_overlay(tr, base, texp, 16, 8, false, false, "overlay transparent tile");
}

static void test_palette_512_and_banks() {
    // 4bpp BG: bank[1:0]=3, map PAL=7, pixel=15 -> palette entry 511.
    Rig rig;
    rig.pat(32, tile4(15));
    rig.pal(511, 0x112233, 255);
    rig.map(0, 1u | (7u << 10));
    rig.bg(0, 0, 0, 0, 0, 1, 1, 1, 255u | (3u << 8));
    rig.wr(kRegGeomW, 8);
    rig.wr(kRegGeomH, 8);
    rig.wr(kRegBgEnable, kBgEn0);
    rig.wr(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    capture_generate(rig, 8, 8, 0, "palette512 4bpp BG bank");

    // 8bpp BG: bank[0]=1, pixel=200 -> palette entry 456.
    Rig g;
    g.pat(64, tile8(200));
    g.pal(456, 0x445566, 255);
    g.map(0, 1);
    g.bg(0, 0, 0, 0, 0, 1, 1, 1, 255u | (1u << 8));
    g.wr(kRegGeomW, 8);
    g.wr(kRegGeomH, 8);
    g.wr(kRegBgEnable, kBgEn0);
    g.wr(kRegCtrl, kCtrlEnable | (kMode11 << kCtrlModeShift));
    capture_generate(g, 8, 8, 0, "palette512 8bpp BG bank");

    // Sprite: global bank=1, attr PAL=2, pixel=1 -> palette entry 289.
    Rig s;
    s.pat(512, tile4(1));
    s.pal(289, 0x778899, 255);
    s.wr(kRegSprPatBase, 512);
    s.oam(0, 0, kSprAttrEnable | (2u << kSprAttrPalShift));
    s.wr(kRegGeomW, 8);
    s.wr(kRegGeomH, 8);
    s.wr(kRegSpriteCtrl, kSpriteCtrlMask);
    s.wr(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    capture_generate(s, 8, 8, 0, "palette512 global sprite bank");
}

static void test_sparse_1080p_overlay() {
    Rig rig;
    rig.fill_pal();
    rig.pat(4 * 32, tile4(2));
    rig.pat(5 * 32, tile4(3));
    rig.pat(6 * 32, tile4(4));
    rig.pat(7 * 32, tile4(5));
    // 120x68 16x16 map (8160 entries, fits 8192). Default entries are 0
    // (full transparent tile); populate two sparse active tiles.
    rig.map(10 * 120 + 10, 4 | (1u << 10));
    rig.map(60 * 120 + 100, 4 | (1u << 10) | kMapPrioBit);
    rig.bg(0, 0, 0, 0, 0, 120, 68, 120, 200);
    rig.wr(kRegGeomW, 1920);
    rig.wr(kRegGeomH, 1080);
    rig.wr(kRegBgEnable, kBgEn0);
    rig.wr(kRegCtrl, kCtrlEnable | kCtrlOverlay | (kMode10 << kCtrlModeShift));

    Frame base(1920, 1080), exp;
    for (int y = 0; y < 1080; ++y)
        for (int x = 0; x < 1920; ++x)
            base.set(x, y, rgb((x + y) & 0xFF, (x * 3) & 0xFF, (y * 5) & 0xFF));
    rig.model.render_overlay_frame(base, exp);
    int cycles = 0;
    capture_overlay(rig, base, exp, 1920, 1080, false, false,
                    "1080p sparse overlay", &cycles);
    // 1080p60 total line time is 2200 pixel clocks. The renderer has no
    // horizontal blanking in AXI-Stream mode, so input backpressure measures
    // the render line period; it must stay within the 2200-clock line budget.
    tileveil_check(cycles < 1080 * 2200 + 20000, "1080p sparse render line budget");
    std::printf("rtl_tileveil: 1080p sparse overlay cycles=%d\n", cycles);
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    test_smoke_regs();
    test_mode8_generate();
    test_mode10_tile16_generate();
    test_mode11_8bpp_tile16_generate();
    test_mode9_overlay();
    test_mode9_layer1_generate();
    test_sprites_generate();
    test_map_geometry_stride_wrap_generate();
    test_overlay_bypass_and_transparent();
    test_palette_512_and_banks();
    test_sparse_1080p_overlay();
    if (tileveil_tb_failures()) {
        std::fprintf(stderr, "rtl_tileveil: %d failure(s)\n", tileveil_tb_failures());
        return 1;
    }
    std::printf("rtl_tileveil: PASS\n");
    return 0;
}
