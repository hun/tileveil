#pragma once

// Optional header-only C++ convenience wrapper for ui_toolkit.h.

#include "ui_toolkit.h"

namespace ui {

using Color = ui_color_t;
using Mode = ui_mode_t;
using Align = ui_align_t;

inline Color rgb(uint8_t r, uint8_t g, uint8_t b) { return ui_rgb(r, g, b); }
inline Color rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return ui_rgba(r, g, b, a);
}

inline ui_text_style_t left(int palette, bool accent = false) {
    return ui_text_style_t{palette, UI_ALIGN_LEFT, accent ? 1 : 0};
}
inline ui_text_style_t right(int palette, bool accent = false) {
    return ui_text_style_t{palette, UI_ALIGN_RIGHT, accent ? 1 : 0};
}
inline ui_text_style_t center(int palette, bool accent = false) {
    return ui_text_style_t{palette, UI_ALIGN_CENTER, accent ? 1 : 0};
}

class Context {
public:
    Context() = default;

    int init(Mode mode, int width, int height, ui_backend_t backend,
             const ui_config_t *cfg = nullptr) {
        ui_config_t local;
        if (!cfg) {
            ui_config_init(&local, mode, width, height);
            cfg = &local;
        }
        return ui_init(&ctx_, mode, cfg, backend);
    }

    int init_kit(const ui_theme_t *theme = nullptr) {
        return ui_kit_init(&ctx_, &kit_, theme);
    }

    int enable_generate() { return ui_enable_generate(&ctx_); }
    int enable_overlay() { return ui_enable_overlay(&ctx_); }
    int commit() { ui_commit(&ctx_); return UI_OK; }

    int fill(int layer, int x0, int y0, int x1, int y1, int tile, int pal) {
        return ui_fill(&ctx_, layer, x0, y0, x1, y1, tile, pal);
    }
    int panel(int layer, int x0, int y0, int x1, int y1, int pal) {
        return ui_panel(&ctx_, layer, x0, y0, x1, y1, &kit_, pal);
    }
    int bar(int layer, int x0, int ty, int cells, int fill_px, int pal) {
        return ui_bar(&ctx_, layer, x0, ty, cells, fill_px, &kit_, pal);
    }
    int text(int layer, int tx, int ty, const char *s,
             ui_text_style_t style) {
        return ui_text(&ctx_, layer, tx, ty, s, &kit_, style);
    }
    int softkeys(int chrome_layer, int content_layer, const char *k1,
                 const char *k2, const char *k3) {
        return ui_softkeys(&ctx_, chrome_layer, content_layer, &kit_, k1, k2,
                           k3);
    }
    int sprite(int slot, int x, int y, int tile, int pal, unsigned flags) {
        return ui_sprite_set(&ctx_, slot, x, y, tile, pal, flags);
    }

    template <typename F>
    int tile_create(int w, int h, F fn) {
        return ui_tile_create(&ctx_, w, h, trampoline<F>, &fn);
    }

    template <typename F>
    int sprite_tile_create(int w, int h, F fn) {
        return ui_sprite_tile_create(&ctx_, w, h, trampoline<F>, &fn);
    }

    int palette(int index, Color color) {
        ui_palette_set(&ctx_, index, color);
        return UI_OK;
    }
    int bg_palette_bank(int layer, int bank) {
        return ui_bg_palette_bank(&ctx_, layer, bank);
    }
    int sprite_palette_bank(int bank) {
        return ui_sprite_palette_bank(&ctx_, bank);
    }

    ui_t &core() { return ctx_; }
    const ui_t &core() const { return ctx_; }
    ui_kit_t &kit() { return kit_; }
    const ui_kit_t &kit() const { return kit_; }
    int error() const { return ui_last_error(&ctx_); }

private:
    template <typename F>
    static uint8_t trampoline(int x, int y, void *user) {
        return static_cast<uint8_t>((*static_cast<F *>(user))(x, y));
    }

    ui_t ctx_{};
    ui_kit_t kit_{};
};

}  // namespace ui
