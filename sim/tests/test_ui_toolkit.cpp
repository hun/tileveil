// test_ui_toolkit — unit tests for the tile-native UI toolkit and its TileVeil
// model backend adapter.

#include "frame.hpp"
#include "tileveil_regmap.hpp"
#include "tileveil_ui_backend.hpp"
#include "tileveil.hpp"
#include "ui_toolkit.h"
#include "ui_toolkit.hpp"

#include <cstdio>
#include <vector>

using namespace tileveil;

static int g_fail = 0;

static void check(bool cond, const char* what) {
    if (!cond) {
        std::printf("  FAIL %s\n", what);
        ++g_fail;
    }
}

struct MockBackend {
    std::vector<uint32_t> offsets;
    std::vector<uint32_t> values;
};

static void mock_write(void* ctx, uint32_t off, uint32_t val) {
    MockBackend* m = static_cast<MockBackend*>(ctx);
    m->offsets.push_back(off);
    m->values.push_back(val);
}

static ui_backend_t mock_backend(MockBackend& m) {
    ui_backend_t b;
    b.ctx = &m;
    b.write = &mock_write;
    b.commit = nullptr;
    return b;
}

static uint8_t blank_pixel(int, int, void*) {
    return 0;
}

static uint8_t checker_pixel(int x, int y, void*) {
    return static_cast<uint8_t>(((x ^ y) & 1) ? 1 : 2);
}

static bool region_has(const Frame& f, int x0, int y0, int x1, int y1,
                       Pixel c) {
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (f.get(x, y) == c) return true;
    return false;
}

int main() {
    // --- config defaults / profile geometry ------------------------------
    {
        ui_config_t cfg;
        ui_config_init(&cfg, UI_MODE_2X4BPP, 320, 240);
        check(cfg.map_w[0] == 40 && cfg.map_h[0] == 30, "cfg mode9 layer0 dims");
        check(cfg.map_base[0] == 1200 && cfg.map_base[1] == 0,
              "cfg mode9 layer map bases");
        check(cfg.stride[0] == 40 && cfg.stride[1] == 40,
              "cfg mode9 strides");
        check(cfg.sprite_pattern_bytes == 2048, "cfg mode9 sprite reserve");
        check(cfg.clear_map == 1, "cfg mode9 clears map on init");

        ui_config_init(&cfg, UI_MODE_1X8BPP, 320, 240);
        check(cfg.map_w[0] == 40 && cfg.map_h[0] == 30, "cfg mode11 dims");
        check(cfg.sprite_pattern_bytes == 192, "cfg mode11 sprite reserve");

        ui_config_init(&cfg, UI_MODE_OVERLAY16, 1920, 1080);
        check(cfg.map_w[0] == 120 && cfg.map_h[0] == 68,
              "cfg 1080p overlay dims");
        check(cfg.map_w[0] * cfg.map_h[0] == 8160,
              "cfg 1080p overlay map entries");
        check(cfg.stride[0] == 120, "cfg 1080p overlay stride");
        check(cfg.sprite_pattern_bytes == 256, "cfg overlay sprite reserve");
        check(cfg.clear_map == 1, "cfg overlay clears transparent map");
    }

    // --- tile allocator bounds and overflow ------------------------------
    {
        ui_config_t cfg;
        ui_config_init(&cfg, UI_MODE_2X4BPP, 64, 48);
        ui_t ui;
        MockBackend mock;
        check(ui_init(&ui, UI_MODE_2X4BPP, &cfg, mock_backend(mock)) == UI_OK,
              "allocator test init");
        int n = 0;
        for (;;) {
            const int t = ui_tile_alloc(&ui, 8, 8);
            if (t == 0) break;
            check(t == n + 1, "mode9 sequential tile code");
            ++n;
        }
        check(n == 191, "mode9 4bpp BG tile capacity");
        check(ui_last_error(&ui) == UI_ERR_TILE_FULL,
              "mode9 tile overflow error");

        int sprites = 0;
        for (;;) {
            const int code = ui_sprite_tile_create(&ui, 16, 16,
                                                   blank_pixel, nullptr);
            if (code < 0) break;
            check(code == sprites * 4, "sprite 16x16 alignment");
            ++sprites;
        }
        check(sprites == 16, "mode9 sprite slack capacity");
        check(ui_last_error(&ui) == UI_ERR_SPRITE_FULL,
              "mode9 sprite overflow error");
    }

    // --- map/palette writes through a mock backend -----------------------
    {
        ui_config_t cfg;
        ui_config_init(&cfg, UI_MODE_2X4BPP, 64, 48);
        ui_t ui;
        MockBackend mock;
        check(ui_init(&ui, UI_MODE_2X4BPP, &cfg, mock_backend(mock)) == UI_OK,
              "mock map init");
        mock.offsets.clear();
        mock.values.clear();
        check(ui_map_put(&ui, 1, 2, 3, 7, 5, UI_TILE_HFLIP) == UI_OK,
              "map put");
        check(mock.offsets.size() == 2 &&
                  mock.offsets[0] == regs::kRegMapWr &&
                  mock.values[0] == 26u &&
                  mock.offsets[1] == regs::kRegMapData,
              "map put aperture address");
        const uint32_t want_entry = 7u | (5u << 10) | UI_TILE_HFLIP;
        check(mock.values[1] == want_entry, "map put entry encoding");
        check(ui_map_put(&ui, 1, 99, 99, 1, 1, 0) == UI_ERR_ARG,
              "map put bounds error");

        mock.offsets.clear();
        mock.values.clear();
        ui_palette_set(&ui, 17, ui_rgb(0x12, 0x34, 0x56));
        check(mock.offsets.size() == 2 &&
                  mock.offsets[0] == regs::kRegClutWr &&
                  mock.values[0] == 17u &&
                  mock.offsets[1] == regs::kRegClutData &&
                  mock.values[1] == 0xFF123456u,
              "palette set writes packed color");

        mock.offsets.clear();
        mock.values.clear();
        ui_palette_set(&ui, 511, ui_rgb(0xAB, 0xCD, 0xEF));
        check(mock.offsets.size() == 2 && mock.values[0] == 511u &&
                  mock.values[1] == 0xFFABCDEFu,
              "palette set upper entry 511");
        mock.offsets.clear();
        mock.values.clear();
        const ui_color_t color = ui_rgb(0x01, 0x02, 0x03);
        ui_palette_set_bank(&ui, 31, &color, 1);
        check(mock.offsets.size() == 2 && mock.values[0] == 496u,
              "palette bank 31 maps to entry 496");

        mock.offsets.clear();
        mock.values.clear();
        check(ui_bg_palette_bank(&ui, 1, 3) == UI_OK &&
                  mock.offsets.size() == 1 &&
                  mock.offsets[0] == regs::kRegBg1Base + regs::kRegBgAlpha &&
                  mock.values[0] == (255u | (3u << 8)),
              "BG palette bank writes alpha+bank bits");
        check(ui_bg_palette_bank(&ui, 0, 4) == UI_ERR_ARG &&
                  mock.offsets.size() == 1,
              "BG palette bank range check");
        mock.offsets.clear();
        mock.values.clear();
        check(ui_sprite_palette_bank(&ui, 1) == UI_OK &&
                  mock.offsets.size() == 1 &&
                  mock.offsets[0] == regs::kRegSpriteCtrl &&
                  mock.values[0] == 3u,
              "sprite palette bank writes SPRITE_CTRL bit1");
    }

    // --- 4bpp kit + widgets rendered through TileVeil ---------------------
    {
        TileVeil p;
        ui_config_t cfg;
        ui_config_init(&cfg, UI_MODE_2X4BPP, 320, 240);
        ui_t ui;
        check(ui_init(&ui, UI_MODE_2X4BPP, &cfg,
                      ui_tileveil_model_backend(p)) == UI_OK,
              "mode9 render init");
        ui_kit_t kit;
        check(ui_kit_init(&ui, &kit, nullptr) == UI_OK, "mode9 kit init");
        const int chrome = 1, content = 0;
        ui_fill(&ui, chrome, 0, 0, 39, 29, kit.bg, 1);
        ui_panel(&ui, chrome, 1, 1, 12, 6, &kit, 1);
        ui_text(&ui, content, 2, 2, "HELLO", &kit,
                ui_text_style(3, UI_ALIGN_LEFT, 0));
        ui_bar(&ui, content, 2, 4, 8, 45, &kit, 1);
        ui_sprite_set(&ui, 0, 24, 40, kit.spr_cursor, 8, 0);
        ui_enable_generate(&ui);
        Frame f;
        p.render_frame(f);
        check(f.width() == 320 && f.height() == 240, "mode9 render size");
        check(f.get(80, 100) == rgb(14, 22, 34), "mode9 background color");
        check(f.get(8, 8) == rgb(47, 79, 107), "mode9 panel border color");
        check(region_has(f, 16, 16, 64, 24, rgb(63, 208, 232)),
              "mode9 text pixels");
        check(region_has(f, 16, 32, 80, 39, rgb(63, 208, 232)),
              "mode9 bar fill pixels");
        check(region_has(f, 24, 40, 31, 47, rgb(140, 243, 255)),
              "mode9 cursor sprite pixels");
    }

    // --- 8bpp kit, accent glyphs, and dynamic tile generation ------------
    {
        TileVeil p;
        ui_config_t cfg;
        ui_config_init(&cfg, UI_MODE_1X8BPP, 320, 240);
        ui_t ui;
        check(ui_init(&ui, UI_MODE_1X8BPP, &cfg,
                      ui_tileveil_model_backend(p)) == UI_OK,
              "mode11 render init");
        ui_kit_t kit;
        check(ui_kit_init(&ui, &kit, nullptr) == UI_OK, "mode11 kit init");
        check(kit.glyph_base > 0 && kit.glyph_accent_base > 0,
              "mode11 normal/accent glyphs");
        ui_fill(&ui, 0, 0, 0, 39, 29, kit.bg, 1);
        ui_panel(&ui, 0, 1, 1, 12, 6, &kit, 1);
        ui_text(&ui, 0, 2, 2, "MEASURE", &kit,
                ui_text_style(1, UI_ALIGN_LEFT, 1));
        ui_bar(&ui, 0, 2, 4, 8, 40, &kit, 1);
        const int dyn = ui_tile_create(&ui, 8, 8, checker_pixel, nullptr);
        check(dyn > 0, "mode11 dynamic tile allocation");
        ui_map_put(&ui, 0, 10, 10, dyn, 1, 0);
        ui_enable_generate(&ui);
        Frame f;
        p.render_frame(f);
        check(f.width() == 320 && f.height() == 240, "mode11 render size");
        check(region_has(f, 16, 16, 120, 24, rgb(63, 208, 232)),
              "mode11 accent text pixels");
        check(f.get(80, 80) == rgb(22, 41, 59),
              "mode11 dynamic tile pixel 0");
        check(f.get(81, 80) == rgb(14, 22, 34),
              "mode11 dynamic tile pixel 1");
    }

    // --- 16x16 sparse overlay / transparent pass-through -----------------
    {
        TileVeil p;
        ui_config_t cfg;
        ui_config_init(&cfg, UI_MODE_OVERLAY16, 640, 480);
        ui_t ui;
        check(ui_init(&ui, UI_MODE_OVERLAY16, &cfg,
                      ui_tileveil_model_backend(p)) == UI_OK,
              "overlay init");
        ui_kit_t kit;
        check(ui_kit_init(&ui, &kit, nullptr) == UI_OK, "overlay kit init");
        ui_panel(&ui, 0, 1, 1, 8, 5, &kit, 1);
        ui_text(&ui, 0, 2, 2, "OVERLAY", &kit,
                ui_text_style(3, UI_ALIGN_LEFT, 0));
        ui_enable_overlay(&ui);

        Frame base;
        base.resize(640, 480);
        for (int y = 1; y < 480; ++y)
            for (int x = 1; x < 640; ++x) base.set(x, y, rgb(1, 2, 3));
        Frame out;
        p.render_overlay_frame(base, out);
        check(out.width() == 640 && out.height() == 480, "overlay size");
        check(out.get(320, 240) == rgb(1, 2, 3),
              "overlay transparent pass-through");
        check(out.get(32, 32) != base.get(32, 32),
              "overlay panel blends over base");
    }

    // --- C++ wrapper + generic tile (lambda) + kit/widget calls ----------
    {
        TileVeil p;
        ui::Context ctx;
        ui_backend_t backend = ui_tileveil_model_backend(p);
        check(ctx.init(UI_MODE_2X4BPP, 160, 120, backend) == UI_OK,
              "C++ wrapper init");
        check(ctx.init_kit() == UI_OK, "C++ wrapper kit init");
        const int t = ctx.tile_create(8, 8, [](int x, int y) -> uint8_t {
            return ((x + y) & 1) ? 1 : 2;
        });
        check(t > 0, "C++ wrapper lambda tile create");
        check(ui_map_put(&ctx.core(), 1, 0, 0, t, 1, 0) == UI_OK,
              "C++ wrapper core map access");
        ctx.fill(1, 1, 1, 19, 14, ctx.kit().bg, 1);
        ctx.panel(1, 2, 2, 8, 6, 1);
        ctx.bar(0, 3, 8, 6, 25, 1);
        ctx.text(0, 3, 4, "TOOLKIT", ui::left(3));
        ctx.sprite(0, 8, 84, ctx.kit().spr_cursor, 8, 0);
        check(ctx.enable_generate() == UI_OK, "C++ wrapper enable");
        Frame f;
        p.render_frame(f);
        check(f.width() == 160 && f.height() == 120, "C++ wrapper render size");
        check(f.get(16, 16) == rgb(47, 79, 107),
              "C++ wrapper panel render");
    }

    if (g_fail != 0) {
        std::printf("%d UI toolkit check(s) FAILED\n", g_fail);
        return 1;
    }
    std::printf("test_ui_toolkit: PASS\n");
    return 0;
}

