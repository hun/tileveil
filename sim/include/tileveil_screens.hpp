#pragma once

// tileveil_screens.hpp — TileVeil showcase screens built with ui_toolkit.
//
// The toolkit owns tile allocation, palette/theme setup, tilemap drawing,
// text, 9-slice panels, bars, softkeys and sprites; the screen functions below
// only describe layout and content.  The TileVeil model is attached through the
// generic register-write backend in tileveil_ui_backend.hpp.

#include "frame.hpp"
#include "tileveil_regmap.hpp"
#include "tileveil_ui_backend.hpp"
#include "ui_toolkit.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace tileveil {
namespace demo {

using namespace tileveil::regs;

inline constexpr int kScreenW = 320;
inline constexpr int kScreenH = 240;
inline constexpr int kOverlayW = 640;
inline constexpr int kOverlayH = 480;

inline uint8_t pix_bg_swatch8(int x, int y, void *) {
    const int cell = (x >> 1) + (y >> 1) * 4;
    return static_cast<uint8_t>(1 + (cell % 15));
}

inline constexpr Pixel kColBackdrop     = rgb(8, 12, 18);
inline constexpr Pixel kColBg           = rgb(14, 22, 34);
inline constexpr Pixel kColPanel        = rgb(22, 41, 59);
inline constexpr Pixel kColBorder       = rgb(47, 79, 107);
inline constexpr Pixel kColDark         = rgb(9, 16, 26);
inline constexpr Pixel kColText         = rgb(233, 241, 250);
inline constexpr Pixel kColMuted        = rgb(143, 166, 188);
inline constexpr Pixel kColAccent       = rgb(63, 208, 232);
inline constexpr Pixel kColAccentBright = rgb(140, 243, 255);
inline constexpr Pixel kColAmber        = rgb(242, 184, 75);
inline constexpr Pixel kColGreen        = rgb(88, 214, 141);
inline constexpr Pixel kColRed          = rgb(240, 100, 94);
inline constexpr Pixel kColTrack        = rgb(34, 57, 77);
inline constexpr Pixel kColWhite        = rgb(255, 255, 255);
inline constexpr Pixel kColViolet       = rgb(200, 140, 255);

inline constexpr Pixel kColSelectBg     = rgb(23, 110, 132);
inline constexpr Pixel kColSelectBright = rgb(28, 130, 153);
inline constexpr Pixel kColSelectBorder = rgb(88, 216, 236);
inline constexpr Pixel kColSelectMuted  = rgb(214, 244, 250);
inline constexpr Pixel kColSelectAccent = rgb(255, 255, 200);
inline constexpr Pixel kColDeepSelect   = rgb(14, 74, 89);

// ---------------------------------------------------------------------------
// Interactive demo state and key handling
// ---------------------------------------------------------------------------
enum class TileVeilScreen : int { Menu = 0, Measure = 1, Sprites = 2, Overlay = 3 };
enum class TileVeilKey : int {
    Up, Down, Left, Right,
    MoveUp, MoveDown, MoveLeft, MoveRight,
    Enter, Back, F1, F2, F3, Palette, Bank,
};

inline constexpr int kTileVeilMenuCount = 10;
inline constexpr const char* kTileVeilMenuLabels[kTileVeilMenuCount] = {
    "CH1 SCALE", "CH2 SCALE", "TIME BASE", "TRIGGER", "ACQUISITION",
    "MEASURE", "DISPLAY", "UTILITY", "SYSTEM", "SERVICE",
};
inline constexpr int kTileVeilMenuValueCount[kTileVeilMenuCount] = {
    4, 4, 4, 4, 4, 4, 4, 4, 4, 1,
};
inline constexpr const char* kTileVeilMenuValues[kTileVeilMenuCount][4] = {
    {"1.00 V/DIV", "2.00 V/DIV", "500 MV/DIV", "100 MV/DIV"},
    {"500 MV/DIV", "1.00 V/DIV", "200 MV/DIV", "100 MV/DIV"},
    {"1.00 MS/DIV", "500 US/DIV", "2.00 MS/DIV", "100 US/DIV"},
    {"AUTO EDGE", "NORMAL EDGE", "SINGLE", "STOPPED"},
    {"NORMAL", "AVERAGE", "PEAK DETECT", "HIRES"},
    {"1.000 KHZ", "1.250 KHZ", "2.000 KHZ", "500 HZ"},
    {"GRID ON", "GRID OFF", "PERSIST", "XY MODE"},
    {"PROBE", "CALIBRATE", "SELF TEST", "DEFAULTS"},
    {"SETUP", "INFO", "DATE TIME", "NETWORK"},
    {"LOCKED", "", "", ""},
};
inline constexpr const char* kTileVeilMenuDesc1[kTileVeilMenuCount] = {
    "SETS CH1 VOLTS/DIV.",
    "SETS CH2 VOLTS/DIV.",
    "SETS HORIZONTAL SCALE.",
    "SELECTS TRIGGER MODE.",
    "SETS ACQUISITION MODE.",
    "OPENS MEASUREMENTS.",
    "SETS DISPLAY MODE.",
    "UTILITY FUNCTIONS.",
    "SYSTEM SETTINGS.",
    "LOCKED SERVICE MENU.",
};
inline constexpr const char* kTileVeilMenuDesc2[kTileVeilMenuCount] = {
    "RANGE 1MV TO 10V/DIV.",
    "RANGE 1MV TO 10V/DIV.",
    "RANGE 1US TO 10S/DIV.",
    "EDGE SLOPE AND SOURCE.",
    "NORMAL PEAK AVERAGE.",
    "FREQ VPP DUTY PERIOD.",
    "GRID PERSIST XY.",
    "PROBE CAL SELF TEST.",
    "SETUP INFO TIME NET.",
    "CONTACT SERVICE.",
};

inline constexpr int kMeasureFreqCount = 5;
inline constexpr float kMeasureFreqCycles[kMeasureFreqCount] = {
    1.25f, 1.00f, 0.80f, 0.60f, 1.45f,
};
inline constexpr const char* kMeasureFreqLabels[kMeasureFreqCount] = {
    "1.000 KHZ", "800 HZ", "640 HZ", "480 HZ", "1.160 KHZ",
};
inline constexpr const char* kMeasurePeriodLabels[kMeasureFreqCount] = {
    "1.00 MS", "1.25 MS", "1.56 MS", "2.08 MS", "862 US",
};
inline constexpr int kMeasureAmpCount = 4;
inline constexpr float kMeasureAmps[kMeasureAmpCount] = {
    20.0f, 30.0f, 40.0f, 50.0f,
};
inline constexpr const char* kMeasureVppLabels[kMeasureAmpCount] = {
    "1.65 V", "2.48 V", "3.30 V", "4.13 V",
};

struct TileVeilMenuState {
    int  selected = 0;
    bool running = true;
    int  value[kTileVeilMenuCount] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
};

struct TileVeilMeasureState {
    int   freq_idx = 0;
    int   amp_idx = 2;
    bool  hold = false;
    bool  auto_trig = true;
    float phase = 0.0f;
};

struct TileVeilSpritesState {
    int  icon_x = 128;
    int  icon_y = 52;
    int  icon_flip = 0;   // bit0 HFLIP, bit1 VFLIP
    int  icon_pal = 0;    // 0..3 -> sprite palette 8/10/12/14
    bool running = true;
    int  anim_phase = 0;
};

struct TileVeilOverlayState {
    int  selected = 0;    // 0 OVERLAY, 1 CURSOR, 2 CROSS
    bool overlay_on = true;
    bool cursor_on = true;
    bool cross_on = true;
    int  cross_x = 512;
    int  cross_y = 242;
};

struct TileVeilState {
    TileVeilScreen screen = TileVeilScreen::Menu;
    TileVeilMenuState menu;
    TileVeilMeasureState measure;
    TileVeilSpritesState sprites;
    TileVeilOverlayState overlay;
    bool hi_pal = false;   // upper palette banks (BG bank bits + global sprite bank)
};

struct TileVeilKeyResult {
    bool changed = false;
    bool quit = false;
};

inline int tileveil_wrap(int value, int count) {
    value %= count;
    return value < 0 ? value + count : value;
}

inline void tileveil_set_screen(TileVeilState& st, TileVeilScreen screen) {
    st.screen = screen;
}

inline TileVeilKeyResult tileveil_handle_key(TileVeilState& st, TileVeilKey key) {
    TileVeilKeyResult r;
    if (key == TileVeilKey::Bank) {
        st.hi_pal = !st.hi_pal;
        r.changed = true;
        return r;
    }
    const bool up = (key == TileVeilKey::Up || key == TileVeilKey::MoveUp);
    const bool down = (key == TileVeilKey::Down || key == TileVeilKey::MoveDown);
    const bool left = (key == TileVeilKey::Left || key == TileVeilKey::MoveLeft);
    const bool right = (key == TileVeilKey::Right || key == TileVeilKey::MoveRight);

    switch (st.screen) {
        case TileVeilScreen::Menu:
            if (up || down) {
                st.menu.selected = tileveil_wrap(st.menu.selected + (down ? 1 : -1),
                                             kTileVeilMenuCount);
                r.changed = true;
            } else if (left || right || key == TileVeilKey::Enter ||
                       key == TileVeilKey::F2) {
                const int item = st.menu.selected;
                const int count = kTileVeilMenuValueCount[item];
                if (count > 1) {
                    const int dir = left ? -1 : 1;
                    st.menu.value[item] = tileveil_wrap(st.menu.value[item] + dir,
                                                    count);
                    r.changed = true;
                }
            } else if (key == TileVeilKey::F1) {
                st.menu.running = !st.menu.running;
                r.changed = true;
            } else if (key == TileVeilKey::Back || key == TileVeilKey::F3) {
                r.quit = true;
            }
            break;

        case TileVeilScreen::Measure:
            if (left || right) {
                st.measure.freq_idx = tileveil_wrap(
                    st.measure.freq_idx + (right ? 1 : -1), kMeasureFreqCount);
                r.changed = true;
            } else if (up || down) {
                st.measure.amp_idx = tileveil_wrap(
                    st.measure.amp_idx + (down ? 1 : -1), kMeasureAmpCount);
                r.changed = true;
            } else if (key == TileVeilKey::F1 || key == TileVeilKey::Enter) {
                st.measure.hold = !st.measure.hold;
                r.changed = true;
            } else if (key == TileVeilKey::F2) {
                st.measure.auto_trig = !st.measure.auto_trig;
                r.changed = true;
            } else if (key == TileVeilKey::Back || key == TileVeilKey::F3) {
                st.screen = TileVeilScreen::Menu;
                r.changed = true;
            }
            break;

        case TileVeilScreen::Sprites:
            if (up || down || left || right) {
                int x = st.sprites.icon_x;
                int y = st.sprites.icon_y;
                if (left)  x -= 8;
                if (right) x += 8;
                if (up)    y -= 8;
                if (down)  y += 8;
                x = std::max(128, std::min(288, x));
                y = std::max(32, std::min(184, y));
                if (x != st.sprites.icon_x || y != st.sprites.icon_y) {
                    st.sprites.icon_x = x;
                    st.sprites.icon_y = y;
                    r.changed = true;
                }
            } else if (key == TileVeilKey::Enter) {
                st.sprites.icon_flip = (st.sprites.icon_flip + 1) & 3;
                r.changed = true;
            } else if (key == TileVeilKey::Palette) {
                st.sprites.icon_pal = (st.sprites.icon_pal + 1) & 3;
                r.changed = true;
            } else if (key == TileVeilKey::F1) {
                if (!st.sprites.running) {
                    st.sprites.running = true;
                    r.changed = true;
                }
            } else if (key == TileVeilKey::F2) {
                if (st.sprites.running) {
                    st.sprites.running = false;
                    r.changed = true;
                }
            } else if (key == TileVeilKey::Back || key == TileVeilKey::F3) {
                st.screen = TileVeilScreen::Menu;
                r.changed = true;
            }
            break;

        case TileVeilScreen::Overlay:
            if (key == TileVeilKey::Up || key == TileVeilKey::Down) {
                st.overlay.selected = tileveil_wrap(
                    st.overlay.selected + (key == TileVeilKey::Down ? 1 : -1), 3);
                r.changed = true;
            } else if (key == TileVeilKey::Left || key == TileVeilKey::Right ||
                       key == TileVeilKey::Enter) {
                if (st.overlay.selected == 0) {
                    st.overlay.overlay_on = !st.overlay.overlay_on;
                    r.changed = true;
                } else if (st.overlay.selected == 1) {
                    st.overlay.cursor_on = !st.overlay.cursor_on;
                    r.changed = true;
                } else if (st.overlay.selected == 2) {
                    st.overlay.cross_on = !st.overlay.cross_on;
                    r.changed = true;
                }
            } else if (key == TileVeilKey::MoveLeft || key == TileVeilKey::MoveRight ||
                       key == TileVeilKey::MoveUp || key == TileVeilKey::MoveDown) {
                int x = st.overlay.cross_x;
                int y = st.overlay.cross_y;
                if (key == TileVeilKey::MoveLeft)  x -= 8;
                if (key == TileVeilKey::MoveRight) x += 8;
                if (key == TileVeilKey::MoveUp)    y -= 8;
                if (key == TileVeilKey::MoveDown)  y += 8;
                x = std::max(0, std::min(kOverlayW - 16, x));
                y = std::max(0, std::min(kOverlayH - 16, y));
                if (x != st.overlay.cross_x || y != st.overlay.cross_y) {
                    st.overlay.cross_x = x;
                    st.overlay.cross_y = y;
                    r.changed = true;
                }
            } else if (key == TileVeilKey::F1) {
                st.overlay.overlay_on = !st.overlay.overlay_on;
                r.changed = true;
            } else if (key == TileVeilKey::F2) {
                st.overlay.cursor_on = !st.overlay.cursor_on;
                r.changed = true;
            } else if (key == TileVeilKey::Back || key == TileVeilKey::F3) {
                st.screen = TileVeilScreen::Menu;
                r.changed = true;
            }
            break;
    }
    return r;
}

template <typename Backend>
inline bool tileveil_ui_init(Backend& p, ui_mode_t mode, int width, int height,
                         ui_t& ui, ui_kit_t& kit, ui_theme_t& theme) {
    ui_config_t cfg;
    ui_config_init(&cfg, mode, width, height);
    if (ui_init(&ui, mode, &cfg, ui_tileveil_target_backend(p)) != UI_OK)
        return false;
    ui_theme_default(&theme);
    return ui_kit_init(&ui, &kit, &theme) == UI_OK;
}

inline ui_text_style_t left_style(int pal, int accent = 0) {
    return ui_text_style(pal, UI_ALIGN_LEFT, accent);
}
inline ui_text_style_t right_style(int pal, int accent = 0) {
    return ui_text_style(pal, UI_ALIGN_RIGHT, accent);
}
inline ui_text_style_t center_style(int pal, int accent = 0) {
    return ui_text_style(pal, UI_ALIGN_CENTER, accent);
}

// ---------------------------------------------------------------------------
// Screen 1: main menu (320x240, EXT mode 9, 2 layers 4bpp)
// ---------------------------------------------------------------------------
template <typename Backend>
inline void tileveil_menu_screen(Backend& p,
                             const TileVeilMenuState& st = TileVeilMenuState{},
                             bool hi_pal = false) {
    tileveil_begin_update(p);
    ui_t ui;
    ui_kit_t kit;
    ui_theme_t theme;
    if (!tileveil_ui_init(p, UI_MODE_2X4BPP, kScreenW, kScreenH, ui, kit, theme))
        return;

    const int chrome = 1;   // layer 1: map base 0
    const int content = 0;  // layer 0: map base cols*rows
    if (hi_pal) {
        ui_bg_palette_bank(&ui, chrome, 2);
        ui_bg_palette_bank(&ui, content, 2);
        ui_sprite_palette_bank(&ui, 1);
    }
    const int cols = kit.cols;
    const int rows = kit.rows;
    const int sel = tileveil_wrap(st.selected, kTileVeilMenuCount);
    const int swatch = ui_tile_create(&ui, 8, 8, pix_bg_swatch8, nullptr);

    ui_fill(&ui, chrome, 0, 0, cols - 1, rows - 1, kit.bg, 1);
    ui_fill(&ui, chrome, 0, 0, cols - 1, 0, kit.surface, 1);
    ui_fill(&ui, chrome, 0, 1, cols - 1, 1, kit.surface_line, 1);
    ui_panel(&ui, chrome, 1, 3, 24, 25, &kit, 1);
    ui_panel(&ui, chrome, 26, 3, 38, 25, &kit, 1);
    ui_fill(&ui, chrome, 2, 5, 23, 5, kit.divider, 1);
    ui_fill(&ui, chrome, 2, 16, 23, 16, kit.divider, 1);
    ui_fill(&ui, chrome, 27, 5, 37, 5, kit.divider, 1);
    ui_fill(&ui, chrome, 27, 17, 37, 17, kit.divider, 1);
    // Selected row highlight on the chrome layer (palette bank 2).
    ui_fill(&ui, chrome, 2, 6 + sel, 23, 6 + sel, kit.panel[4], 2);
    ui_softkeys(&ui, chrome, content, &kit,
                st.running ? "F1 HOLD" : "F1 RUN",
                "F2 EDIT", "F3 QUIT");

    ui_text(&ui, content, 1, 1, "TILEVEIL", &kit, left_style(3));
    ui_text(&ui, content, 11, 1, "MAIN MENU", &kit, left_style(4));
    ui_map_put(&ui, content, 25, 1,
               st.running ? kit.led_on : kit.led_off, 1, 0);
    ui_text(&ui, content, 26, 1, st.running ? "RUN" : "HLD",
            &kit, left_style(5));
    ui_text(&ui, content, 38, 1, "TRIG AUTO", &kit, right_style(4));

    ui_text(&ui, content, 2, 4, "SETTINGS", &kit, left_style(3));
    ui_text(&ui, content, 23, 4, "10 ITEMS", &kit, right_style(4));

    for (int i = 0; i < kTileVeilMenuCount; ++i) {
        const int ty = 6 + i;
        const int pal = (i == 9) ? 4 : (i == sel ? 2 : 1);
        const int vcount = kTileVeilMenuValueCount[i];
        const int vi = tileveil_wrap(st.value[i], vcount);
        ui_text(&ui, content, 3, ty, kTileVeilMenuLabels[i], &kit,
                left_style(pal));
        ui_text(&ui, content, 22, ty, kTileVeilMenuValues[i][vi], &kit,
                right_style((i == 9) ? 4 : (i == sel ? 2 : 4)));
    }

    const std::string sel_line =
        std::string("SELECTED: ") + kTileVeilMenuLabels[sel];
    ui_text(&ui, content, 2, 17, sel_line.c_str(), &kit, left_style(3));
    ui_text(&ui, content, 2, 18, kTileVeilMenuDesc1[sel], &kit, left_style(4));
    ui_text(&ui, content, 2, 19, kTileVeilMenuDesc2[sel], &kit, left_style(4));
    ui_text(&ui, content, 2, 21, "PROBE X10   BW 20MHZ", &kit,
            left_style(1));
    ui_text(&ui, content, 2, 22, "COUPLING DC INVERT OFF", &kit,
            left_style(1));
    ui_text(&ui, content, 2, 23, "USE F2 TO EDIT VALUE.", &kit,
            left_style(4));

    ui_text(&ui, content, 27, 4, "STATUS", &kit, left_style(3));
    ui_map_put(&ui, content, 27, 6,
               st.running ? kit.led_on : kit.led_off, 1, 0);
    ui_text(&ui, content, 28, 6, st.running ? "RUNNING" : "HOLD",
            &kit, left_style(1));
    ui_text(&ui, content, 27, 7, "ACQ", &kit, left_style(1));
    ui_text(&ui, content, 37, 7, "100KS/S", &kit, right_style(4));
    ui_text(&ui, content, 27, 8, "DEPTH", &kit, left_style(1));
    ui_text(&ui, content, 37, 8, "10KPT", &kit, right_style(4));
    ui_text(&ui, content, 27, 9, "MEM", &kit, left_style(1));
    ui_text(&ui, content, 37, 9, "62%", &kit, right_style(4));
    ui_bar(&ui, content, 27, 10, 11, 55, &kit, 1);
    ui_text(&ui, content, 27, 11, "TEMP", &kit, left_style(1));
    ui_text(&ui, content, 37, 11, "41 C", &kit, right_style(4));
    ui_bar(&ui, content, 27, 12, 11, 37, &kit, 1);
    ui_text(&ui, content, 27, 13, "UPTIME", &kit, left_style(1));
    ui_text(&ui, content, 27, 14, "12:34:56", &kit, left_style(4));
    ui_text(&ui, content, 27, 15, "BATTERY", &kit, left_style(1));
    ui_text(&ui, content, 27, 16, "87%  3.7V", &kit, left_style(4));
    ui_text(&ui, content, 27, 18, "TRIGGER", &kit, left_style(1));
    ui_text(&ui, content, 27, 19, "AUTO EDGE", &kit, left_style(4));
    ui_text(&ui, content, 27, 20, "CH1 1.00V", &kit, left_style(1));
    ui_text(&ui, content, 27, 21, "CH2 500MV", &kit, left_style(1));
    ui_text(&ui, content, 27, 22, "COUP DC", &kit, left_style(4));
    ui_text(&ui, content, 27, 23, "PROBE X10", &kit, left_style(4));

    // Eight palette-bank swatches (bank 16..23 in hi-pal, 0..7 base).
    if (swatch > 0) {
        for (int i = 0; i < 8; ++i)
            ui_map_put(&ui, chrome, 27 + i, 17, swatch, i, 0);
        ui_text(&ui, content, 35, 17, "PAL", &kit, left_style(4));
    }

    // Cursor sprite: palette 8 (even = front), 8x8.
    ui_sprite_set(&ui, 0, 18, (6 + sel) * 8, kit.spr_cursor, 8, 0);
    ui_enable_generate(&ui);
}

// ---------------------------------------------------------------------------
// Screen 2: 8bpp measurement panel with waveform (320x240, EXT mode 11)
// ---------------------------------------------------------------------------
inline float measure_wave_y(int x, int w, int h, float amp, float freq,
                            float phase = 0.0f) {
    const float t = 2.0f * 3.14159265f * freq * static_cast<float>(x) /
                    static_cast<float>(w) + phase;
    float y = static_cast<float>(h) * 0.5f -
              amp * std::sin(t) -
              amp * 0.15f * std::sin(2.5f * t);
    return std::max(0.0f, std::min(static_cast<float>(h - 1), y));
}

struct WaveGen {
    int cell_x;
    int cell_y;
    int gx0;
    int gy0;
    int gw;
    int gh;
    float amp;
    float freq;
    float phase;
    int hi_pal;
};

struct SpectrumTile {
    int col;
};

inline uint8_t wave_cell_pixel(int x, int y, void* user) {
    const WaveGen* w = static_cast<const WaveGen*>(user);
    const int gx = w->cell_x * 8 + x;
    const int gy = w->cell_y * 8 + y;
    uint32_t px = 16u;
    if (x == 0) px = (w->cell_x % 4 == 0) ? 18u : 17u;
    if (y == 0) px = (w->cell_y % 4 == 0) ? 18u : 17u;
    const int wy = static_cast<int>(
        std::lround(measure_wave_y(gx, w->gw, w->gh, w->amp, w->freq,
                                   w->phase)));
    if (w->hi_pal) {
        int level = (gx * 32) / w->gw;
        if (level < 0) level = 0;
        if (level > 31) level = 31;
        if (gy == wy || gy == wy + 1) px = static_cast<uint32_t>(32 + level);
        else if (gy == wy - 1 || gy == wy + 2)
            px = static_cast<uint32_t>(64 + level);
    } else if (gy == wy || gy == wy + 1) {
        px = 20u;
    } else if (gy == wy - 1 || gy == wy + 2) {
        px = 19u;
    }
    return static_cast<uint8_t>(px);
}

inline uint8_t spectrum_cell_pixel(int x, int y, void *user) {
    const SpectrumTile *s = static_cast<const SpectrumTile *>(user);
    int k = y * 24 + s->col * 8 + x;
    if (k > 155) k = 155;
    const int px = (k < 32) ? (96 + k) : (132 + (k - 32));
    return static_cast<uint8_t>(px);
}

template <typename Backend>
inline void tileveil_measure_screen(Backend& p,
                                const TileVeilMeasureState& st =
                                    TileVeilMeasureState{},
                                bool hi_pal = false) {
    tileveil_begin_update(p);
    ui_t ui;
    ui_kit_t kit;
    ui_theme_t theme;
    if (!tileveil_ui_init(p, UI_MODE_1X8BPP, kScreenW, kScreenH, ui, kit, theme))
        return;

    const int cols = kit.cols;
    const int rows = kit.rows;
    const int layer = 0;
    if (hi_pal) {
        ui_bg_palette_bank(&ui, layer, 1);
        ui_sprite_palette_bank(&ui, 1);
    }
    const int freq_idx = tileveil_wrap(st.freq_idx, kMeasureFreqCount);
    const int amp_idx = tileveil_wrap(st.amp_idx, kMeasureAmpCount);
    const float freq = kMeasureFreqCycles[freq_idx];
    const float amp = kMeasureAmps[amp_idx];
    const float phase = st.phase;

    auto text11 = [&](int tx, int ty, const char* s, int pal = 1,
                      int accent = 0) {
        ui_text(&ui, layer, tx, ty, s, &kit, left_style(pal, accent));
    };
    auto text11_right = [&](int tx_end, int ty, const char* s,
                            int pal = 1) {
        ui_text(&ui, layer, tx_end, ty, s, &kit, right_style(pal, 0));
    };

    ui_fill(&ui, layer, 0, 0, cols - 1, rows - 1, kit.bg, 1);
    ui_fill(&ui, layer, 0, 0, cols - 1, 1, kit.surface, 1);
    ui_fill(&ui, layer, 0, 2, cols - 1, 2, kit.surface_line, 1);
    ui_panel(&ui, layer, 1, 3, 17, 25, &kit, 1);
    ui_panel(&ui, layer, 19, 3, 38, 25, &kit, 1);
    ui_fill(&ui, layer, 2, 5, 16, 5, kit.divider, 1);
    ui_fill(&ui, layer, 0, 27, cols - 1, rows - 1, kit.dark, 1);
    ui_panel(&ui, layer, 1, 27, 12, 29, &kit, 1);
    ui_panel(&ui, layer, 14, 27, 25, 29, &kit, 1);
    ui_panel(&ui, layer, 27, 27, 38, 29, &kit, 1);

    text11(2, 1, "TILEVEIL", 1, 1);
    ui_map_put(&ui, layer, 22, 1,
               st.hold ? kit.led_off : kit.led_on, 1, 0);
    text11(23, 1, st.hold ? "HOLD" : "RUN");
    text11_right(38, 1, "CH1 1.00V");

    text11(2, 4, "MEASURE", 1, 1);
    text11(2, 6, "FREQ");
    text11(2, 7, kMeasureFreqLabels[freq_idx]);
    text11(2, 9, "VPP");
    text11(2, 10, kMeasureVppLabels[amp_idx]);
    text11(2, 12, "DUTY");
    text11(2, 13, "50.0 %");
    text11(2, 15, "PERIOD");
    text11(2, 16, kMeasurePeriodLabels[freq_idx]);
    text11(2, 18, "CH1 SCALE");
    text11(2, 19, "1.00 V/DIV");
    text11(2, 21, "LEVEL");
    ui_bar(&ui, layer, 2, 22, 15, 11 * 8, &kit, 1);
    text11(2, 24, "AUTO TRIG");

    text11(20, 4, "WAVEFORM");
    text11_right(37, 4, st.auto_trig ? "AUTO" : "NORM");

    const int gx0 = 20, gy0 = 5;
    const int gtw = 18, gth = 19;
    const int gw = gtw * 8, gh = gth * 8;
    ui_fill(&ui, layer, gx0, gy0, gx0 + gtw - 1, gy0 + gth - 1,
            kit.graph_bg, 1);

    std::vector<std::pair<int, int>> cells;
    for (int x = 0; x < gw; ++x) {
        const int y = static_cast<int>(
            std::lround(measure_wave_y(x, gw, gh, amp, freq, phase)));
        for (int dy = 0; dy <= 1; ++dy) {
            const int yy = std::min(gh - 1, y + dy);
            const std::pair<int, int> cell = {x / 8, yy / 8};
            if (std::find(cells.begin(), cells.end(), cell) == cells.end())
                cells.push_back(cell);
        }
    }
    std::sort(cells.begin(), cells.end());
    for (size_t ci = 0; ci < cells.size(); ++ci) {
        WaveGen wg;
        wg.cell_x = cells[ci].first;
        wg.cell_y = cells[ci].second;
        wg.gx0 = gx0;
        wg.gy0 = gy0;
        wg.gw = gw;
        wg.gh = gh;
        wg.amp = amp;
        wg.freq = freq;
        wg.phase = phase;
        wg.hi_pal = hi_pal ? 1 : 0;
        const int tile = ui_tile_create(&ui, 8, 8, wave_cell_pixel, &wg);
        if (tile == 0) break;
        ui_map_put(&ui, layer, gx0 + wg.cell_x, gy0 + wg.cell_y, tile, 1, 0);
    }
    if (hi_pal) {
        const int spec_x = gx0 + (gtw - 3) / 2;
        const int spec_y = gy0 + gth - 1;
        for (int c = 0; c < 3; ++c) {
            SpectrumTile su;
            su.col = c;
            const int tile = ui_tile_create(&ui, 8, 8,
                                           spectrum_cell_pixel, &su);
            if (tile == 0) break;
            ui_map_put(&ui, layer, spec_x + c, spec_y, tile, 1, 0);
        }
    }

    text11(20, 24, "TRIG 0.00V");

    auto softkey = [&](int x0, int x1, const char* s) {
        const int len = static_cast<int>(std::strlen(s));
        const int start = x0 + (x1 - x0 + 1 - len) / 2;
        text11(start, 28, s);
    };
    softkey(2, 11, st.hold ? "F1 RUN" : "F1 HOLD");
    softkey(15, 24, st.auto_trig ? "F2 AUTO" : "F2 NORM");
    softkey(28, 37, "F3 BACK");

    const int trig_x = st.auto_trig ? (gw / 2) : (gw * 3 / 8);
    const int trig_y = static_cast<int>(
        std::lround(measure_wave_y(trig_x, gw, gh, amp, freq, phase)));
    ui_sprite_set(&ui, 0, gx0 * 8 + trig_x - 3, gy0 * 8 + trig_y - 3,
                  kit.spr_marker, 8, 0);
    ui_enable_generate(&ui);
}

// ---------------------------------------------------------------------------
// Screen 3: sprite showcase (320x240, EXT mode 9)
// ---------------------------------------------------------------------------
template <typename Backend>
inline void tileveil_sprites_screen(Backend& p,
                                const TileVeilSpritesState& st =
                                    TileVeilSpritesState{},
                                bool hi_pal = false) {
    tileveil_begin_update(p);
    ui_t ui;
    ui_kit_t kit;
    ui_theme_t theme;
    if (!tileveil_ui_init(p, UI_MODE_2X4BPP, kScreenW, kScreenH, ui, kit, theme))
        return;

    const int chrome = 1;
    const int content = 0;
    const int cols = kit.cols;
    const int rows = kit.rows;
    if (hi_pal) {
        ui_bg_palette_bank(&ui, chrome, 2);
        ui_bg_palette_bank(&ui, content, 2);
        ui_sprite_palette_bank(&ui, 1);
    }
    auto text = [&](int tx, int ty, const char* s, int pal) {
        ui_text(&ui, content, tx, ty, s, &kit, left_style(pal));
    };
    auto text_right = [&](int tx_end, int ty, const char* s, int pal) {
        ui_text(&ui, content, tx_end, ty, s, &kit, right_style(pal));
    };

    ui_fill(&ui, chrome, 0, 0, cols - 1, rows - 1, kit.bg, 1);
    ui_fill(&ui, chrome, 0, 0, cols - 1, 0, kit.surface, 1);
    ui_fill(&ui, chrome, 0, 1, cols - 1, 1, kit.surface_line, 1);
    ui_panel(&ui, chrome, 1, 3, 13, 25, &kit, 1);
    ui_panel(&ui, chrome, 15, 3, 38, 25, &kit, 1);
    ui_fill(&ui, chrome, 16, 4, 37, 24, kit.checker, 1);
    ui_softkeys(&ui, chrome, content, &kit, "F1 RUN", "F2 STOP", "F3 BACK");

    text(2, 1, "TILEVEIL", 3);
    text_right(38, 1, "TEST PANEL", 4);
    ui_map_put(&ui, content, 1, 4,
               st.running ? kit.led_on : kit.led_off, 1, 0);
    text(2, 4, "SPRITE", 3);
    text(14, 26, "CHECKER BG + 4BPP SPRITES", 4);

    text(2, 6, "32 SLOTS", 1);
    text(2, 8, "8X8/16X16", 1);
    text(2, 10, "HFLIP", 4);
    text(2, 11, "VFLIP", 4);
    text(2, 13, "COLOR KEY", 4);
    text(2, 14, "KEY CLEAR", 4);
    text(2, 16, "4 PALETTES", 4);
    text(2, 18, "OAM ORDER", 4);
    text(2, 19, "SLOT 0 WINS", 4);
    text(2, 22, st.running ? "12 ACTIVE" : "12 PAUSED", 5);

    unsigned icon_flags = UI_SPR_SIZE16;
    if (st.icon_flip & 1) icon_flags |= UI_SPR_HFLIP;
    if (st.icon_flip & 2) icon_flags |= UI_SPR_VFLIP;
    const int icon_pal = 8 + (st.icon_pal & 3) * 2;
    ui_sprite_set(&ui, 0, st.icon_x, st.icon_y, kit.spr_icon16, icon_pal,
                  icon_flags);
    ui_sprite_set(&ui, 1, 184, 52, kit.spr_icon16, 10,
                  UI_SPR_SIZE16 | UI_SPR_HFLIP);
    ui_sprite_set(&ui, 2, 128, 112, kit.spr_icon16, 12,
                  UI_SPR_SIZE16 | UI_SPR_VFLIP);
    ui_sprite_set(&ui, 3, 184, 112, kit.spr_icon16, 14,
                  UI_SPR_SIZE16 | UI_SPR_HFLIP | UI_SPR_VFLIP);

    const int ph = tileveil_wrap(st.anim_phase, 16);
    const int swing = (ph <= 8) ? ph : 16 - ph;
    for (int i = 0; i < 8; ++i) {
        int sx = 136 + (i % 4) * 28;
        int sy = 168 + (i / 4) * 16;
        if (swing > 0) {
            sx += ((i & 1) ? -swing : swing);
            sy += ((i >> 1) & 1) ? -1 : 1;
        }
        const int tile = (i & 1) ? kit.spr_marker : kit.spr_cursor;
        const int pal = 8 + (i & 3) * 2 + ((i >> 2) & 1);
        unsigned flags = 0;
        if (i & 2) flags |= UI_SPR_HFLIP;
        if (i & 4) flags |= UI_SPR_VFLIP;
        ui_sprite_set(&ui, 4 + i, sx, sy, tile, pal, flags);
    }
    if (kit.spr_swatch > 0) {
        for (int i = 0; i < 8; ++i) {
            const int sx = 26 + (i & 3) * 20;
            const int sy = 184 + (i >> 2) * 8;
            ui_sprite_set(&ui, 12 + i, sx, sy, kit.spr_swatch, 8 + i, 0);
        }
    }
    ui_enable_generate(&ui);
}

// ---------------------------------------------------------------------------
// Screen 4: sparse 16x16 overlay over live-video base (640x480, EXT mode 10)
// ---------------------------------------------------------------------------
inline void tileveil_make_overlay_base(Frame& base) {
    base.resize(kOverlayW, kOverlayH);
    const float pi = 3.14159265f;
    for (int y = 0; y < kOverlayH; ++y) {
        for (int x = 0; x < kOverlayW; ++x) {
            uint32_t r, g, b;
            if (y < 320) {
                const float t = static_cast<float>(y) / 320.0f;
                r = 10u + static_cast<uint32_t>(55.0f * t);
                g = 18u + static_cast<uint32_t>(34.0f * t);
                b = 64u + static_cast<uint32_t>(104.0f * t);
                if (((x * 73 + y * 137) % 997) == 0 && y < 170) {
                    r = g = b = 180u;
                }
            } else {
                const float t = static_cast<float>(y - 320) / 160.0f;
                r = 8u + static_cast<uint32_t>(10.0f * t);
                g = 42u + static_cast<uint32_t>(30.0f * t);
                b = 38u + static_cast<uint32_t>(26.0f * t);
            }

            const float h1 = 316.0f +
                22.0f * std::sin(2.0f * pi * static_cast<float>(x) /
                                 static_cast<float>(kOverlayW) + 0.5f) +
                9.0f * std::sin(2.0f * pi * 3.0f * static_cast<float>(x) /
                                static_cast<float>(kOverlayW));
            const float h2 = 344.0f +
                16.0f * std::sin(2.0f * pi * 2.0f * static_cast<float>(x) /
                                 static_cast<float>(kOverlayW) + 2.0f);
            if (static_cast<float>(y) >= h1) {
                r = 10u; g = 32u; b = 34u;
            }
            if (static_cast<float>(y) >= h2) {
                r = 6u; g = 20u; b = 24u;
            }

            const float dx = static_cast<float>(x - 520);
            const float dy = static_cast<float>(y - 250);
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d < 78.0f) {
                const float glow = 1.0f - d / 78.0f;
                if (d < 55.0f) {
                    const float tt = d / 55.0f;
                    r = static_cast<uint32_t>(255.0f - 45.0f * tt);
                    g = static_cast<uint32_t>(206.0f - 105.0f * tt);
                    b = static_cast<uint32_t>(96.0f - 35.0f * tt);
                } else {
                    const float k = 0.35f * glow * glow;
                    r = static_cast<uint32_t>(r * (1.0f - k) + 255.0f * k);
                    g = static_cast<uint32_t>(g * (1.0f - k) + 170.0f * k);
                    b = static_cast<uint32_t>(b * (1.0f - k) + 90.0f * k);
                }
            }

            if ((y & 3) == 0) {
                r = (r * 7) / 8;
                g = (g * 7) / 8;
                b = (b * 7) / 8;
            }
            base.set(x, y, rgb(std::min(255u, r), std::min(255u, g),
                               std::min(255u, b)));
        }
    }
}

template <typename Backend>
inline void tileveil_overlay_screen(Backend& p, Frame& out,
                                const Frame* base_in = nullptr,
                                const TileVeilOverlayState& st =
                                    TileVeilOverlayState{},
                                bool hi_pal = false) {
    Frame base;
    if (base_in && base_in->width() == kOverlayW &&
        base_in->height() == kOverlayH)
        base = *base_in;
    else
        tileveil_make_overlay_base(base);
    tileveil_begin_update(p);
    if (!st.overlay_on) {
        out = base;
        return;
    }

    ui_t ui;
    ui_kit_t kit;
    ui_theme_t theme;
    if (!tileveil_ui_init(p, UI_MODE_OVERLAY16, kOverlayW, kOverlayH,
                      ui, kit, theme))
        return;

    const int layer = 0;
    if (hi_pal) {
        ui_bg_palette_bank(&ui, layer, 2);
        ui_sprite_palette_bank(&ui, 1);
    }
    auto text16 = [&](int tx, int ty, const char* s, int pal) {
        ui_text(&ui, layer, tx, ty, s, &kit, left_style(pal));
    };

    // Panel A: top-left title / capability card.
    ui_panel(&ui, layer, 1, 1, 22, 5, &kit, 1);
    text16(2, 2, "TILEVEIL", 3);
    text16(2, 3, "16X16 TILES", 1);
    text16(2, 4, "MOSTLY TRANSPARENT", 4);

    // Panel B: top-right live-video status card.
    ui_panel(&ui, layer, 26, 1, 38, 9, &kit, 1);
    text16(27, 2, "LIVE VIDEO", 3);
    text16(27, 3, "1080P READY", 5);
    text16(27, 4, "CH1 1.00V", 1);
    text16(27, 5, "TRIG AUTO", 1);
    text16(27, 6, "FPS 60", 1);
    text16(27, 7, st.overlay_on ? "OVERLAY ON" : "OVERLAY OFF", 6);
    text16(27, 8, "SIGNAL OK", 5);

    // Panel C: bottom-left interactive controls; selected row + cursor.
    const int sel = tileveil_wrap(st.selected, 3);
    ui_panel(&ui, layer, 1, 21, 16, 28, &kit, 1);
    text16(2, 22, "CONTROLS", 3);
    ui_fill(&ui, layer, 2, 23 + sel, 15, 23 + sel, kit.panel[4], 2);
    text16(3, 23, st.overlay_on ? "OVERLAY ON" : "OVERLAY OFF",
           sel == 0 ? 2 : 1);
    text16(3, 24, st.cursor_on ? "CURSOR ON" : "CURSOR OFF",
           sel == 1 ? 2 : 1);
    text16(3, 25, st.cross_on ? "CROSS ON" : "CROSS OFF",
           sel == 2 ? 2 : 1);
    text16(3, 26, "WASD MOVE", 4);
    text16(3, 27, "F3 BACK", 4);

    // Panel D: bottom-right readout card.
    ui_panel(&ui, layer, 24, 22, 38, 28, &kit, 1);
    text16(25, 23, "READOUT", 3);
    text16(25, 24, "FREQ 1.000KHZ", 1);
    text16(25, 25, "VPP 3.30V", 1);
    text16(25, 26, "DUTY 50.0%", 1);
    text16(25, 27, "SIGNAL OK", 5);

    if (st.cursor_on)
        ui_sprite_set(&ui, 0, 32, 368 + sel * 16, kit.spr_cursor, 8,
                      UI_SPR_SIZE16);
    if (st.cross_on)
        ui_sprite_set(&ui, 1, st.cross_x, st.cross_y, kit.spr_marker, 10,
                      UI_SPR_SIZE16);
    ui_enable_overlay(&ui);
    p.render_overlay_frame(base, out);
}

// ---------------------------------------------------------------------------
// Convenience dispatch used by the demo app and screenshot test
// ---------------------------------------------------------------------------
inline const char* tileveil_screen_name(TileVeilScreen s) {
    switch (s) {
        case TileVeilScreen::Menu: return "menu";
        case TileVeilScreen::Measure: return "measure";
        case TileVeilScreen::Sprites: return "sprites";
        case TileVeilScreen::Overlay: return "overlay";
    }
    return "screen";
}

template <typename Backend>
inline void render_tileveil_screen_with(Backend& p, TileVeilScreen s, Frame& out,
                                    const TileVeilState& st = TileVeilState{}) {
    switch (s) {
        case TileVeilScreen::Menu:
            tileveil_menu_screen(p, st.menu, st.hi_pal);
            p.render_frame(out);
            break;
        case TileVeilScreen::Measure:
            tileveil_measure_screen(p, st.measure, st.hi_pal);
            p.render_frame(out);
            break;
        case TileVeilScreen::Sprites:
            tileveil_sprites_screen(p, st.sprites, st.hi_pal);
            p.render_frame(out);
            break;
        case TileVeilScreen::Overlay:
            tileveil_overlay_screen(p, out, nullptr, st.overlay, st.hi_pal);
            break;
    }
}

inline void render_tileveil_screen(TileVeilScreen s, Frame& out,
                               const TileVeilState& st = TileVeilState{}) {
    TileVeil p;
    render_tileveil_screen_with(p, s, out, st);
}

}  // namespace demo
}  // namespace tileveil
