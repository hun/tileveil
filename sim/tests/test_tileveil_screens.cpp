// test_tileveil_screens — renders the four TileVeil showcase panels, verifies key
// pixels/alpha behaviour, and dumps PPMs for visual inspection.

#include "frame.hpp"
#include "tileveil_screens.hpp"

#include <cstdio>
#include <string>

using namespace tileveil;
using namespace tileveil::demo;

static int g_fail = 0;

static void check(bool cond, const char* what) {
    if (!cond) {
        std::printf("  FAIL %s\n", what);
        ++g_fail;
    }
}

static void check_px(const Frame& f, int x, int y, Pixel want, const char* what) {
    const Pixel got = f.get(x, y);
    if (got != want) {
        std::printf("  FAIL %-34s @(%3d,%3d): got %06X want %06X\n",
                    what, x, y, got, want);
        ++g_fail;
    }
}

static Pixel blend_px(Pixel ov, Pixel bp, uint32_t a) {
    if (a == 0) return bp;
    if (a == 255) return ov;
    auto ch = [&](uint32_t o, uint32_t b) -> uint32_t {
        return (o * a + b * (256u - a)) >> 8;
    };
    return rgb(ch(pr(ov), pr(bp)), ch(pg(ov), pg(bp)), ch(pb(ov), pb(bp)));
}

static bool region_has(const Frame& f, int x0, int y0, int x1, int y1, Pixel c) {
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (f.get(x, y) == c) return true;
    return false;
}

static int frame_diff(const Frame& a, const Frame& b) {
    if (a.width() != b.width() || a.height() != b.height()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.get(x, y) != b.get(x, y)) ++n;
    return n;
}

int main(int argc, char** argv) {
    const std::string out = (argc > 1) ? argv[1] : ".";

    // --- Screen 1: main menu (mode 9, 320x240) ---------------------------
    {
        Frame f;
        render_tileveil_screen(TileVeilScreen::Menu, f);
        f.write_ppm(out + "/menu.ppm");
        check(f.width() == kScreenW && f.height() == kScreenH, "menu: size");
        check_px(f, 4, 4, kColPanel, "menu: header fill");
        check_px(f, 100, 15, kColBorder, "menu: header rule");
        check_px(f, 188, 52, kColSelectBright, "menu: selected row fill");
        check_px(f, 19, 49, kColAccentBright, "menu: cursor sprite");
        check_px(f, 26, 48, kColWhite, "menu: selected glyph");
        check_px(f, 202, 10, kColGreen, "menu: status LED");
        check_px(f, 220, 83, kColAccent, "menu: bar fill");
        check_px(f, 300, 83, kColTrack, "menu: bar track");
        check(region_has(f, 200, 24, 311, 207, kColText),
              "menu: status text visible");
        check_px(f, 220, 142, rgb(224, 252, 255),
                 "menu: base palette swatch ramp");
        check_px(f, 232, 136, kColSelectBg,
                 "menu: base selected-bank swatch");
    }

    // --- Screen 2: 8bpp measurement panel (mode 11) ----------------------
    {
        Frame f;
        render_tileveil_screen(TileVeilScreen::Measure, f);
        f.write_ppm(out + "/measure.ppm");
        check(f.width() == kScreenW && f.height() == kScreenH, "measure: size");
        check_px(f, 4, 100, kColBg, "measure: screen bg");
        check_px(f, 84, 24, kColBorder, "measure: panel border");
        check(region_has(f, 0, 0, kScreenW - 1, kScreenH - 1, kColAccent),
              "measure: accent title visible");
        check(region_has(f, 0, 0, kScreenW - 1, kScreenH - 1, kColText),
              "measure: text visible");
        // Graph area: background grid, glow and trace must all be present.
        check(region_has(f, 160, 40, 303, 191, rgb(8, 15, 24)),
              "measure: graph background");
        check(region_has(f, 160, 40, 303, 191, rgb(24, 96, 112)),
              "measure: graph glow");
        check(region_has(f, 160, 40, 303, 191, kColAccentBright),
              "measure: graph trace");
        check(region_has(f, 150, 60, 320, 220, kColAmber),
              "measure: trigger sprite");
        check(region_has(f, 16, 176, 135, 183, kColGreen),
              "measure: level bar fill");
    }

    // --- Screen 3: sprite showcase (mode 9) ------------------------------
    {
        Frame f;
        render_tileveil_screen(TileVeilScreen::Sprites, f);
        f.write_ppm(out + "/sprites.ppm");
        check(f.width() == kScreenW && f.height() == kScreenH, "sprites: size");
        // 16x16 icon sprites with four palettes and flips.
        check_px(f, 130, 54, kColAccentBright, "sprites: icon normal");
        check_px(f, 186, 54, kColGreen, "sprites: icon hflip");
        check_px(f, 130, 114, kColAmber, "sprites: icon vflip");
        check_px(f, 186, 114, kColViolet, "sprites: icon hvflip");
        check(region_has(f, 112, 32, 303, 199, kColWhite),
              "sprites: icon eye detail");
        // 8x8 sprite row.
        check(region_has(f, 128, 160, 235, 199, kColAccentBright),
              "sprites: 8x8 sprite 0");
        check(region_has(f, 128, 160, 235, 199, kColGreen),
              "sprites: 8x8 sprite 1");
        check(region_has(f, 0, 0, 103, 207, kColText),
              "sprites: info text visible");
    }

    // --- Upper palette banks selected through BG/sprite bank bits -------
    {
        TileVeilState st;
        st.hi_pal = true;
        Frame menu;
        render_tileveil_screen(TileVeilScreen::Menu, menu, st);
        check_px(menu, 188, 52, rgb(118, 72, 168),
                 "hi-pal menu: selected row uses BG bank bits");
        check_px(menu, 19, 49, rgb(192, 132, 252),
                 "hi-pal menu: cursor uses global sprite bank");
        check_px(menu, 220, 142, rgb(255, 244, 224),
                 "hi-pal menu: thermal palette swatch end");
        check_px(menu, 232, 136, rgb(82, 46, 124),
                 "hi-pal menu: upper selected-bank swatch");

        st.screen = TileVeilScreen::Measure;
        Frame measure;
        render_tileveil_screen(TileVeilScreen::Measure, measure, st);
        check_px(measure, 4, 100, rgb(24, 16, 32),
                 "hi-pal measure: ember background");
        check_px(measure, 84, 24, rgb(108, 78, 120),
                 "hi-pal measure: ember panel border");
        check(region_has(measure, 160, 40, 303, 191, rgb(20, 24, 110)),
              "hi-pal measure: heat ramp waveform");
        check(region_has(measure, 160, 40, 303, 191, rgb(8, 52, 80)),
              "hi-pal measure: aurora glow ramp");
        check_px(measure, 216, 184, rgb(255, 64, 64),
                 "hi-pal measure: upper spectrum start");
        check_px(measure, 239, 191, rgb(255, 84, 208),
                 "hi-pal measure: upper spectrum end");
        check(region_has(measure, 150, 60, 320, 220, rgb(192, 132, 252)),
              "hi-pal measure: upper marker palette");

        st.screen = TileVeilScreen::Sprites;
        Frame sprites;
        render_tileveil_screen(TileVeilScreen::Sprites, sprites, st);
        check_px(sprites, 130, 54, rgb(192, 132, 252),
                 "hi-pal sprites: amethyst upper icon bank");
        check_px(sprites, 186, 54, rgb(251, 146, 60),
                 "hi-pal sprites: ember upper icon bank");
        check_px(sprites, 130, 114, rgb(96, 165, 250),
                 "hi-pal sprites: azure upper icon bank");
        check_px(sprites, 186, 114, rgb(250, 204, 21),
                 "hi-pal sprites: gold upper icon bank");
        check_px(sprites, 26, 184, rgb(192, 132, 252),
                 "hi-pal sprites: upper sprite swatch bank 24");
        check_px(sprites, 86, 192, rgb(217, 70, 239),
                 "hi-pal sprites: upper sprite swatch bank 31");

        st.screen = TileVeilScreen::Overlay;
        Frame base;
        tileveil_make_overlay_base(base);
        Frame overlay;
        render_tileveil_screen(TileVeilScreen::Overlay, overlay, st);
        const Pixel panel_want =
            blend_px(rgb(56, 38, 26), base.get(328, 72), 170);
        check_px(overlay, 328, 72, panel_want,
                 "hi-pal overlay: ember glass panel blend");
        check(region_has(overlay, 16, 16, 367, 95, rgb(255, 212, 128)),
              "hi-pal overlay: ember title text");
        check(region_has(overlay, 432, 128, 575, 143, rgb(132, 235, 180)),
              "hi-pal overlay: success text role");
        const Pixel sel_want = blend_px(rgb(82, 46, 124), base.get(232, 376), 200);
        check_px(overlay, 232, 376, sel_want,
                 "hi-pal overlay: selected row upper bank blend");
        const Pixel cross_want =
            blend_px(kColWhite, base.get(519, 249), 235);
        check_px(overlay, 519, 249, cross_want,
                 "hi-pal overlay: marker upper bank blend");
        check(region_has(overlay, 32, 368, 47, 383, rgb(192, 132, 252)),
              "hi-pal overlay: cursor upper sprite palette");
    }

    // Reusing one model across screens must latch each screen's active config.
    {
        TileVeil shared;
        TileVeilState st;
        Frame first;
        render_tileveil_screen_with(shared, TileVeilScreen::Menu, first, st);
        st.hi_pal = true;
        st.screen = TileVeilScreen::Measure;
        Frame reused;
        render_tileveil_screen_with(shared, TileVeilScreen::Measure,
                                    reused, st);
        Frame fresh;
        render_tileveil_screen(TileVeilScreen::Measure, fresh, st);
        check(frame_diff(reused, fresh) == 0,
              "reused model matches fresh hi-pal measure");
    }

    // --- Screen 4: sparse 16x16 overlay over live-video base (mode 10) ---
    {
        Frame base;
        tileveil_make_overlay_base(base);
        TileVeil p;
        Frame f;
        tileveil_overlay_screen(p, f, &base);
        f.write_ppm(out + "/overlay.ppm");
        base.write_ppm(out + "/overlay_base.ppm");
        check(f.width() == kOverlayW && f.height() == kOverlayH,
              "overlay: size");
        // Most of the frame is transparent: base passes through unchanged.
        check_px(f, 320, 220, base.get(320, 220), "overlay: transparent pass");
        check_px(f, 300, 280, base.get(300, 280), "overlay: base pass 2");
        // Panel interior pixel: palette alpha 170 blend over base.
        {
            const Pixel want = blend_px(kColPanel, base.get(328, 72), 170);
            check_px(f, 328, 72, want, "overlay: translucent panel blend");
            check(f.get(328, 72) != base.get(328, 72),
                  "overlay: panel differs from base");
        }
        // Opaque title glyph pixels.
        check_px(f, 35, 33, kColAccentBright, "overlay: accent title glyph");
        check_px(f, 39, 49, kColText, "overlay: white glyph");
        // Selected row uses palette group 2 (alpha 200).
        {
            const Pixel want = blend_px(kColSelectBg, base.get(232, 376), 200);
            check_px(f, 232, 376, want, "overlay: selected row blend");
        }
        // Translucent amber crosshair sprite over the base.
        {
            const Pixel want = blend_px(rgb(255, 225, 150), base.get(519, 249), 235);
            check_px(f, 519, 249, want, "overlay: marker sprite blend");
        }
        // Cursor sprite is opaque cyan.
        check(region_has(f, 32, 368, 47, 383, kColAccentBright),
              "overlay: cursor sprite visible");
        check(region_has(f, 16, 16, 367, 95, kColText),
              "overlay: panel text visible");
    }

    // --- Interactive state transitions and live redraws ------------------
    {
        TileVeilState st;
        Frame base_menu;
        render_tileveil_screen(TileVeilScreen::Menu, base_menu, st);
        TileVeilKeyResult r = tileveil_handle_key(st, TileVeilKey::Down);
        check(r.changed && st.menu.selected == 1, "interactive: menu select");
        r = tileveil_handle_key(st, TileVeilKey::Right);
        check(r.changed && st.menu.value[1] == 1, "interactive: menu edit");
        r = tileveil_handle_key(st, TileVeilKey::F1);
        check(r.changed && !st.menu.running, "interactive: menu run toggle");
        Frame f;
        render_tileveil_screen(TileVeilScreen::Menu, f, st);
        check(f.get(188, 60) == kColSelectBright,
              "interactive: menu highlight moves");
        check(f.get(188, 52) != kColSelectBright,
              "interactive: menu old row unselected");
        check(frame_diff(base_menu, f) > 100, "interactive: menu redraw");
        r = tileveil_handle_key(st, TileVeilKey::F3);
        check(r.quit, "interactive: menu F3 quits");
    }
    {
        TileVeilState st;
        st.screen = TileVeilScreen::Menu;
        Frame lo;
        render_tileveil_screen(TileVeilScreen::Menu, lo, st);
        TileVeilKeyResult r = tileveil_handle_key(st, TileVeilKey::Bank);
        check(r.changed && st.hi_pal, "interactive: palette bank toggle");
        Frame hi;
        render_tileveil_screen(TileVeilScreen::Menu, hi, st);
        check(frame_diff(lo, hi) > 100, "interactive: palette bank redraw");
    }
    {
        TileVeilState st;
        st.screen = TileVeilScreen::Measure;
        Frame base_f;
        render_tileveil_screen(TileVeilScreen::Measure, base_f, st);
        TileVeilKeyResult r = tileveil_handle_key(st, TileVeilKey::Right);
        check(r.changed && st.measure.freq_idx == 1,
              "interactive: measure frequency");
        Frame freq_f;
        render_tileveil_screen(TileVeilScreen::Measure, freq_f, st);
        check(frame_diff(base_f, freq_f) > 100,
              "interactive: measure waveform redraw");
        r = tileveil_handle_key(st, TileVeilKey::F1);
        check(r.changed && st.measure.hold, "interactive: measure hold");
        r = tileveil_handle_key(st, TileVeilKey::F2);
        check(r.changed && !st.measure.auto_trig,
              "interactive: measure auto trigger");
        Frame hold_f;
        render_tileveil_screen(TileVeilScreen::Measure, hold_f, st);
        check(frame_diff(freq_f, hold_f) > 100,
              "interactive: measure trigger/hold redraw");
        r = tileveil_handle_key(st, TileVeilKey::F3);
        check(r.changed && st.screen == TileVeilScreen::Menu,
              "interactive: measure back");
    }
    {
        TileVeilState st;
        st.screen = TileVeilScreen::Sprites;
        Frame base_f;
        render_tileveil_screen(TileVeilScreen::Sprites, base_f, st);
        TileVeilKeyResult r = tileveil_handle_key(st, TileVeilKey::Right);
        check(r.changed && st.sprites.icon_x == 136,
              "interactive: sprite move");
        r = tileveil_handle_key(st, TileVeilKey::Enter);
        check(r.changed && st.sprites.icon_flip == 1,
              "interactive: sprite flip");
        r = tileveil_handle_key(st, TileVeilKey::Palette);
        check(r.changed && st.sprites.icon_pal == 1,
              "interactive: sprite palette");
        r = tileveil_handle_key(st, TileVeilKey::F2);
        check(r.changed && !st.sprites.running,
              "interactive: sprite stop");
        Frame f;
        render_tileveil_screen(TileVeilScreen::Sprites, f, st);
        check(frame_diff(base_f, f) > 100, "interactive: sprite redraw");
        r = tileveil_handle_key(st, TileVeilKey::F3);
        check(r.changed && st.screen == TileVeilScreen::Menu,
              "interactive: sprites back");
    }
    {
        TileVeilState st;
        st.screen = TileVeilScreen::Overlay;
        Frame base;
        tileveil_make_overlay_base(base);
        Frame f;
        render_tileveil_screen(TileVeilScreen::Overlay, f, st);
        TileVeilKeyResult r = tileveil_handle_key(st, TileVeilKey::Down);
        check(r.changed && st.overlay.selected == 1,
              "interactive: overlay select");
        r = tileveil_handle_key(st, TileVeilKey::Enter);
        check(r.changed && !st.overlay.cursor_on,
              "interactive: overlay cursor toggle");
        r = tileveil_handle_key(st, TileVeilKey::MoveRight);
        check(r.changed && st.overlay.cross_x == 520,
              "interactive: overlay crosshair move");
        Frame moved;
        render_tileveil_screen(TileVeilScreen::Overlay, moved, st);
        check(frame_diff(f, moved) > 100,
              "interactive: overlay redraw");
        r = tileveil_handle_key(st, TileVeilKey::Up);
        r = tileveil_handle_key(st, TileVeilKey::F1);
        check(r.changed && !st.overlay.overlay_on,
              "interactive: overlay bypass");
        Frame bypassed;
        render_tileveil_screen(TileVeilScreen::Overlay, bypassed, st);
        check(bypassed.get(320, 220) == base.get(320, 220),
              "interactive: overlay bypass passes base");
        check(bypassed.get(35, 33) == base.get(35, 33),
              "interactive: overlay bypass hides cards");
        r = tileveil_handle_key(st, TileVeilKey::F3);
        check(r.changed && st.screen == TileVeilScreen::Menu,
              "interactive: overlay back");
    }

    if (g_fail != 0) {
        std::printf("%d TileVeil screen check(s) FAILED\n", g_fail);
        return 1;
    }
    std::printf("all TileVeil screens OK\n");
    return 0;
}
