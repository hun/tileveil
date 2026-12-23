// tb_tileveil_toolkit.cpp — HIL verification that the C UI toolkit and TileVeil
// showcase screens render identically through the Verilator TileVeil RTL backend
// (HwTileVeil) and the golden TileVeil model.

#include "tileveil_hw_adapter.hpp"
#include "tileveil_screens.hpp"

#include <cstdio>

using namespace tileveil;
using namespace tileveil::demo;

static int g_fail = 0;

static void check(bool cond, const char* what) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_fail;
    }
}

static void compare_frames(const Frame& hw, const Frame& sw, const char* name) {
    if (hw.width() != sw.width() || hw.height() != sw.height()) {
        std::fprintf(stderr, "FAIL: %s size hw=%dx%d sw=%dx%d\n", name,
                     hw.width(), hw.height(), sw.width(), sw.height());
        ++g_fail;
        return;
    }
    int diffs = 0;
    int first_x = -1, first_y = -1;
    uint32_t first_hw = 0, first_sw = 0;
    for (int y = 0; y < hw.height(); ++y) {
        for (int x = 0; x < hw.width(); ++x) {
            const uint32_t a = hw.get(x, y);
            const uint32_t b = sw.get(x, y);
            if (a != b) {
                if (diffs == 0) {
                    first_x = x;
                    first_y = y;
                    first_hw = a;
                    first_sw = b;
                }
                ++diffs;
            }
        }
    }
    if (diffs != 0) {
        std::fprintf(stderr,
                     "FAIL: %s: %d pixel mismatch(es), first at (%d,%d) "
                     "hw=%06X sw=%06X\n",
                     name, diffs, first_x, first_y, first_hw, first_sw);
        ++g_fail;
    }
}

static void render_compare(HwTileVeil& hw, TileVeilState& st, const char* name) {
    Frame hw_frame;
    Frame sw_frame;
    render_tileveil_screen_with(hw, st.screen, hw_frame, st);
    render_tileveil_screen(st.screen, sw_frame, st);
    compare_frames(hw_frame, sw_frame, name);
    check(hw.errors() == 0, "HwTileVeil reported capture/transfer errors");
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    HwTileVeil hw;
    TileVeilState st;

    st.screen = TileVeilScreen::Menu;
    render_compare(hw, st, "hw menu default");

    st.screen = TileVeilScreen::Sprites;
    render_compare(hw, st, "hw sprites default");

    st.screen = TileVeilScreen::Measure;
    render_compare(hw, st, "hw measure default");

    st.screen = TileVeilScreen::Overlay;
    render_compare(hw, st, "hw overlay default");

    // Persistent hardware RAM reuse: switch screens/state and ensure stale
    // maps/patterns from the previous screen do not leak into the new frame.
    st.screen = TileVeilScreen::Menu;
    st.menu.selected = 2;
    st.menu.value[2] = 1;
    st.menu.running = false;
    render_compare(hw, st, "hw menu modified after overlay");

    st.screen = TileVeilScreen::Measure;
    st.measure.freq_idx = 2;
    st.measure.amp_idx = 3;
    st.measure.phase = 1.25f;
    st.measure.hold = true;
    st.measure.auto_trig = false;
    render_compare(hw, st, "hw measure modified");

    st.screen = TileVeilScreen::Sprites;
    st.sprites.icon_x = 136;
    st.sprites.icon_y = 60;
    st.sprites.icon_flip = 1;
    st.sprites.icon_pal = 2;
    st.sprites.anim_phase = 5;
    render_compare(hw, st, "hw sprites modified");

    st.screen = TileVeilScreen::Overlay;
    st.overlay.selected = 1;
    st.overlay.cursor_on = false;
    st.overlay.cross_x = 520;
    st.overlay.cross_y = 250;
    render_compare(hw, st, "hw overlay modified");

    st.hi_pal = true;
    st.screen = TileVeilScreen::Menu;
    render_compare(hw, st, "hw menu hi-pal");
    st.screen = TileVeilScreen::Measure;
    render_compare(hw, st, "hw measure hi-pal");
    st.screen = TileVeilScreen::Sprites;
    render_compare(hw, st, "hw sprites hi-pal");
    st.overlay = TileVeilOverlayState{};
    st.screen = TileVeilScreen::Overlay;
    render_compare(hw, st, "hw overlay hi-pal");

    check(hw.errors() == 0, "HwTileVeil errors");
    if (tileveil_tb_failures() != 0) {
        std::fprintf(stderr, "FAIL: %d Verilator harness failure(s)\n",
                     tileveil_tb_failures());
        g_fail += tileveil_tb_failures();
    }
    if (g_fail != 0) {
        std::fprintf(stderr, "rtl_tileveil_toolkit: %d failure(s)\n", g_fail);
        return 1;
    }
    std::printf("rtl_tileveil_toolkit: PASS\n");
    return 0;
}
