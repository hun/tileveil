// test_tileveil_model.cpp — unit tests for the TileVeil golden model.
#include "tileveil.hpp"
#include "tileveil_regmap.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace tileveil;
using namespace tileveil::regs;

static int failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { std::fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); ++failures; } \
} while (0)

static void wr_pal(TileVeil& p, int idx, uint32_t rgb, uint8_t a = 255) {
    p.write(kRegClutWr, static_cast<uint32_t>(idx));
    p.write(kRegClutData, (static_cast<uint32_t>(a) << 24) | (rgb & 0xFFFFFFu));
}

static void wr_pat(TileVeil& p, int base, const std::vector<uint8_t>& bytes) {
    p.write(kRegPatWr, static_cast<uint32_t>(base));
    for (uint8_t b : bytes) p.write(kRegPatData, b);
}

static void wr_map(TileVeil& p, int idx, uint16_t e) {
    p.write(kRegMapWr, static_cast<uint32_t>(idx));
    p.write(kRegMapData, e);
}

static void wr_bg(TileVeil& p, int layer, uint32_t map_base, uint32_t pat_base,
                  uint16_t scroll_x, uint16_t scroll_y,
                  uint16_t map_w, uint16_t map_h, uint16_t stride,
                  uint16_t alpha = 255) {
    uint32_t base = kRegBgBase + layer * kRegBgStride;
    p.write(base + kRegBgMapBase, map_base);
    p.write(base + kRegBgPatBase, pat_base);
    p.write(base + kRegBgScrollX, scroll_x);
    p.write(base + kRegBgScrollY, scroll_y);
    p.write(base + kRegBgMapW, map_w);
    p.write(base + kRegBgMapH, map_h);
    p.write(base + kRegBgStrideReg, stride);
    p.write(base + kRegBgAlpha, alpha);
}

static std::vector<uint8_t> tile4(const std::vector<std::vector<uint8_t>>& px) {
    std::vector<uint8_t> out(32, 0);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; x += 2) {
            uint8_t a = px[y][x] & 0xF;
            uint8_t b = px[y][x + 1] & 0xF;
            out[y * 4 + x / 2] = static_cast<uint8_t>((a << 4) | b);
        }
    }
    return out;
}

static std::vector<uint8_t> tile8(const std::vector<std::vector<uint8_t>>& px) {
    std::vector<uint8_t> out(64, 0);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            out[y * 8 + x] = px[y][x];
    return out;
}

static uint32_t palette_rgb(int idx) {
    uint32_t r = (idx * 37 + 11) & 0xFF;
    uint32_t g = (idx * 53 + 23) & 0xFF;
    uint32_t b = (idx * 71 + 41) & 0xFF;
    return rgb(r, g, b);
}

static void fill_palette(TileVeil& p) {
    for (int i = 0; i < 256; ++i) wr_pal(p, i, palette_rgb(i), 255);
}

static void test_mode8_basic_and_transparent_tile() {
    TileVeil p;
    fill_palette(p);
    wr_pat(p, 0, tile4(std::vector<std::vector<uint8_t>>(8, std::vector<uint8_t>(8, 9))));
    auto t1 = tile4({
        {1,2,3,4,5,6,7,0},
        {0,1,2,3,4,5,6,7},
        {7,6,5,4,3,2,1,0},
        {1,1,1,1,2,2,2,2},
        {3,3,3,3,4,4,4,4},
        {5,5,5,5,6,6,6,6},
        {7,7,7,7,8,8,8,8},
        {9,9,9,9,10,10,10,10}});
    wr_pat(p, 32, t1);
    wr_map(p, 0, 1);
    // index 1 intentionally left 0 => transparent tile sentinel.
    wr_bg(p, 0, 0, 0, 0, 0, 2, 1, 2, 255);
    p.write(kRegGeomW, 16);
    p.write(kRegGeomH, 8);
    p.write(kRegBgEnable, kBgEn0);
    p.write(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));

    Frame f;
    p.render_frame(f);
    // Tile 1 pixels must match palette 0 entries.
    CHECK(f.get(0, 0) == palette_rgb(1), "mode8 tile1 pixel 0");
    CHECK(f.get(1, 0) == palette_rgb(2), "mode8 tile1 pixel 1");
    CHECK(f.get(7, 0) == palette_rgb(0) , "mode8 transparent pixel inside tile uses backdrop (p=0)");
    CHECK(f.get(0, 1) == palette_rgb(0), "mode8 p=0 is backdrop");
    CHECK(f.get(1, 1) == palette_rgb(1), "mode8 row1 pixel");
    // Tile code 0 is transparent even though pattern tile 0 contains color 9.
    for (int y = 0; y < 8; ++y)
        for (int x = 8; x < 16; ++x)
            CHECK(f.get(x, y) == palette_rgb(0), "tile code 0 must be transparent/backdrop");
    CHECK(p.status() & kStatusActive, "status active after enable");
}

static void test_mode9_priority_and_layer_alpha() {
    TileVeil p;
    fill_palette(p);
    auto plain = [](uint8_t v) {
        return tile4(std::vector<std::vector<uint8_t>>(8, std::vector<uint8_t>(8, v)));
    };
    wr_pat(p, 0, plain(0));       // tile 0 unused sentinel
    wr_pat(p, 32, plain(1));      // tile 1 layer 0 (low prio)
    wr_pat(p, 64, plain(2));      // tile 2 layer 0 high prio
    wr_pat(p, 96, plain(3));      // tile 3 layer 1 low prio
    wr_pat(p, 128, plain(4));     // tile 4 layer 1 high prio
    // Each map entry uses different logical palette via tile/pal field.
    wr_map(p, 0, 1);                         // layer0 low
    wr_map(p, 1, 2 | (1u << 10) | kMapPrioBit);  // layer0 high
    wr_map(p, 2, 3 | (2u << 10));           // layer1 low
    wr_map(p, 3, 4 | (3u << 10) | kMapPrioBit);  // layer1 high
    wr_bg(p, 0, 0, 0, 0, 0, 4, 1, 4, 255);
    wr_bg(p, 1, 0, 0, 0, 0, 4, 1, 4, 255);
    p.write(kRegGeomW, 32);
    p.write(kRegGeomH, 8);
    p.write(kRegBgEnable, kBgEn0 | kBgEn1);
    p.write(kRegCtrl, kCtrlEnable | (kMode9 << kCtrlModeShift));
    Frame f;
    p.render_frame(f);
    CHECK(f.get(0, 0) == palette_rgb(0*16 + 1), "mode9 layer0 low wins when alone");
    CHECK(f.get(8, 0) == palette_rgb(1*16 + 2), "mode9 layer0 high");
    CHECK(f.get(16, 0) == palette_rgb(2*16 + 3), "mode9 layer1 low when layer0 transparent");
    CHECK(f.get(24, 0) == palette_rgb(3*16 + 4), "mode9 layer1 high");

    // Overlay: layer 0 alpha 128 at x 0; base black. Palette alpha 255.
    TileVeil q;
    fill_palette(q);
    wr_pat(q, 0, plain(0));
    wr_pat(q, 32, plain(1));
    wr_map(q, 0, 1);
    wr_bg(q, 0, 0, 0, 0, 0, 1, 1, 1, 128);
    q.write(kRegGeomW, 8);
    q.write(kRegGeomH, 8);
    q.write(kRegBgEnable, kBgEn0);
    q.write(kRegCtrl, kCtrlEnable | kCtrlOverlay | (kMode8 << kCtrlModeShift));
    Frame base(8, 8), out;
    for (auto& px : const_cast<std::vector<Pixel>&>(base.pixels())) px = 0;
    q.render_overlay_frame(base, out);
    uint32_t c = palette_rgb(1);
    uint32_t er = (((c >> 16) & 0xFFu) * 128u) >> 8;
    uint32_t eg = (((c >> 8) & 0xFFu) * 128u) >> 8;
    uint32_t eb = ((c & 0xFFu) * 128u) >> 8;
    CHECK(out.get(0, 0) == rgb(er, eg, eb), "overlay alpha 128 blend over black");

    // Palette alpha 64 with layer alpha 255 => effective 64.
    TileVeil r;
    wr_pal(r, 0, palette_rgb(0), 255);
    wr_pal(r, 1, palette_rgb(1), 64);
    wr_pat(r, 0, plain(0));
    wr_pat(r, 32, plain(1));
    wr_map(r, 0, 1);
    wr_bg(r, 0, 0, 0, 0, 0, 1, 1, 1, 255);
    r.write(kRegGeomW, 8);
    r.write(kRegGeomH, 8);
    r.write(kRegBgEnable, kBgEn0);
    r.write(kRegCtrl, kCtrlEnable | kCtrlOverlay | (kMode8 << kCtrlModeShift));
    Frame out2;
    r.render_overlay_frame(base, out2);
    uint32_t er2 = (((c >> 16) & 0xFFu) * 64u) >> 8;
    CHECK(((out2.get(0, 0) >> 16) & 0xFFu) == er2, "palette alpha bounds effective alpha");
}

static void test_mode10_tile16_and_flips_scroll() {
    TileVeil p;
    fill_palette(p);
    auto sub = [](uint8_t v) {
        return tile4(std::vector<std::vector<uint8_t>>(8, std::vector<uint8_t>(8, v)));
    };
    // 16x16 tile code 4 uses subtiles 4,5,6,7.
    wr_pat(p, 0, sub(1));
    wr_pat(p, 4 * 32, sub(2));
    wr_pat(p, 5 * 32, sub(3));
    wr_pat(p, 6 * 32, sub(4));
    wr_pat(p, 7 * 32, sub(5));
    wr_map(p, 0, 4);
    wr_bg(p, 0, 0, 0, 0, 0, 1, 1, 1, 255);
    p.write(kRegGeomW, 16);
    p.write(kRegGeomH, 16);
    p.write(kRegBgEnable, kBgEn0);
    p.write(kRegCtrl, kCtrlEnable | (kMode10 << kCtrlModeShift));
    Frame f;
    p.render_frame(f);
    CHECK(f.get(0, 0) == palette_rgb(2), "16x16 TL subtile -> tile 4");
    CHECK(f.get(8, 0) == palette_rgb(3), "16x16 TR subtile -> tile 5");
    CHECK(f.get(0, 8) == palette_rgb(4), "16x16 BL subtile -> tile 6");
    CHECK(f.get(8, 8) == palette_rgb(5), "16x16 BR subtile -> tile 7");

    // H/V flip on 16x16 and signed scroll wrap: scroll -1,-1 -> source (15,15)
    // is bottom-right of BR subtile; flipped H/V should map to TL.
    TileVeil q;
    fill_palette(q);
    wr_pat(q, 0, sub(1));
    wr_pat(q, 4 * 32, sub(2));
    wr_pat(q, 5 * 32, sub(3));
    wr_pat(q, 6 * 32, sub(4));
    wr_pat(q, 7 * 32, sub(5));
    wr_map(q, 0, 4 | kMapHFlipBit | kMapVFlipBit);
    wr_bg(q, 0, 0, 0, 0xFFFF, 0xFFFF, 1, 1, 1, 255);  // -1,-1 pixels
    q.write(kRegGeomW, 16);
    q.write(kRegGeomH, 16);
    q.write(kRegBgEnable, kBgEn0);
    q.write(kRegCtrl, kCtrlEnable | (kMode10 << kCtrlModeShift));
    Frame g;
    q.render_frame(g);
    // At screen (0,0), wrapped source is (15,15): with H/V flip it is TL subtile.
    CHECK(g.get(0, 0) == palette_rgb(2), "signed scroll wrap + H/V flip 16x16");

    // Stride with padding and map width wrap.
    TileVeil s;
    fill_palette(s);
    wr_pat(s, 0, sub(0));
    wr_pat(s, 32, sub(6));
    wr_pat(s, 64, sub(7));
    wr_map(s, 0, 1 | (1u << 10));  // map[0]
    wr_map(s, 2, 2 | (2u << 10));  // map[2] = row1 col0 with stride 2? use index
    // map_w=2, stride=4, base=1: row0 entries 1,2; row1 entries 5,6.
    wr_map(s, 1, 1);               // row0 col0 tile1
    wr_map(s, 2, 1);               // row0 col1 tile1
    wr_map(s, 5, 2 | (3u << 10));  // row1 col0 tile2
    wr_map(s, 6, 2 | (3u << 10));
    wr_bg(s, 0, 1, 0, 0, 0, 2, 2, 4, 255);
    s.write(kRegGeomW, 16);
    s.write(kRegGeomH, 16);
    s.write(kRegBgEnable, kBgEn0);
    s.write(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    Frame h;
    s.render_frame(h);
    CHECK(h.get(0, 0) == palette_rgb(0*16 + 6), "stride/base row0 col0");
    CHECK(h.get(8, 0) == palette_rgb(0*16 + 6), "stride/base row0 col1");
    CHECK(h.get(0, 8) == palette_rgb(3*16 + 7), "stride/base row1 col0");
}

static void test_mode11_8bpp_and_tile16() {
    TileVeil p;
    fill_palette(p);
    auto px8 = [](uint8_t base) {
        std::vector<std::vector<uint8_t>> rows(8, std::vector<uint8_t>(8));
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                rows[y][x] = static_cast<uint8_t>((base + y * 8 + x) & 0xFF);
        return tile8(rows);
    };
    wr_pat(p, 0, px8(10));     // tile 1 starts at byte 64
    wr_pat(p, 64, px8(100));   // tile 1
    wr_map(p, 0, 1);
    wr_bg(p, 0, 0, 0, 0, 0, 1, 1, 1, 255);
    p.write(kRegGeomW, 8);
    p.write(kRegGeomH, 8);
    p.write(kRegBgEnable, kBgEn0);
    p.write(kRegCtrl, kCtrlEnable | (kMode11 << kCtrlModeShift));
    Frame f;
    p.render_frame(f);
    CHECK(f.get(0, 0) == palette_rgb(100), "mode11 8bpp first pixel");
    CHECK(f.get(7, 7) == palette_rgb((100 + 63) & 0xFF), "mode11 8bpp last pixel");

    // Mode 11 tile16: tile 4 uses subtiles 4..7, each 64 bytes.
    TileVeil q;
    fill_palette(q);
    wr_pat(q, 0, px8(0));
    for (int s = 4; s < 8; ++s)
        wr_pat(q, s * 64, px8(static_cast<uint8_t>(s * 10)));
    wr_map(q, 0, 4);
    wr_bg(q, 0, 0, 0, 0, 0, 1, 1, 1, 255);
    q.write(kRegGeomW, 16);
    q.write(kRegGeomH, 16);
    q.write(kRegBgEnable, kBgEn0 | kBgTile16_0);
    q.write(kRegCtrl, kCtrlEnable | (kMode11 << kCtrlModeShift));
    Frame g;
    q.render_frame(g);
    CHECK(g.get(0, 0) == palette_rgb(40), "mode11 tile16 TL");
    CHECK(g.get(8, 0) == palette_rgb(50), "mode11 tile16 TR");
    CHECK(g.get(0, 8) == palette_rgb(60), "mode11 tile16 BL");
    CHECK(g.get(8, 8) == palette_rgb(70), "mode11 tile16 BR");
}

static void test_sprites() {
    TileVeil p;
    fill_palette(p);
    auto solid = [](uint8_t v) {
        return tile4(std::vector<std::vector<uint8_t>>(8, std::vector<uint8_t>(8, v)));
    };
    // Sprite pattern base at 512 bytes (aligned).
    wr_pat(p, 512, solid(1));          // tile 0 in sprite bank
    wr_pat(p, 512 + 32, solid(2));     // tile 1
    // Background backdrop only.
    p.write(kRegSprPatBase, 512);

    // Sprite 5: 8x8 at (4,2), tile 0, palette 2, behind
    p.write(kRegOamWr, 5);
    p.write(kRegOamData, (0u << 24) | (2u << 12) | 4u);
    p.write(kRegOamAttrWr, 5);
    p.write(kRegOamAttrData, kSprAttrEnable | kSprAttrBehind |
                              (2u << kSprAttrPalShift));
    // Sprite 2: 8x8 at (4,2), tile 1, palette 1, front; lower index wins.
    p.write(kRegOamWr, 2);
    p.write(kRegOamData, (1u << 24) | (2u << 12) | 4u);
    p.write(kRegOamAttrWr, 2);
    p.write(kRegOamAttrData, kSprAttrEnable | (1u << kSprAttrPalShift));
    // Sprite 7: 16x16 at (12, 0), tile 4, hflip, palette 3.
    p.write(kRegOamWr, 7);
    p.write(kRegOamData, (4u << 24) | (0u << 12) | 12u);
    p.write(kRegOamAttrWr, 7);
    p.write(kRegOamAttrData, kSprAttrEnable | kSprAttrSize16 | kSprAttrHFlip |
                              (3u << kSprAttrPalShift));
    // 16x16 tile 4 subtiles: TL=4, TR=5, BL=6, BR=7.
    for (int s = 0; s < 4; ++s)
        wr_pat(p, 512 + (4 + s) * 32, solid(static_cast<uint8_t>(3 + s + 1)));

    p.write(kRegGeomW, 32);
    p.write(kRegGeomH, 16);
    p.write(kRegSpriteCtrl, 1);
    p.write(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    Frame f;
    p.render_frame(f);
    // Front sprite 2 wins over behind sprite 5 at overlap.
    CHECK(f.get(4, 2) == palette_rgb(1 * 16 + 2), "sprite lower OAM index wins");
    // Backdrop outside sprites.
    CHECK(f.get(0, 0) == palette_rgb(0), "sprite backdrop");
    // 16x16 hflip palette 3: screen left half comes from original right
    // subtiles (tile 5 color 5), screen right half from tile 4 color 4.
    CHECK(f.get(12, 0) == palette_rgb(3 * 16 + 5), "16x16 sprite hflip palette");
    CHECK(f.get(20, 0) == palette_rgb(3 * 16 + 4), "16x16 sprite hflip right half");

    // BEHIND must not alias the palette bank LSB.
    p.write(kRegOamAttrWr, 2);
    p.write(kRegOamAttrData, 0);
    Frame fb;
    p.render_frame(fb);
    CHECK(fb.get(4, 2) == palette_rgb(2 * 16 + 1),
          "sprite BEHIND independent of palette LSB");

    // Overlay transition: sprite alpha 100 over base.
    TileVeil q;
    wr_pal(q, 0, 0x000000, 255);
    wr_pal(q, 16 + 2, 0xFF0000, 100);
    wr_pat(q, 512, solid(2));
    q.write(kRegSprPatBase, 512);
    q.write(kRegOamWr, 0);
    q.write(kRegOamData, (0u << 24) | (0u << 12) | 0u);
    q.write(kRegOamAttrWr, 0);
    q.write(kRegOamAttrData, kSprAttrEnable | (1u << kSprAttrPalShift));
    q.write(kRegGeomW, 8);
    q.write(kRegGeomH, 8);
    q.write(kRegSpriteCtrl, 1);
    q.write(kRegCtrl, kCtrlEnable | kCtrlOverlay |
                      (kMode8 << kCtrlModeShift));
    Frame base(8, 8), out;
    for (auto& px : const_cast<std::vector<Pixel>&>(base.pixels())) px = 0x0000FF;
    q.render_overlay_frame(base, out);
    uint8_t r = static_cast<uint8_t>((0xFF * 100) >> 8);
    uint8_t b = static_cast<uint8_t>((0xFF * (256 - 100)) >> 8);
    CHECK(out.get(2, 2) == rgb(r, 0, b), "sprite overlay alpha blend");
}

static void test_overlay_transparent_bypass_and_sparse_hd() {
    TileVeil p;
    fill_palette(p);
    // 16x16 mode10 full 1080p map, mostly tile code 0.
    auto solid = [](uint8_t v) {
        return tile4(std::vector<std::vector<uint8_t>>(8, std::vector<uint8_t>(8, v)));
    };
    wr_pat(p, 0, solid(1));
    wr_pat(p, 4 * 32, solid(2));   // 16x16 tile code 4 -> palette pixel 2
    // Active tile at map row 10 (y=160..175), col 20 (x=320..335).
    int map_idx = 10 * 120 + 20;
    wr_map(p, map_idx, 4 | (1u << 10));
    wr_bg(p, 0, 0, 0, 0, 0, 120, 68, 120, 200);  // alpha 200
    p.write(kRegGeomW, 1920);
    p.write(kRegGeomH, 1080);
    p.write(kRegBgEnable, kBgEn0);
    p.write(kRegCtrl, kCtrlEnable | kCtrlOverlay | (kMode10 << kCtrlModeShift));

    Frame base(1920, 1080), out;
    // Fill base with a deterministic pattern in a limited buffer? Full 2M fill.
    for (int y = 0; y < 1080; ++y)
        for (int x = 0; x < 1920; ++x)
            base.set(x, y, rgb((x + y) & 0xFF, (x * 3) & 0xFF, (y * 5) & 0xFF));

    p.render_overlay_frame(base, out);
    CHECK(out.width() == 1920 && out.height() == 1080, "1080p overlay dimensions");
    // Transparent majority: pass base exactly.
    CHECK(out.get(0, 0) == base.get(0, 0), "sparse overlay transparent pixel pass-through");
    CHECK(out.get(319, 160) == base.get(319, 160), "pixel left of active tile");
    // Active tile pixel at (320,160) uses palette idx 1*16+2, alpha min(200,255)=200.
    uint32_t c = palette_rgb(1 * 16 + 2);
    uint32_t bp = base.get(320, 160);
    uint32_t er = (pr(c) * 200 + pr(bp) * 56) >> 8;
    uint32_t eg = (pg(c) * 200 + pg(bp) * 56) >> 8;
    uint32_t eb = (pb(c) * 200 + pb(bp) * 56) >> 8;
    CHECK(out.get(320, 160) == rgb(er, eg, eb), "1080p sparse active tile blend");

    // Bypass must return base unchanged even with active tiles.
    TileVeil b;
    fill_palette(b);
    wr_pat(b, 0, solid(1));
    wr_map(b, 0, 1);
    wr_bg(b, 0, 0, 0, 0, 0, 1, 1, 1, 255);
    b.write(kRegGeomW, 16);
    b.write(kRegGeomH, 8);
    b.write(kRegBgEnable, kBgEn0);
    b.write(kRegCtrl, kCtrlEnable | kCtrlOverlay | kCtrlBypass | (kMode8 << kCtrlModeShift));
    Frame base2(16, 8);
    for (int i = 0; i < 16 * 8; ++i) base2.set(i % 16, i / 16, rgb(i & 0xFF, 0, 0));
    Frame out2;
    b.render_overlay_frame(base2, out2);
    bool same = true;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 16; ++x)
            if (out2.get(x, y) != base2.get(x, y)) same = false;
    CHECK(same, "overlay bypass passes base unchanged");
}

static void test_register_aperture_bounds() {
    TileVeil p;
    CHECK(p.read(kRegId) == kId, "ID read");
    p.write(kRegCtrl, 0xFFFFFFFFu);
    CHECK(p.read(kRegCtrl) == kCtrlMask, "CTRL field mask");
    p.write(kRegBgEnable, 0xFFFFFFFFu);
    CHECK(p.read(kRegBgEnable) == kBgEnableMask, "BG_ENABLE mask");
    p.write(kRegSpriteCtrl, 0xFFFFFFFFu);
    CHECK(p.read(kRegSpriteCtrl) == kSpriteCtrlMask, "SPRITE_CTRL mask");
    p.write(kRegCtrl, 0);  // disable before configuring the scene
    // Aperture auto-increment: write two palette entries at 10,11.
    p.write(kRegClutWr, 10);
    p.write(kRegClutData, 0xFF112233u);
    p.write(kRegClutData, 0xFF445566u);
    // Verify via a 1x1 scene using palette 10 and tile 1.
    fill_palette(p);
    p.write(kRegClutWr, 10);
    p.write(kRegClutData, 0xFF112233u);
    p.write(kRegClutData, 0xFF445566u);
    std::vector<uint8_t> t(32, 0);
    t[0] = 0xAB;  // row0 pixel0 = 0xA (10), pixel1 = 0xB (11)
    wr_pat(p, 0, std::vector<uint8_t>(32, 0));  // tile 0 sentinel/unused
    wr_pat(p, 32, t);                            // tile 1
    wr_map(p, 0, 1);
    wr_bg(p, 0, 0, 0, 0, 0, 1, 1, 1, 255);
    p.write(kRegGeomW, 2);
    p.write(kRegGeomH, 1);
    p.write(kRegBgEnable, kBgEn0);
    p.write(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    Frame f;
    p.render_frame(f);
    CHECK(f.get(0, 0) == rgb(0x11, 0x22, 0x33), "palette aperture entry 10");
    CHECK(f.get(1, 0) == rgb(0x44, 0x55, 0x66), "palette aperture entry 11");
}

static void test_palette_512_and_banks() {
    // 4bpp BG: bank[1:0] = 3, map PAL = 7, pixel = 15 -> palette index 511.
    TileVeil p;
    wr_pat(p, 32, tile4(std::vector<std::vector<uint8_t>>(8,
                          std::vector<uint8_t>(8, 15))));
    wr_pal(p, 511, 0x112233, 255);
    wr_map(p, 0, 1u | (7u << kMapPalShift));
    wr_bg(p, 0, 0, 0, 0, 0, 1, 1, 1,
          255u | (3u << kBgAlphaBankShift));
    CHECK(p.read(kRegBgBase + kRegBgAlpha) ==
              (255u | (3u << kBgAlphaBankShift)),
          "BG_ALPHA alpha+bank readback");
    p.write(kRegGeomW, 8);
    p.write(kRegGeomH, 8);
    p.write(kRegBgEnable, kBgEn0);
    p.write(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    Frame f;
    p.render_frame(f);
    CHECK(p.read(kRegBgBase + kRegBgAlpha) ==
              (255u | (3u << kBgAlphaBankShift)),
          "BG_ALPHA bank persists instead of aliasing alpha");
    CHECK(f.get(0, 0) == rgb(0x11, 0x22, 0x33),
          "4bpp BG bank addresses palette entry 511");

    // 8bpp BG: bank[0] = 1, pixel = 200 -> palette index 456.
    TileVeil g;
    wr_pat(g, 64, tile8(std::vector<std::vector<uint8_t>>(8,
                         std::vector<uint8_t>(8, 200))));
    wr_pal(g, 456, 0x445566, 255);
    wr_map(g, 0, 1);
    wr_bg(g, 0, 0, 0, 0, 0, 1, 1, 1, 255u | (1u << kBgAlphaBankShift));
    g.write(kRegGeomW, 8);
    g.write(kRegGeomH, 8);
    g.write(kRegBgEnable, kBgEn0);
    g.write(kRegCtrl, kCtrlEnable | (kMode11 << kCtrlModeShift));
    Frame fg;
    g.render_frame(fg);
    CHECK(fg.get(0, 0) == rgb(0x44, 0x55, 0x66),
          "8bpp BG bank addresses palette entry 456");

    // Sprite: global bank = 1, attr PAL = 2, pixel = 1 -> index 289.
    TileVeil s;
    wr_pat(s, 512, tile4(std::vector<std::vector<uint8_t>>(8,
                          std::vector<uint8_t>(8, 1))));
    wr_pal(s, 289, 0x778899, 255);
    s.write(kRegSprPatBase, 512);
    s.write(kRegOamWr, 0);
    s.write(kRegOamData, 0);
    s.write(kRegOamAttrWr, 0);
    s.write(kRegOamAttrData, kSprAttrEnable | (2u << kSprAttrPalShift));
    s.write(kRegGeomW, 8);
    s.write(kRegGeomH, 8);
    s.write(kRegSpriteCtrl, kSpriteCtrlEnable | kSpriteCtrlPalBank);
    s.write(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));
    Frame fs;
    s.render_frame(fs);
    CHECK(fs.get(0, 0) == rgb(0x77, 0x88, 0x99),
          "global sprite bank addresses palette entry 289");
}

int main() {
    test_mode8_basic_and_transparent_tile();
    test_mode9_priority_and_layer_alpha();
    test_mode10_tile16_and_flips_scroll();
    test_mode11_8bpp_and_tile16();
    test_sprites();
    test_overlay_transparent_bypass_and_sparse_hd();
    test_register_aperture_bounds();
    test_palette_512_and_banks();
    if (failures) {
        std::fprintf(stderr, "test_tileveil_model: %d failure(s)\n", failures);
        return 1;
    }
    std::printf("test_tileveil_model: PASS\n");
    return 0;
}
