#pragma once

// ui_toolkit.h — small tile-native C11 UI toolkit targeting TileVeil.
//
// The toolkit does not own a framebuffer.  Widgets/drawing calls emit TileVeil
// tilemap entries, pattern tiles, palette entries, and OAM writes through the
// ui_backend_t register callback.  See toolkit/README.md for the design
// and resource budgets.
//
// C++ callers can use the thin ui_toolkit.hpp wrapper or call this C API
// directly.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UI_TOOLKIT_VERSION_MAJOR 0
#define UI_TOOLKIT_VERSION_MINOR 1

#define UI_MAX_LAYERS   2
#define UI_MAX_SPRITES  32

#ifndef UI_PATTERN_BYTES_DEFAULT
#define UI_PATTERN_BYTES_DEFAULT 8192
#endif
#ifndef UI_MAP_ENTRIES_DEFAULT
#define UI_MAP_ENTRIES_DEFAULT 8192
#endif

// Packed palette color: 0xAARRGGBB.
typedef uint32_t ui_color_t;

static inline ui_color_t ui_rgb(uint8_t r, uint8_t g, uint8_t b) {
    return 0xFF000000u | ((uint32_t)r << 16) |
           ((uint32_t)g << 8) | (uint32_t)b;
}

static inline ui_color_t ui_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) |
           ((uint32_t)g << 8) | (uint32_t)b;
}

typedef enum {
    UI_OK = 0,
    UI_ERR_ARG = -1,
    UI_ERR_NOT_READY = -2,
    UI_ERR_TILE_FULL = -3,
    UI_ERR_MAP_FULL = -4,
    UI_ERR_SPRITE_FULL = -5,
    UI_ERR_BACKEND = -6,
} ui_result_t;

typedef enum {
    UI_MODE_2X4BPP = 0,    // TileVeil EXT mode 9: 8x8 4bpp, two layers
    UI_MODE_1X8BPP = 1,    // TileVeil EXT mode 11: 8x8 8bpp, one layer
    UI_MODE_OVERLAY16 = 2, // TileVeil EXT mode 10: 16x16 4bpp sparse overlay
} ui_mode_t;

typedef enum {
    UI_ALIGN_LEFT = 0,
    UI_ALIGN_CENTER = 1,
    UI_ALIGN_RIGHT = 2,
} ui_align_t;

typedef void (*ui_write_fn)(void *ctx, uint32_t offset, uint32_t value);
typedef void (*ui_commit_fn)(void *ctx);
typedef uint8_t (*ui_pixel_fn)(int x, int y, void *user);

typedef struct {
    void *ctx;
    ui_write_fn write;
    ui_commit_fn commit;
} ui_backend_t;

typedef struct {
    int width;
    int height;
    int pattern_bytes;
    int map_entries;
    int sprite_pattern_bytes;
    int map_base[UI_MAX_LAYERS];
    int map_w[UI_MAX_LAYERS];
    int map_h[UI_MAX_LAYERS];
    int stride[UI_MAX_LAYERS];
    int clear_map;
} ui_config_t;

// Tilemap entry flags (matching TileVeil map entry bits).
enum {
    UI_TILE_HFLIP = 1u << 14,
    UI_TILE_VFLIP = 1u << 15,
    UI_TILE_PRIO  = 1u << 13,
};

// OAM attributes (matching TileVeil OAM_ATTR bits; enable/palette handled by
// ui_sprite_set).
enum {
    UI_SPR_HFLIP  = 1u << 1,
    UI_SPR_VFLIP  = 1u << 2,
    UI_SPR_SIZE16 = 1u << 3,
    UI_SPR_BEHIND = 1u << 8,
};

typedef struct {
    ui_mode_t mode;
    ui_config_t cfg;
    ui_backend_t backend;

    int tile_px;          // 8 or 16
    int tile_depth;       // 4 or 8 bits per pixel
    int subtile_bytes;    // 8x8 subtile bytes: 32 (4bpp) or 64 (8bpp)

    int bg_next_tile;     // next BG tile/subtile code
    int bg_tile_limit;    // exclusive limit of BG pattern subtiles
    int sprite_base_byte; // byte offset of 4bpp sprite pattern area
    int sprite_next_tile; // next relative 8x8 sprite subtile
    int sprite_tile_limit;// exclusive relative 8x8 subtile limit

    int last_error;
    int ready;
} ui_t;

// ---------------------------------------------------------------------------
// Initialization / configuration
// ---------------------------------------------------------------------------
void ui_config_init(ui_config_t *cfg, ui_mode_t mode, int width, int height);
int  ui_init(ui_t *ui, ui_mode_t mode, const ui_config_t *cfg,
             ui_backend_t backend);
int  ui_last_error(const ui_t *ui);
void ui_commit(ui_t *ui);

// ---------------------------------------------------------------------------
// Low-level resource/drawing API
// ---------------------------------------------------------------------------
int  ui_tile_alloc(ui_t *ui, int width, int height);
int  ui_tile_write(ui_t *ui, int tile_code, int width, int height,
                   ui_pixel_fn fn, void *user);
int  ui_tile_create(ui_t *ui, int width, int height, ui_pixel_fn fn, void *user);

// Returns a relative sprite subtile code (>= 0), or a negative ui_result_t.
int  ui_sprite_tile_create(ui_t *ui, int width, int height,
                           ui_pixel_fn fn, void *user);

void ui_palette_set(ui_t *ui, int index, ui_color_t color);
void ui_palette_set_bank(ui_t *ui, int bank, const ui_color_t *colors, int count);
int  ui_bg_palette_bank(ui_t *ui, int layer, int bank);
int  ui_sprite_palette_bank(ui_t *ui, int bank);

int  ui_map_put(ui_t *ui, int layer, int tx, int ty, int tile, int pal,
                unsigned flags);
int  ui_map_fill(ui_t *ui, int layer, int x0, int y0, int x1, int y1,
                 int tile, int pal, unsigned flags);
int  ui_map_clear(ui_t *ui, int layer);

void ui_sprites_clear(ui_t *ui);
int  ui_sprite_set(ui_t *ui, int slot, int x, int y, int tile, int pal,
                   unsigned flags);

int  ui_enable_generate(ui_t *ui);
int  ui_enable_overlay(ui_t *ui);

// ---------------------------------------------------------------------------
// Theme, default tile kits and widgets
// ---------------------------------------------------------------------------
typedef struct {
    ui_color_t backdrop;
    ui_color_t bg;
    ui_color_t panel;
    ui_color_t border;
    ui_color_t dark;
    ui_color_t text;
    ui_color_t muted;
    ui_color_t accent;
    ui_color_t accent_bright;
    ui_color_t amber;
    ui_color_t green;
    ui_color_t red;
    ui_color_t track;
    ui_color_t subpanel;
    ui_color_t white;
    ui_color_t violet;
    ui_color_t select_bg;
    ui_color_t select_bright;
    ui_color_t select_border;
    ui_color_t select_muted;
    ui_color_t select_accent;
    ui_color_t deep_select;
    ui_color_t graph_bg;
    ui_color_t graph_grid;
    ui_color_t graph_grid_major;
    ui_color_t graph_glow;
} ui_theme_t;

typedef struct {
    int tile_px;
    int cols;
    int rows;

    int bg;
    int surface;
    int surface_line;
    int panel[9];         // TL, T, TR, L, C, R, BL, B, BR
    int divider;
    int dark;
    int checker;

    int bar_l[9];         // 4bpp partial bar tiles (fill width k = 0..8)
    int bar_r[9];
    int bar_fill;         // 8bpp solid fill/track tiles, -1 when unused
    int bar_track;

    int radio_off;
    int radio_on;
    int check_off;
    int check_on;
    int arrow_l;
    int arrow_r;
    int led_on;
    int led_off;

    int glyph_base;
    int glyph_stride;     // 1 for 8x8 tiles, 4 for 16x16 tiles
    const char *glyph_chars;
    int glyph_count;
    int glyph_accent_base; // -1 when accent uses the normal glyph set
    const char *glyph_accent_chars;
    int glyph_accent_count;

    int graph_bg;

    int spr_cursor;       // relative 4bpp sprite tile codes
    int spr_marker;
    int spr_icon16;
    int spr_swatch;       // 8x8 15-color palette swatch (4bpp modes)
} ui_kit_t;

typedef struct {
    int palette;          // 4bpp map palette bank (ecosystem default 1..7)
    ui_align_t align;     // tx is left, center, or inclusive right anchor
    int accent;           // use accent glyph set when available
} ui_text_style_t;

void ui_theme_default(ui_theme_t *theme);
int  ui_kit_init(ui_t *ui, ui_kit_t *kit, const ui_theme_t *theme);

int  ui_fill(ui_t *ui, int layer, int x0, int y0, int x1, int y1,
             int tile, int pal);
int  ui_panel(ui_t *ui, int layer, int x0, int y0, int x1, int y1,
              const ui_kit_t *kit, int pal);
int  ui_bar(ui_t *ui, int layer, int x0, int ty, int cells, int fill_px,
            const ui_kit_t *kit, int pal);
int  ui_text(ui_t *ui, int layer, int tx, int ty, const char *s,
             const ui_kit_t *kit, ui_text_style_t style);
int  ui_softkeys(ui_t *ui, int chrome_layer, int content_layer,
                 const ui_kit_t *kit, const char *k1, const char *k2,
                 const char *k3);

static inline ui_text_style_t ui_text_style(int palette, ui_align_t align,
                                            int accent) {
    ui_text_style_t s;
    s.palette = palette;
    s.align = align;
    s.accent = accent;
    return s;
}

#ifdef __cplusplus
}  // extern "C"
#endif
