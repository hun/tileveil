#include "ui_toolkit.h"

#include <string.h>

// TileVeil register/aperture offsets (kept in sync with tileveil_regmap.hpp).
enum {
    R_ID          = 0x00,
    R_CTRL        = 0x04,
    R_GEOM_W      = 0x0C,
    R_GEOM_H      = 0x10,
    R_BG_ENABLE   = 0x14,
    R_SPR_CTRL    = 0x18,
    R_SPR_PATBASE = 0x1C,
    R_BG_BASE     = 0x20,
    R_BG_STRIDE   = 0x20,
    R_BG_MAP_BASE = 0x00,
    R_BG_PAT_BASE = 0x04,
    R_BG_SCROLL_X = 0x08,
    R_BG_SCROLL_Y = 0x0C,
    R_BG_MAP_W    = 0x10,
    R_BG_MAP_H    = 0x14,
    R_BG_STRIDE_R = 0x18,
    R_BG_ALPHA    = 0x1C,
    R_CLUT_WR     = 0x100,
    R_CLUT_DATA   = 0x104,
    R_MAP_WR      = 0x200,
    R_MAP_DATA    = 0x204,
    R_PAT_WR      = 0x300,
    R_PAT_DATA    = 0x304,
    R_OAM_WR      = 0x400,
    R_OAM_DATA    = 0x404,
    R_OAM_ATTR_WR = 0x408,
    R_OAM_ATTR_D  = 0x40C,
};

enum {
    CTRL_ENABLE   = 1u << 0,
    CTRL_OVERLAY  = 1u << 1,
    CTRL_BYPASS   = 1u << 2,
    CTRL_MODE_SHF = 4,
    MODE9         = 1u,
    MODE10        = 2u,
    MODE11        = 3u,
    BG_EN0        = 1u << 0,
    BG_EN1        = 1u << 1,
    SPR_ATTR_EN   = 1u << 0,
};

static const char kChars[] =
    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ .:/-+%()<>!?=*_";
static const char kMeasureChars[] =
    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ .:/-+%";
static const char kAccentChars[] = "LITEMASUR";

static const uint8_t kFont5x7[36][7] = {
    {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110}, // 0
    {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}, // 1
    {0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111}, // 2
    {0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110}, // 3
    {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010}, // 4
    {0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110}, // 5
    {0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110}, // 6
    {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000}, // 7
    {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110}, // 8
    {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100}, // 9
    {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}, // A
    {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110}, // B
    {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110}, // C
    {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}, // D
    {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111}, // E
    {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000}, // F
    {0b01110, 0b10001, 0b10000, 0b10111, 0b10001, 0b10001, 0b01110}, // G
    {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}, // H
    {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}, // I
    {0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100}, // J
    {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001}, // K
    {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111}, // L
    {0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001}, // M
    {0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001}, // N
    {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}, // O
    {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}, // P
    {0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101}, // Q
    {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001}, // R
    {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110}, // S
    {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}, // T
    {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}, // U
    {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100}, // V
    {0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001}, // W
    {0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001}, // X
    {0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100}, // Y
    {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111}, // Z
};

static int font_glyph_index(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'A' && ch <= 'Z') return 10 + (ch - 'A');
    return -1;
}

static int font_rows(char ch, uint8_t rows[7]) {
    int i;
    for (i = 0; i < 7; ++i) rows[i] = 0;
    const int alnum = font_glyph_index(ch);
    if (alnum >= 0) {
        for (i = 0; i < 7; ++i) rows[i] = kFont5x7[alnum][i];
        return 1;
    }
    static const uint8_t kDot[7]    = {0, 0, 0, 0, 0, 0b00110, 0b00110};
    static const uint8_t kColon[7]  = {0, 0b00110, 0b00110, 0, 0b00110, 0b00110, 0};
    static const uint8_t kSlash[7]  = {0b00001, 0b00001, 0b00010, 0b00100,
                                       0b01000, 0b10000, 0b10000};
    static const uint8_t kDash[7]   = {0, 0, 0, 0b01110, 0, 0, 0};
    static const uint8_t kPlus[7]   = {0, 0b00100, 0b00100, 0b11111,
                                       0b00100, 0b00100, 0};
    static const uint8_t kPct[7]    = {0b11001, 0b11001, 0b00010, 0b00100,
                                       0b01000, 0b10011, 0b10011};
    static const uint8_t kLParen[7] = {0b00010, 0b00100, 0b01000, 0b01000,
                                       0b01000, 0b00100, 0b00010};
    static const uint8_t kRParen[7] = {0b01000, 0b00100, 0b00010, 0b00010,
                                       0b00010, 0b00100, 0b01000};
    static const uint8_t kLT[7]     = {0b00010, 0b00100, 0b01000, 0b10000,
                                       0b01000, 0b00100, 0b00010};
    static const uint8_t kGT[7]     = {0b01000, 0b00100, 0b00010, 0b00001,
                                       0b00010, 0b00100, 0b01000};
    static const uint8_t kBang[7]   = {0b00100, 0b00100, 0b00100, 0b00100,
                                       0b00100, 0, 0b00100};
    static const uint8_t kQuest[7]  = {0b01110, 0b10001, 0b00001, 0b00010,
                                       0b00100, 0, 0b00100};
    static const uint8_t kEq[7]     = {0, 0b11111, 0, 0b11111, 0, 0, 0};
    static const uint8_t kStar[7]   = {0, 0b10101, 0b01110, 0b11111,
                                       0b01110, 0b10101, 0};
    static const uint8_t kUnder[7]  = {0, 0, 0, 0, 0, 0, 0b11111};
    switch (ch) {
        case ' ': return 1;
        case '.': memcpy(rows, kDot, 7); return 1;
        case ':': memcpy(rows, kColon, 7); return 1;
        case '/': memcpy(rows, kSlash, 7); return 1;
        case '-': memcpy(rows, kDash, 7); return 1;
        case '+': memcpy(rows, kPlus, 7); return 1;
        case '%': memcpy(rows, kPct, 7); return 1;
        case '(': memcpy(rows, kLParen, 7); return 1;
        case ')': memcpy(rows, kRParen, 7); return 1;
        case '<': memcpy(rows, kLT, 7); return 1;
        case '>': memcpy(rows, kGT, 7); return 1;
        case '!': memcpy(rows, kBang, 7); return 1;
        case '?': memcpy(rows, kQuest, 7); return 1;
        case '=': memcpy(rows, kEq, 7); return 1;
        case '*': memcpy(rows, kStar, 7); return 1;
        case '_': memcpy(rows, kUnder, 7); return 1;
        default: return 0;
    }
}

// ---------------------------------------------------------------------------
// Backend helpers
// ---------------------------------------------------------------------------
static void ui_write(ui_t *ui, uint32_t off, uint32_t value) {
    if (ui && ui->backend.write) ui->backend.write(ui->backend.ctx, off, value);
}

static int ui_fail(ui_t *ui, int err) {
    if (ui) ui->last_error = err;
    return err;
}

int ui_last_error(const ui_t *ui) {
    return ui ? ui->last_error : UI_ERR_ARG;
}

static void write_pal(ui_t *ui, int index, ui_color_t color) {
    ui_write(ui, R_CLUT_WR, (uint32_t)index);
    ui_write(ui, R_CLUT_DATA, color);
}

static void write_pattern_bytes(ui_t *ui, int addr, const uint8_t *bytes,
                                int count) {
    int i;
    ui_write(ui, R_PAT_WR, (uint32_t)addr);
    for (i = 0; i < count; ++i) ui_write(ui, R_PAT_DATA, bytes[i]);
}

static void zero_pattern(ui_t *ui, int subtiles) {
    uint8_t zero[64];
    int s;
    memset(zero, 0, sizeof(zero));
    for (s = 0; s < subtiles; ++s)
        write_pattern_bytes(ui, s * ui->subtile_bytes, zero,
                            ui->subtile_bytes);
}

static uint32_t tile_bytes_for_depth(int depth) {
    return (depth == 4) ? 32u : 64u;
}

static int mode_tile_size(ui_mode_t mode) {
    return (mode == UI_MODE_OVERLAY16) ? 16 : 8;
}

static int mode_depth(ui_mode_t mode) {
    return (mode == UI_MODE_1X8BPP) ? 8 : 4;
}

// ---------------------------------------------------------------------------
// Config / init
// ---------------------------------------------------------------------------
void ui_config_init(ui_config_t *cfg, ui_mode_t mode, int width, int height) {
    const int tile_px = mode_tile_size(mode);
    const int cols = (width + tile_px - 1) / tile_px;
    const int rows = (height + tile_px - 1) / tile_px;
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->width = width;
    cfg->height = height;
    cfg->pattern_bytes = UI_PATTERN_BYTES_DEFAULT;
    cfg->map_entries = UI_MAP_ENTRIES_DEFAULT;
    // Clear configured map regions on init: on persistent hardware RAM the
    // previous screen's entries must not show through transparent cells.
    cfg->clear_map = 1;
    if (mode == UI_MODE_2X4BPP) {
        cfg->map_w[0] = cols;
        cfg->map_h[0] = rows;
        cfg->map_base[0] = cols * rows;
        cfg->stride[0] = cols;
        cfg->map_w[1] = cols;
        cfg->map_h[1] = rows;
        cfg->map_base[1] = 0;
        cfg->stride[1] = cols;
        cfg->sprite_pattern_bytes = 2048;
    } else if (mode == UI_MODE_1X8BPP) {
        cfg->map_w[0] = cols;
        cfg->map_h[0] = rows;
        cfg->map_base[0] = 0;
        cfg->stride[0] = cols;
        cfg->sprite_pattern_bytes = 192;
    } else {
        cfg->map_w[0] = cols;
        cfg->map_h[0] = rows;
        cfg->map_base[0] = 0;
        cfg->stride[0] = cols;
        cfg->sprite_pattern_bytes = 256;
    }
}

int ui_init(ui_t *ui, ui_mode_t mode, const ui_config_t *cfg,
            ui_backend_t backend) {
    int l;
    if (!ui || !cfg || !backend.write) return UI_ERR_ARG;
    memset(ui, 0, sizeof(*ui));
    ui->mode = mode;
    ui->cfg = *cfg;
    ui->backend = backend;
    ui->tile_px = mode_tile_size(mode);
    ui->tile_depth = mode_depth(mode);
    ui->subtile_bytes = (int)tile_bytes_for_depth(ui->tile_depth);
    ui->last_error = UI_OK;
    ui->ready = 1;

    if (cfg->width <= 0 || cfg->height <= 0 ||
        cfg->pattern_bytes <= 0 || cfg->map_entries <= 0 ||
        cfg->sprite_pattern_bytes < 0 ||
        cfg->sprite_pattern_bytes >= cfg->pattern_bytes) {
        return ui_fail(ui, UI_ERR_ARG);
    }

    if (ui->tile_depth != 4 && ui->tile_depth != 8) {
        return ui_fail(ui, UI_ERR_ARG);
    }
    for (l = 0; l < UI_MAX_LAYERS; ++l) {
        if (cfg->map_w[l] > 0 || cfg->map_h[l] > 0) {
            const int stride = cfg->stride[l] > 0 ? cfg->stride[l]
                                                   : cfg->map_w[l];
            if (cfg->map_base[l] < 0 || cfg->map_w[l] <= 0 ||
                cfg->map_h[l] <= 0 || stride < cfg->map_w[l] ||
                cfg->map_base[l] + cfg->map_h[l] * stride >
                    cfg->map_entries) {
                return ui_fail(ui, UI_ERR_MAP_FULL);
            }
        }
    }

    ui->bg_next_tile = (ui->tile_px == 16) ? 4 : 1;
    ui->sprite_base_byte = cfg->pattern_bytes - cfg->sprite_pattern_bytes;
    ui->bg_tile_limit = ui->sprite_base_byte / ui->subtile_bytes;
    ui->sprite_next_tile = 0;
    ui->sprite_tile_limit = cfg->sprite_pattern_bytes / 32;

    if (cfg->clear_map) {
        for (l = 0; l < UI_MAX_LAYERS; ++l) {
            if (cfg->map_w[l] > 0 && cfg->map_h[l] > 0) {
                if (ui_map_clear(ui, l) != UI_OK) return ui->last_error;
            }
        }
    }
    return UI_OK;
}

void ui_commit(ui_t *ui) {
    if (ui && ui->backend.commit) ui->backend.commit(ui->backend.ctx);
}

// ---------------------------------------------------------------------------
// Pattern allocation / tile writing
// ---------------------------------------------------------------------------
int ui_tile_alloc(ui_t *ui, int width, int height) {
    int count;
    if (!ui || !ui->ready) return 0;
    if (width == 8 && height == 8) {
        count = 1;
    } else if (width == 16 && height == 16 && ui->tile_px == 16 &&
               ui->tile_depth == 4) {
        count = 4;
    } else {
        ui_fail(ui, UI_ERR_ARG);
        return 0;
    }
    if (count == 4) {
        // 16x16 TileVeil tiles derive their subtiles from an aligned base code.
        ui->bg_next_tile = (ui->bg_next_tile + 3) & ~3;
    }
    if (ui->bg_next_tile + count > ui->bg_tile_limit) {
        ui_fail(ui, UI_ERR_TILE_FULL);
        return 0;
    }
    const int code = ui->bg_next_tile;
    ui->bg_next_tile += count;
    ui->last_error = UI_OK;
    return code;
}

int ui_tile_write(ui_t *ui, int tile_code, int width, int height,
                  ui_pixel_fn fn, void *user) {
    int sx_count, sy_count, sx, sy;
    if (!ui || !ui->ready || !fn || tile_code < 0) return UI_ERR_ARG;
    if (width == 8 && height == 8) {
        sx_count = 1;
        sy_count = 1;
    } else if (width == 16 && height == 16 && ui->tile_px == 16 &&
               ui->tile_depth == 4) {
        sx_count = 2;
        sy_count = 2;
    } else {
        return ui_fail(ui, UI_ERR_ARG);
    }
    if (tile_code + sx_count * sy_count > ui->bg_tile_limit) {
        return ui_fail(ui, UI_ERR_TILE_FULL);
    }

    for (sy = 0; sy < sy_count; ++sy) {
        for (sx = 0; sx < sx_count; ++sx) {
            uint8_t buf[64];
            int x, y;
            memset(buf, 0, sizeof(buf));
            for (y = 0; y < 8; ++y) {
                for (x = 0; x < 8; ++x) {
                    uint8_t p = (uint8_t)fn(sx * 8 + x, sy * 8 + y, user);
                    if (ui->tile_depth == 4) {
                        p &= 0x0Fu;
                        const int bi = y * 4 + (x >> 1);
                        if ((x & 1) == 0) buf[bi] |= (uint8_t)(p << 4);
                        else buf[bi] |= p;
                    } else {
                        buf[y * 8 + x] = p;
                    }
                }
            }
            int subtile = tile_code;
            if (width == 16) subtile = (tile_code & ~3) + sy * 2 + sx;
            write_pattern_bytes(ui, subtile * ui->subtile_bytes, buf,
                                ui->subtile_bytes);
        }
    }
    ui->last_error = UI_OK;
    return UI_OK;
}

int ui_tile_create(ui_t *ui, int width, int height, ui_pixel_fn fn,
                   void *user) {
    const int code = ui_tile_alloc(ui, width, height);
    if (code == 0) return 0;
    if (ui_tile_write(ui, code, width, height, fn, user) != UI_OK) return 0;
    return code;
}

int ui_sprite_tile_create(ui_t *ui, int width, int height, ui_pixel_fn fn,
                          void *user) {
    int count, sx_count, sy_count, sx, sy;
    if (!ui || !ui->ready || !fn) return 0;
    if (width == 8 && height == 8) {
        count = 1;
        sx_count = 1;
        sy_count = 1;
    } else if (width == 16 && height == 16) {
        count = 4;
        sx_count = 2;
        sy_count = 2;
    } else {
        ui_fail(ui, UI_ERR_ARG);
        return UI_ERR_ARG;
    }
    if (count == 4) ui->sprite_next_tile = (ui->sprite_next_tile + 3) & ~3;
    if (ui->sprite_next_tile + count > ui->sprite_tile_limit) {
        ui_fail(ui, UI_ERR_SPRITE_FULL);
        return UI_ERR_SPRITE_FULL;
    }
    const int code = ui->sprite_next_tile;
    ui->sprite_next_tile += count;
    for (sy = 0; sy < sy_count; ++sy) {
        for (sx = 0; sx < sx_count; ++sx) {
            uint8_t buf[32];
            int x, y;
            memset(buf, 0, sizeof(buf));
            for (y = 0; y < 8; ++y) {
                for (x = 0; x < 8; ++x) {
                    const uint8_t p =
                        (uint8_t)fn(sx * 8 + x, sy * 8 + y, user) & 0x0Fu;
                    const int bi = y * 4 + (x >> 1);
                    if ((x & 1) == 0) buf[bi] |= (uint8_t)(p << 4);
                    else buf[bi] |= p;
                }
            }
            const int subtile = code + sy * 2 + sx;
            const int addr = ui->sprite_base_byte + subtile * 32;
            write_pattern_bytes(ui, addr, buf, 32);
        }
    }
    ui->last_error = UI_OK;
    return code;
}

// ---------------------------------------------------------------------------
// Palette / tilemap / sprites
// ---------------------------------------------------------------------------
void ui_palette_set(ui_t *ui, int index, ui_color_t color) {
    if (!ui || !ui->ready || index < 0 || index >= 512) return;
    write_pal(ui, index, color);
}

void ui_palette_set_bank(ui_t *ui, int bank, const ui_color_t *colors,
                         int count) {
    int i;
    if (!ui || !ui->ready || !colors || bank < 0 || bank >= 32 || count <= 0)
        return;
    if (count > 16) count = 16;
    for (i = 0; i < count; ++i) {
        const int index = bank * 16 + i;
        if (index >= 0 && index < 512) write_pal(ui, index, colors[i]);
    }
}

int ui_bg_palette_bank(ui_t *ui, int layer, int bank) {
    if (!ui || !ui->ready || layer < 0 || layer >= UI_MAX_LAYERS ||
        bank < 0 || bank > 3)
        return UI_ERR_ARG;
    ui_write(ui, R_BG_BASE + (uint32_t)layer * R_BG_STRIDE + R_BG_ALPHA,
             255u | ((uint32_t)bank << 8));
    return UI_OK;
}

int ui_sprite_palette_bank(ui_t *ui, int bank) {
    if (!ui || !ui->ready || bank < 0 || bank > 1) return UI_ERR_ARG;
    ui_write(ui, R_SPR_CTRL, 1u | ((uint32_t)bank << 1));
    return UI_OK;
}

int ui_map_put(ui_t *ui, int layer, int tx, int ty, int tile, int pal,
               unsigned flags) {
    if (!ui || !ui->ready || layer < 0 || layer >= UI_MAX_LAYERS)
        return UI_ERR_ARG;
    const ui_config_t *cfg = &ui->cfg;
    if (cfg->map_w[layer] <= 0 || cfg->map_h[layer] <= 0)
        return UI_ERR_ARG;
    if (tx < 0 || ty < 0 || tx >= cfg->map_w[layer] ||
        ty >= cfg->map_h[layer])
        return UI_ERR_ARG;
    if (ui->tile_px == 16 && (tile & 3) != 0)
        return ui_fail(ui, UI_ERR_ARG);
    const int stride = cfg->stride[layer] > 0 ? cfg->stride[layer]
                                               : cfg->map_w[layer];
    const int addr = cfg->map_base[layer] + ty * stride + tx;
    if (addr < 0 || addr >= cfg->map_entries)
        return ui_fail(ui, UI_ERR_MAP_FULL);
    const uint16_t entry = (uint16_t)((tile & 0x3FF) |
                                      ((pal & 7) << 10) |
                                      (flags & (UI_TILE_PRIO |
                                                UI_TILE_HFLIP |
                                                UI_TILE_VFLIP)));
    ui_write(ui, R_MAP_WR, (uint32_t)addr);
    ui_write(ui, R_MAP_DATA, entry);
    ui->last_error = UI_OK;
    return UI_OK;
}

int ui_map_fill(ui_t *ui, int layer, int x0, int y0, int x1, int y1,
                int tile, int pal, unsigned flags) {
    int x, y;
    if (!ui || !ui->ready) return UI_ERR_ARG;
    for (y = y0; y <= y1; ++y) {
        for (x = x0; x <= x1; ++x) {
            const int r = ui_map_put(ui, layer, x, y, tile, pal, flags);
            if (r != UI_OK) return r;
        }
    }
    return UI_OK;
}

int ui_map_clear(ui_t *ui, int layer) {
    if (!ui || !ui->ready || layer < 0 || layer >= UI_MAX_LAYERS)
        return UI_ERR_ARG;
    const ui_config_t *cfg = &ui->cfg;
    if (cfg->map_w[layer] <= 0 || cfg->map_h[layer] <= 0) return UI_OK;
    return ui_map_fill(ui, layer, 0, 0, cfg->map_w[layer] - 1,
                       cfg->map_h[layer] - 1, 0, 0, 0);
}

void ui_sprites_clear(ui_t *ui) {
    int i;
    if (!ui || !ui->ready) return;
    for (i = 0; i < UI_MAX_SPRITES; ++i) {
        ui_write(ui, R_OAM_ATTR_WR, (uint32_t)i);
        ui_write(ui, R_OAM_ATTR_D, 0);
    }
}

int ui_sprite_set(ui_t *ui, int slot, int x, int y, int tile, int pal,
                  unsigned flags) {
    if (!ui || !ui->ready || slot < 0 || slot >= UI_MAX_SPRITES)
        return UI_ERR_ARG;
    const uint32_t xy = ((uint32_t)(tile & 0xFF) << 24) |
                        (((uint32_t)y & 0xFFFu) << 12) |
                        ((uint32_t)x & 0xFFFu);
    const uint32_t attr = SPR_ATTR_EN | ((uint32_t)(pal & 15) << 4) |
                          (flags & (UI_SPR_HFLIP | UI_SPR_VFLIP |
                                    UI_SPR_SIZE16 | UI_SPR_BEHIND));
    ui_write(ui, R_OAM_WR, (uint32_t)slot);
    ui_write(ui, R_OAM_DATA, xy);
    ui_write(ui, R_OAM_ATTR_WR, (uint32_t)slot);
    ui_write(ui, R_OAM_ATTR_D, attr);
    return UI_OK;
}

static void write_bg_regs(ui_t *ui, int layer) {
    const ui_config_t *cfg = &ui->cfg;
    const uint32_t base = R_BG_BASE + (uint32_t)layer * R_BG_STRIDE;
    const int stride = cfg->stride[layer] > 0 ? cfg->stride[layer]
                                               : cfg->map_w[layer];
    ui_write(ui, base + R_BG_MAP_BASE, (uint32_t)cfg->map_base[layer]);
    ui_write(ui, base + R_BG_PAT_BASE, 0);
    ui_write(ui, base + R_BG_SCROLL_X, 0);
    ui_write(ui, base + R_BG_SCROLL_Y, 0);
    ui_write(ui, base + R_BG_MAP_W, (uint32_t)cfg->map_w[layer]);
    ui_write(ui, base + R_BG_MAP_H, (uint32_t)cfg->map_h[layer]);
    ui_write(ui, base + R_BG_STRIDE_R, (uint32_t)stride);
    ui_write(ui, base + R_BG_ALPHA, 255);
}

int ui_enable_generate(ui_t *ui) {
    uint32_t m;
    if (!ui || !ui->ready) return UI_ERR_ARG;
    if (ui->mode == UI_MODE_2X4BPP) m = MODE9;
    else if (ui->mode == UI_MODE_1X8BPP) m = MODE11;
    else m = MODE10;
    ui_write(ui, R_CTRL, CTRL_ENABLE | (m << CTRL_MODE_SHF));
    ui->last_error = UI_OK;
    return UI_OK;
}

int ui_enable_overlay(ui_t *ui) {
    uint32_t m;
    if (!ui || !ui->ready) return UI_ERR_ARG;
    if (ui->mode == UI_MODE_2X4BPP) m = MODE9;
    else if (ui->mode == UI_MODE_1X8BPP) m = MODE11;
    else m = MODE10;
    ui_write(ui, R_CTRL, CTRL_ENABLE | CTRL_OVERLAY | (m << CTRL_MODE_SHF));
    ui->last_error = UI_OK;
    return UI_OK;
}

// ---------------------------------------------------------------------------
// Default theme
// ---------------------------------------------------------------------------
void ui_theme_default(ui_theme_t *t) {
    if (!t) return;
    t->backdrop      = ui_rgb(8, 12, 18);
    t->bg            = ui_rgb(14, 22, 34);
    t->panel         = ui_rgb(22, 41, 59);
    t->border        = ui_rgb(47, 79, 107);
    t->dark          = ui_rgb(9, 16, 26);
    t->text          = ui_rgb(233, 241, 250);
    t->muted         = ui_rgb(143, 166, 188);
    t->accent        = ui_rgb(63, 208, 232);
    t->accent_bright = ui_rgb(140, 243, 255);
    t->amber         = ui_rgb(242, 184, 75);
    t->green         = ui_rgb(88, 214, 141);
    t->red           = ui_rgb(240, 100, 94);
    t->track         = ui_rgb(34, 57, 77);
    t->subpanel      = ui_rgb(24, 34, 46);
    t->white         = ui_rgb(255, 255, 255);
    t->violet        = ui_rgb(200, 140, 255);
    t->select_bg     = ui_rgb(23, 110, 132);
    t->select_bright = ui_rgb(28, 130, 153);
    t->select_border = ui_rgb(88, 216, 236);
    t->select_muted  = ui_rgb(214, 244, 250);
    t->select_accent = ui_rgb(255, 255, 200);
    t->deep_select   = ui_rgb(14, 74, 89);
    t->graph_bg      = ui_rgb(8, 15, 24);
    t->graph_grid    = ui_rgb(27, 51, 74);
    t->graph_grid_major = ui_rgb(38, 74, 104);
    t->graph_glow    = ui_rgb(24, 96, 112);
}

static ui_color_t with_alpha(ui_color_t c, uint8_t a) {
    return (c & 0x00FFFFFFu) | ((uint32_t)a << 24);
}

// ---------------------------------------------------------------------------
// Tile pixel callbacks used by the default kits
// ---------------------------------------------------------------------------
typedef struct {
    int kind; // 0 TL, 1 T, 2 TR, 3 L, 4 C, 5 R, 6 BL, 7 B, 8 BR
} panel_user_t;

static uint8_t pix_panel(int x, int y, void *user) {
    const panel_user_t *p = (const panel_user_t *)user;
    const int left = (p->kind % 3 == 0);
    const int right = (p->kind % 3 == 2);
    const int top = (p->kind < 3);
    const int bottom = (p->kind >= 6);
    if ((top && y == 0) || (bottom && y == 7) ||
        (left && x == 0) || (right && x == 7))
        return 3;
    return 2;
}

typedef struct {
    int panel; // 1 for 16x16 panel tiles (border thickness 2)
    int kind;
} panel16_user_t;

static uint8_t pix_panel16(int x, int y, void *user) {
    const panel16_user_t *p = (const panel16_user_t *)user;
    const int left = (p->kind % 3 == 0);
    const int right = (p->kind % 3 == 2);
    const int top = (p->kind < 3);
    const int bottom = (p->kind >= 6);
    if ((top && y < 2) || (bottom && y >= 14) ||
        (left && x < 2) || (right && x >= 14))
        return 3;
    return 1;
}

static uint8_t pix_surface_line(int x, int y, void *u) {
    (void)x; (void)u;
    return (uint8_t)(y == 7 ? 3 : 2);
}
static uint8_t pix_divider(int x, int y, void *u) {
    (void)x; (void)u;
    return (uint8_t)(y == 7 ? 3 : 2);
}
static uint8_t pix_solid1(int x, int y, void *u) { (void)x; (void)y; (void)u; return 1; }
static uint8_t pix_solid2(int x, int y, void *u) { (void)x; (void)y; (void)u; return 2; }
static uint8_t pix_dark(int x, int y, void *u) { (void)x; (void)y; (void)u; return 4; }
static uint8_t pix_checker(int x, int y, void *u) {
    (void)u;
    return (uint8_t)(((y / 4 + x / 4) & 1) ? 14 : 2);
}
static uint8_t pix_graph_bg(int x, int y, void *u) {
    (void)u;
    return (uint8_t)((x == 0 || y == 0) ? 17 : 16);
}
static uint8_t pix_bar_fill11(int x, int y, void *u) {
    (void)x; (void)u;
    return (uint8_t)((y >= 2 && y <= 5) ? 10 : 2);
}
static uint8_t pix_bar_track11(int x, int y, void *u) {
    (void)x; (void)u;
    return (uint8_t)((y >= 2 && y <= 5) ? 12 : 2);
}
static uint8_t pix_led4(int x, int y, void *u) {
    (void)u;
    return (uint8_t)((x >= 2 && x <= 5 && y >= 2 && y <= 5) ? 10 : 0);
}
static uint8_t pix_led4_off(int x, int y, void *u) {
    (void)u;
    return (uint8_t)((x >= 2 && x <= 5 && y >= 2 && y <= 5) ? 12 : 0);
}
static uint8_t pix_led11(int x, int y, void *u) {
    (void)u;
    return (uint8_t)((x >= 2 && x <= 5 && y >= 2 && y <= 5) ? 10 : 2);
}
static uint8_t pix_led11_off(int x, int y, void *u) {
    (void)u;
    return (uint8_t)((x >= 2 && x <= 5 && y >= 2 && y <= 5) ? 12 : 2);
}

typedef struct { int k; int right; } bar_user_t;
static uint8_t pix_bar4(int x, int y, void *user) {
    const bar_user_t *b = (const bar_user_t *)user;
    if (y < 2 || y > 5) return 0;
    if (b->right) return (uint8_t)(x >= b->k ? 13 : 12);
    return (uint8_t)(x < b->k ? 13 : 12);
}

static uint8_t pix_radio(int x, int y, void *user) {
    const int on = (int)(uintptr_t)user;
    if (x < 1 || x > 6 || y < 1 || y > 6) return 0;
    if ((y == 1 || y == 6) && (x == 1 || x == 6)) return 0;
    if (y == 1 || y == 6 || x == 1 || x == 6) return 6;
    if (on && x >= 3 && x <= 4 && y >= 3 && y <= 4) return 7;
    return 0;
}
static uint8_t pix_checkbox(int x, int y, void *user) {
    const int on = (int)(uintptr_t)user;
    if (x < 1 || x > 6 || y < 1 || y > 6) return 0;
    if (y == 1 || y == 6 || x == 1 || x == 6) return 6;
    if (on && x >= 2 && x <= 5 && y >= 2 && y <= 5) return 7;
    return 0;
}
static uint8_t pix_arrow(int x, int y, void *user) {
    const int right = (int)(uintptr_t)user;
    if (y < 2 || y > 6 || x < 1 || x > 3) return 0;
    const int half = (y <= 4) ? (y - 2) : (6 - y);
    if (!right) {
        if (x < 3 - half) return 0;
    } else {
        if (x > 1 + half) return 0;
    }
    return 7;
}

typedef struct { uint8_t rows[7]; } glyph_user_t;
static uint8_t pix_glyph4(int x, int y, void *user) {
    const glyph_user_t *g = (const glyph_user_t *)user;
    if (y < 7 && x >= 1 && x <= 5) {
        const int bit = 4 - (x - 1);
        if ((g->rows[y] >> bit) & 1u) return 5;
    }
    return 0;
}
static uint8_t pix_glyph8(int x, int y, void *user) {
    const glyph_user_t *g = (const glyph_user_t *)user;
    if (y < 7 && x >= 1 && x <= 5) {
        const int bit = 4 - (x - 1);
        if ((g->rows[y] >> bit) & 1u) return 5;
    }
    return 2;
}
static uint8_t pix_glyph8_accent(int x, int y, void *user) {
    const glyph_user_t *g = (const glyph_user_t *)user;
    if (y < 7 && x >= 1 && x <= 5) {
        const int bit = 4 - (x - 1);
        if ((g->rows[y] >> bit) & 1u) return 7;
    }
    return 2;
}

typedef struct { uint8_t rows[7]; int scale; } glyph16_user_t;
static uint8_t pix_glyph16(int x, int y, void *user) {
    const glyph16_user_t *g = (const glyph16_user_t *)user;
    if (y >= 1 && y < 15 && x >= 3 && x < 13) {
        const int fr = (y - 1) / 2;
        const int fc = (x - 3) / 2;
        if (fr < 7 && fc < 5) {
            const int bit = 4 - fc;
            if ((g->rows[fr] >> bit) & 1u) return 5;
        }
    }
    return 1;
}

static uint8_t pix_spr_cursor8(int x, int y, void *u) {
    (void)u;
    if (y >= 1 && y <= 7) {
        const int width = (y <= 4) ? (y - 1) : (7 - y);
        if (x >= 1 && x <= 1 + width) return 1;
    }
    return 0;
}
static uint8_t pix_spr_marker8(int x, int y, void *u) {
    (void)u;
    const int d = (y > 3 ? y - 3 : 3 - y) + (x > 3 ? x - 3 : 3 - x);
    if (d <= 1) return 2;
    if (d <= 3) return 1;
    return 0;
}
static uint8_t pix_spr_icon16(int x, int y, void *u) {
    (void)u;
    if ((y == 0 || y == 15) && (x == 0 || x == 15)) return 0;
    if (y == 0 || y == 15 || x == 0 || x == 15) return 3;
    if (y >= 4 && y <= 7 && ((x >= 4 && x <= 6) || (x >= 9 && x <= 11)))
        return 2;
    if (y == 11 && x >= 4 && x <= 11) return 2;
    return 1;
}
static uint8_t pix_spr_marker11(int x, int y, void *u) {
    (void)u;
    if (y == 0 && x >= 1 && x <= 6) return 2;
    if (y == 1 && (x == 2 || x == 5)) return 2;
    if (y >= 2 && y <= 3 && x >= 3 && x <= 4) return 1;
    if (y >= 4 && y <= 5 && x >= 2 && x <= 5) return 1;
    if (y == 6 && (x == 2 || x == 5)) return 1;
    return 0;
}
static uint8_t pix_spr_cursor16(int x, int y, void *u) {
    (void)u;
    if (y >= 3 && y <= 12) {
        const int half = (y <= 7) ? (y - 3) : (12 - y);
        if (x >= 2 && x <= 2 + half) {
            const int edge = (x == 2 + half) || (x == 2) ||
                             (y == 3) || (y == 12);
            return (uint8_t)(edge ? 3 : 1);
        }
    }
    return 0;
}
static uint8_t pix_spr_cross16(int x, int y, void *u) {
    (void)u;
    if ((y >= 7 && y <= 8 && x >= 2 && x <= 13) ||
        (x >= 7 && x <= 8 && y >= 2 && y <= 13))
        return (uint8_t)((y == 7 || x == 7) ? 2 : 1);
    return 0;
}
static uint8_t pix_spr_swatch8(int x, int y, void *u) {
    (void)u;
    const int cell = (x >> 1) + (y >> 1) * 4;
    return (uint8_t)(1 + (cell % 15));
}

static int make_tile4(ui_t *ui, int w, int h, ui_pixel_fn fn, void *user) {
    return ui_tile_create(ui, w, h, fn, user);
}

// ---------------------------------------------------------------------------
// Palette setup helpers
// ---------------------------------------------------------------------------
static void write_group16(ui_t *ui, int bank, const ui_color_t *group) {
    int i;
    for (i = 0; i < 16; ++i) write_pal(ui, bank * 16 + i, group[i]);
}

static ui_color_t mix_rgb(ui_color_t a, ui_color_t b, int pct_b) {
    const int ar = (int)((a >> 16) & 0xFFu);
    const int ag = (int)((a >> 8) & 0xFFu);
    const int ab = (int)(a & 0xFFu);
    const int br = (int)((b >> 16) & 0xFFu);
    const int bg = (int)((b >> 8) & 0xFFu);
    const int bb = (int)(b & 0xFFu);
    return ui_rgb((uint8_t)((ar * (100 - pct_b) + br * pct_b) / 100),
                  (uint8_t)((ag * (100 - pct_b) + bg * pct_b) / 100),
                  (uint8_t)((ab * (100 - pct_b) + bb * pct_b) / 100));
}

static ui_color_t shade_rgb(ui_color_t c, int keep_pct) {
    return mix_rgb(ui_rgba(0, 0, 0, 0), c, keep_pct);
}

static ui_color_t tint_rgb(ui_color_t c, int white_pct) {
    return mix_rgb(c, ui_rgba(255, 255, 255, 255), white_pct);
}

static ui_color_t gradient_at(const ui_color_t *stops, int nstops,
                              int i, int count) {
    int pos, seg, frac;
    if (nstops < 2 || count < 2) return stops[0];
    pos = (i * (nstops - 1) * 100) / (count - 1);
    seg = pos / 100;
    frac = pos % 100;
    if (seg >= nstops - 1) return stops[nstops - 1];
    return mix_rgb(stops[seg], stops[seg + 1], frac);
}

static void write_gradient(ui_t *ui, int start, int count,
                           const ui_color_t *stops, int nstops) {
    int i;
    for (i = 0; i < count; ++i)
        write_pal(ui, start + i, gradient_at(stops, nstops, i, count));
}

static void write_sprite_palette(ui_t *ui, int bank, ui_color_t base,
                                 ui_color_t accent) {
    const ui_color_t white = ui_rgba(255, 255, 255, 255);
    const int b = bank * 16;
    write_pal(ui, b + 0, ui_rgba(0, 0, 0, 255));
    write_pal(ui, b + 1, base);
    write_pal(ui, b + 2, white);
    write_pal(ui, b + 3, shade_rgb(base, 55));
    write_pal(ui, b + 4, accent);
    write_pal(ui, b + 5, shade_rgb(accent, 55));
    write_pal(ui, b + 6, tint_rgb(accent, 75));
    write_pal(ui, b + 7, shade_rgb(base, 78));
    write_pal(ui, b + 8, shade_rgb(base, 62));
    write_pal(ui, b + 9, shade_rgb(base, 45));
    write_pal(ui, b + 10, mix_rgb(base, accent, 25));
    write_pal(ui, b + 11, mix_rgb(base, accent, 50));
    write_pal(ui, b + 12, mix_rgb(base, accent, 75));
    write_pal(ui, b + 13, tint_rgb(base, 35));
    write_pal(ui, b + 14, tint_rgb(accent, 40));
    write_pal(ui, b + 15, white);
}

static void write_lower_sprite_palettes4(ui_t *ui, const ui_theme_t *t) {
    write_sprite_palette(ui, 8, t->accent_bright, t->accent);
    write_sprite_palette(ui, 9, ui_rgb(125, 211, 252), ui_rgb(224, 242, 254));
    write_sprite_palette(ui, 10, t->green, ui_rgb(190, 255, 220));
    write_sprite_palette(ui, 11, ui_rgb(163, 230, 53), ui_rgb(247, 254, 231));
    write_sprite_palette(ui, 12, t->amber, ui_rgb(255, 225, 150));
    write_sprite_palette(ui, 13, ui_rgb(253, 224, 71), ui_rgb(255, 247, 200));
    write_sprite_palette(ui, 14, t->violet, ui_rgb(235, 200, 255));
    write_sprite_palette(ui, 15, ui_rgb(244, 114, 182), ui_rgb(252, 231, 243));
}

static void write_upper_sprite_palettes(ui_t *ui) {
    const struct { ui_color_t base, accent; } hi[8] = {
        { ui_rgb(192, 132, 252), ui_rgb(253, 224, 71) },
        { ui_rgb(74, 222, 128),  ui_rgb(125, 211, 252) },
        { ui_rgb(251, 146, 60),  ui_rgb(255, 228, 160) },
        { ui_rgb(251, 113, 133), ui_rgb(255, 214, 102) },
        { ui_rgb(96, 165, 250),  ui_rgb(186, 230, 253) },
        { ui_rgb(45, 212, 191),  ui_rgb(204, 251, 241) },
        { ui_rgb(250, 204, 21),  ui_rgb(232, 121, 249) },
        { ui_rgb(217, 70, 239),  ui_rgb(244, 212, 255) },
    };
    int i;
    for (i = 0; i < 8; ++i)
        write_sprite_palette(ui, 24 + i, hi[i].base, hi[i].accent);
}

static void setup_pal4(ui_t *ui, const ui_theme_t *t) {
    const ui_color_t black = ui_rgba(0, 0, 0, 255);
    const ui_color_t white = ui_rgba(255, 255, 255, 255);
    const ui_color_t cool_stops[6] = {
        ui_rgb(16, 24, 48),  ui_rgb(24, 72, 112),
        ui_rgb(32, 128, 164), ui_rgb(64, 190, 220),
        ui_rgb(140, 243, 255), ui_rgb(224, 252, 255),
    };
    const ui_color_t thermal_stops[6] = {
        ui_rgb(12, 18, 74),  ui_rgb(32, 86, 196),
        ui_rgb(80, 206, 190), ui_rgb(242, 220, 90),
        ui_rgb(255, 106, 68), ui_rgb(255, 244, 224),
    };
    ui_color_t normal[16], selected[16];
    ui_color_t hi_normal[16] = {
        black, ui_rgb(24, 16, 32), ui_rgb(44, 30, 52),
        ui_rgb(108, 78, 120), ui_rgb(14, 10, 20), ui_rgb(248, 240, 228),
        ui_rgb(180, 154, 176), ui_rgb(255, 172, 92),
        ui_rgb(255, 224, 160), ui_rgb(255, 209, 102),
        ui_rgb(132, 233, 164), ui_rgb(255, 126, 132),
        ui_rgb(66, 48, 80), ui_rgb(255, 172, 92),
        ui_rgb(34, 22, 42), white,
    };
    ui_color_t hi_selected[16] = {
        black, ui_rgb(82, 46, 124), ui_rgb(118, 72, 168),
        ui_rgb(232, 176, 255), ui_rgb(43, 25, 67), white,
        ui_rgb(234, 218, 255), ui_rgb(255, 220, 150),
        ui_rgb(255, 224, 138), ui_rgb(255, 224, 138),
        ui_rgb(200, 255, 220), ui_rgb(255, 208, 204),
        ui_rgb(76, 46, 118), ui_rgb(255, 214, 120),
        ui_rgb(50, 32, 79), white,
    };
    int g, i;

    // Lower half: bank 0 is a cool calibration ramp; banks 1..7 are UI roles.
    write_pal(ui, 0, t->backdrop);
    write_gradient(ui, 1, 15, cool_stops, 6);

    normal[0] = black;
    normal[1] = t->bg;
    normal[2] = t->panel;
    normal[3] = t->border;
    normal[4] = t->dark;
    normal[5] = t->text;
    normal[6] = t->muted;
    normal[7] = t->accent;
    normal[8] = t->accent_bright;
    normal[9] = t->amber;
    normal[10] = t->green;
    normal[11] = t->red;
    normal[12] = t->track;
    normal[13] = t->accent;
    normal[14] = t->subpanel;
    normal[15] = t->white;

    selected[0] = black;
    selected[1] = t->select_bg;
    selected[2] = t->select_bright;
    selected[3] = t->select_border;
    selected[4] = t->deep_select;
    selected[5] = t->white;
    selected[6] = t->select_muted;
    selected[7] = t->select_accent;
    selected[8] = t->select_accent;
    selected[9] = ui_rgb(255, 224, 138);
    selected[10] = ui_rgb(200, 255, 220);
    selected[11] = ui_rgb(255, 208, 204);
    selected[12] = ui_rgb(18, 96, 115);
    selected[13] = t->white;
    selected[14] = ui_rgb(12, 62, 74);
    selected[15] = t->white;

    for (g = 1; g <= 7; ++g) {
        ui_color_t group[16];
        if (g == 2) memcpy(group, selected, sizeof(group));
        else {
            memcpy(group, normal, sizeof(group));
            if (g == 3) group[5] = t->accent;
            else if (g == 4) group[5] = t->muted;
            else if (g == 5) group[5] = t->green;
            else if (g == 6) group[5] = t->amber;
            else if (g == 7) group[5] = t->red;
        }
        for (i = 0; i < 16; ++i) write_pal(ui, g * 16 + i, group[i]);
    }
    write_lower_sprite_palettes4(ui, t);

    // Upper half: bank 16 is a thermal calibration ramp; 17..23 are the
    // ember UI role palettes; 24..31 are eight distinct 16-color sprite ramps.
    write_gradient(ui, 16 * 16, 16, thermal_stops, 6);
    for (g = 1; g <= 7; ++g) {
        ui_color_t group[16];
        if (g == 1) memcpy(group, hi_normal, sizeof(group));
        else if (g == 2) memcpy(group, hi_selected, sizeof(group));
        else {
            memcpy(group, hi_normal, sizeof(group));
            if (g == 3) {
                group[5]  = ui_rgb(255, 212, 128);
                group[7]  = ui_rgb(255, 196, 96);
                group[8]  = ui_rgb(255, 230, 170);
                group[13] = ui_rgb(255, 196, 96);
            } else if (g == 4) {
                group[5] = ui_rgb(186, 178, 214);
            } else if (g == 5) {
                group[5]  = ui_rgb(132, 233, 164);
                group[7]  = ui_rgb(88, 214, 141);
                group[8]  = ui_rgb(190, 255, 220);
                group[10] = ui_rgb(88, 214, 141);
                group[13] = ui_rgb(88, 214, 141);
            } else if (g == 6) {
                group[5]  = ui_rgb(255, 209, 102);
                group[7]  = t->amber;
                group[8]  = ui_rgb(255, 240, 170);
                group[9]  = t->amber;
                group[13] = t->amber;
            } else if (g == 7) {
                group[5]  = ui_rgb(255, 132, 142);
                group[7]  = ui_rgb(240, 100, 94);
                group[8]  = ui_rgb(255, 190, 196);
                group[11] = ui_rgb(240, 100, 94);
                group[13] = ui_rgb(240, 100, 94);
            }
        }
        write_group16(ui, 16 + g, group);
    }
    write_upper_sprite_palettes(ui);
}

static void setup_pal11(ui_t *ui, const ui_theme_t *t) {
    const ui_color_t white = ui_rgba(255, 255, 255, 255);
    const ui_color_t bg[21] = {
        t->backdrop, t->bg, t->panel, t->border, t->dark, t->text,
        t->muted, t->accent, t->accent_bright, t->amber, t->green,
        t->red, t->track, t->accent, t->subpanel, t->white,
        t->graph_bg, t->graph_grid, t->graph_grid_major, t->graph_glow,
        t->accent_bright,
    };
    const ui_color_t bg_hi[32] = {
        ui_rgb(16, 10, 22),  ui_rgb(24, 16, 32),  ui_rgb(44, 30, 52),
        ui_rgb(108, 78, 120), ui_rgb(14, 10, 20), ui_rgb(248, 240, 228),
        ui_rgb(180, 154, 176), ui_rgb(255, 172, 92),
        ui_rgb(255, 224, 160), ui_rgb(255, 209, 102),
        ui_rgb(132, 233, 164), ui_rgb(255, 126, 132),
        ui_rgb(66, 48, 80),  ui_rgb(255, 172, 92),
        ui_rgb(34, 22, 42),  white,
        ui_rgb(12, 8, 18),   ui_rgb(46, 34, 62),  ui_rgb(72, 52, 92),
        ui_rgb(255, 150, 80), ui_rgb(255, 224, 160),
        ui_rgb(28, 18, 36),  ui_rgb(38, 24, 48),  ui_rgb(52, 34, 62),
        ui_rgb(70, 46, 82),  ui_rgb(108, 78, 120),
        ui_rgb(152, 126, 172), ui_rgb(208, 190, 224),
        ui_rgb(255, 188, 112), ui_rgb(255, 224, 160),
        ui_rgb(180, 255, 206), ui_rgb(255, 172, 176),
    };
    const ui_color_t extra_stops[5] = {
        t->dark, t->panel, t->border, t->muted, t->white,
    };
    const ui_color_t dusk_stops[7] = {
        ui_rgb(6, 8, 12),    ui_rgb(24, 32, 44),  ui_rgb(56, 70, 88),
        ui_rgb(104, 120, 140), ui_rgb(168, 180, 194),
        ui_rgb(228, 234, 240), ui_rgb(255, 255, 255),
    };
    const ui_color_t heat_stops[5] = {
        ui_rgb(20, 24, 110),  ui_rgb(32, 104, 210),
        ui_rgb(80, 220, 200), ui_rgb(250, 228, 90),
        ui_rgb(255, 110, 60),
    };
    const ui_color_t aurora_stops[5] = {
        ui_rgb(8, 52, 80),   ui_rgb(20, 132, 140),
        ui_rgb(80, 224, 170), ui_rgb(160, 240, 255),
        ui_rgb(220, 140, 255),
    };
    const ui_color_t rainbow_stops[7] = {
        ui_rgb(255, 64, 64),  ui_rgb(255, 196, 64),
        ui_rgb(180, 245, 80), ui_rgb(64, 230, 180),
        ui_rgb(64, 176, 255), ui_rgb(140, 110, 255),
        ui_rgb(255, 84, 208),
    };
    int i;
    for (i = 0; i < 21; ++i) write_pal(ui, i, bg[i]);
    write_pal(ui, 128 + 0, ui_rgba(0, 0, 0, 255));
    write_pal(ui, 128 + 1, t->amber);
    write_pal(ui, 128 + 2, ui_rgb(255, 225, 150));
    write_pal(ui, 128 + 3, t->dark);
    write_gradient(ui, 21, 11, extra_stops, 5);

    // Lower half: extended calibration ramps and a neutral dusk ramp.
    write_gradient(ui, 32, 32, heat_stops, 5);
    write_gradient(ui, 64, 32, aurora_stops, 5);
    write_gradient(ui, 96, 32, dusk_stops, 7);
    write_gradient(ui, 132, 124, dusk_stops, 7);

    // Upper half: ember UI, two 32-color chart ramps, and a 156-color
    // spectrum split around the upper sprite marker palette (384..387).
    for (i = 0; i < 32; ++i) write_pal(ui, 256 + i, bg_hi[i]);
    write_gradient(ui, 256 + 32, 32, heat_stops, 5);
    write_gradient(ui, 256 + 64, 32, aurora_stops, 5);
    write_upper_sprite_palettes(ui);
    for (i = 0; i < 156; ++i) {
        const int entry = (i < 32) ? 352 + i : 388 + (i - 32);
        write_pal(ui, entry, gradient_at(rainbow_stops, 7, i, 156));
    }
}

static void setup_pal_overlay(ui_t *ui, const ui_theme_t *t) {
    write_pal(ui, 0, with_alpha(t->backdrop, 255));
    struct {
        ui_color_t fill, border, text, muted;
        uint8_t fill_a, border_a;
    } groups[8];
    int g;
    memset(groups, 0, sizeof(groups));
    groups[1].fill = t->panel; groups[1].border = t->border;
    groups[1].text = t->text; groups[1].muted = t->muted;
    groups[1].fill_a = 170; groups[1].border_a = 235;
    groups[2].fill = t->select_bg; groups[2].border = t->select_border;
    groups[2].text = t->white; groups[2].muted = t->select_muted;
    groups[2].fill_a = 200; groups[2].border_a = 245;
    groups[3].fill = t->panel; groups[3].border = t->border;
    groups[3].text = t->accent_bright; groups[3].muted = t->muted;
    groups[3].fill_a = 170; groups[3].border_a = 235;
    groups[4].fill = t->panel; groups[4].border = t->border;
    groups[4].text = t->muted; groups[4].muted = t->muted;
    groups[4].fill_a = 170; groups[4].border_a = 235;
    groups[5].fill = t->panel; groups[5].border = t->border;
    groups[5].text = t->green; groups[5].muted = t->muted;
    groups[5].fill_a = 170; groups[5].border_a = 235;
    groups[6].fill = t->panel; groups[6].border = t->border;
    groups[6].text = t->amber; groups[6].muted = t->muted;
    groups[6].fill_a = 170; groups[6].border_a = 235;
    groups[7].fill = t->panel; groups[7].border = t->border;
    groups[7].text = t->red; groups[7].muted = t->muted;
    groups[7].fill_a = 170; groups[7].border_a = 235;

    for (g = 1; g <= 7; ++g) {
        const int b = g * 16;
        write_pal(ui, b + 0, 0);
        write_pal(ui, b + 1, with_alpha(groups[g].fill, groups[g].fill_a));
        write_pal(ui, b + 2, with_alpha(ui_rgb(28, 51, 72), groups[g].fill_a));
        write_pal(ui, b + 3, with_alpha(groups[g].border, groups[g].border_a));
        write_pal(ui, b + 4, with_alpha(t->dark, 210));
        write_pal(ui, b + 5, groups[g].text);
        write_pal(ui, b + 6, groups[g].muted);
        write_pal(ui, b + 7, t->accent);
        write_pal(ui, b + 8, t->accent_bright);
        write_pal(ui, b + 9, t->amber);
        write_pal(ui, b + 10, t->green);
        write_pal(ui, b + 11, t->red);
        write_pal(ui, b + 12, t->track);
        write_pal(ui, b + 13, t->accent);
        write_pal(ui, b + 14, with_alpha(t->subpanel, groups[g].fill_a));
        write_pal(ui, b + 15, t->white);
    }
    // Upper half: distinct amber/violet glass cards with color-coded roles.
    for (g = 1; g <= 7; ++g) {
        const int b = (16 + g) * 16;
        const int fill_a = (g == 2) ? 200 : 170;
        const int border_a = (g == 2) ? 245 : 235;
        ui_color_t fill, alt, border, text, muted, accent;
        if (g == 2) {
            fill = ui_rgb(82, 46, 124);   alt = ui_rgb(108, 66, 154);
            border = ui_rgb(232, 176, 255); text = t->white;
            muted = ui_rgb(234, 218, 255); accent = ui_rgb(255, 224, 160);
        } else if (g == 5) {
            fill = ui_rgb(28, 46, 38);    alt = ui_rgb(38, 64, 52);
            border = ui_rgb(116, 214, 158); text = ui_rgb(132, 235, 180);
            muted = ui_rgb(166, 196, 178); accent = ui_rgb(116, 214, 158);
        } else if (g == 6) {
            fill = ui_rgb(58, 44, 24);    alt = ui_rgb(80, 60, 32);
            border = ui_rgb(255, 204, 112); text = ui_rgb(255, 204, 112);
            muted = ui_rgb(214, 186, 144); accent = ui_rgb(255, 204, 112);
        } else if (g == 7) {
            fill = ui_rgb(62, 30, 34);    alt = ui_rgb(86, 40, 46);
            border = ui_rgb(240, 112, 120); text = ui_rgb(255, 132, 142);
            muted = ui_rgb(214, 170, 174); accent = ui_rgb(240, 112, 120);
        } else if (g == 3) {
            fill = ui_rgb(56, 38, 26);    alt = ui_rgb(80, 54, 34);
            border = ui_rgb(232, 178, 96); text = ui_rgb(255, 212, 128);
            muted = ui_rgb(212, 178, 140); accent = ui_rgb(255, 212, 128);
        } else if (g == 4) {
            fill = ui_rgb(50, 36, 28);    alt = ui_rgb(70, 50, 40);
            border = ui_rgb(180, 140, 108); text = ui_rgb(190, 166, 142);
            muted = ui_rgb(180, 158, 138); accent = ui_rgb(232, 178, 96);
        } else {
            fill = ui_rgb(56, 38, 26);    alt = ui_rgb(76, 54, 38);
            border = ui_rgb(232, 178, 96); text = ui_rgb(255, 240, 214);
            muted = ui_rgb(212, 178, 140); accent = ui_rgb(255, 172, 92);
        }
        write_pal(ui, b + 0, 0);
        write_pal(ui, b + 1, with_alpha(fill, fill_a));
        write_pal(ui, b + 2, with_alpha(alt, fill_a));
        write_pal(ui, b + 3, with_alpha(border, border_a));
        write_pal(ui, b + 4, with_alpha(ui_rgb(14, 10, 18), 210));
        write_pal(ui, b + 5, text);
        write_pal(ui, b + 6, muted);
        write_pal(ui, b + 7, accent);
        write_pal(ui, b + 8, ui_rgb(255, 224, 160));
        write_pal(ui, b + 9, ui_rgb(255, 209, 102));
        write_pal(ui, b + 10, ui_rgb(132, 233, 164));
        write_pal(ui, b + 11, ui_rgb(255, 126, 132));
        write_pal(ui, b + 12, ui_rgb(66, 48, 80));
        write_pal(ui, b + 13, accent);
        write_pal(ui, b + 14, with_alpha(alt, fill_a));
        write_pal(ui, b + 15, t->white);
    }
    write_pal(ui, 8 * 16 + 0, 0);
    write_pal(ui, 8 * 16 + 1, with_alpha(t->accent_bright, 255));
    write_pal(ui, 8 * 16 + 2, with_alpha(t->white, 255));
    write_pal(ui, 8 * 16 + 3, with_alpha(t->dark, 255));
    write_pal(ui, 10 * 16 + 0, 0);
    write_pal(ui, 10 * 16 + 1, with_alpha(t->amber, 160));
    write_pal(ui, 10 * 16 + 2, with_alpha(ui_rgb(255, 225, 150), 235));
    write_pal(ui, 10 * 16 + 3, with_alpha(t->dark, 180));
    write_upper_sprite_palettes(ui);
    // Upper overlay marker keeps translucent body/highlight like lower marker.
    write_pal(ui, (16 + 10) * 16 + 1,
              with_alpha(ui_rgb(251, 146, 60), 160));
    write_pal(ui, (16 + 10) * 16 + 2, with_alpha(ui_rgb(255, 255, 255), 235));
    write_pal(ui, (16 + 10) * 16 + 3,
              with_alpha(ui_rgb(138, 80, 33), 180));
}

// ---------------------------------------------------------------------------
// Default kit construction
// ---------------------------------------------------------------------------
static int create_glyph_tiles4(ui_t *ui, int *base, const char *chars,
                               int count, int accent) {
    int i;
    for (i = 0; i < count; ++i) {
        glyph_user_t g;
        memset(&g, 0, sizeof(g));
        font_rows(chars[i], g.rows);
        const int tile = make_tile4(ui, 8, 8, pix_glyph4, &g);
        if (tile == 0) return UI_ERR_TILE_FULL;
        if (i == 0) *base = tile;
    }
    (void)accent;
    return UI_OK;
}

static int create_glyph_tiles8(ui_t *ui, int *base, const char *chars,
                               int count, int accent) {
    int i;
    for (i = 0; i < count; ++i) {
        glyph_user_t g;
        memset(&g, 0, sizeof(g));
        font_rows(chars[i], g.rows);
        const int tile = make_tile4(ui, 8, 8,
                                    accent ? pix_glyph8_accent : pix_glyph8,
                                    &g);
        if (tile == 0) return UI_ERR_TILE_FULL;
        if (i == 0) *base = tile;
    }
    return UI_OK;
}

static int create_glyph_tiles16(ui_t *ui, int *base, const char *chars,
                                int count) {
    int i;
    for (i = 0; i < count; ++i) {
        glyph16_user_t g;
        memset(&g, 0, sizeof(g));
        font_rows(chars[i], g.rows);
        const int tile = make_tile4(ui, 16, 16, pix_glyph16, &g);
        if (tile == 0) return UI_ERR_TILE_FULL;
        if (i == 0) *base = tile;
    }
    return UI_OK;
}

static int init_kit4(ui_t *ui, ui_kit_t *k, const ui_theme_t *t) {
    int i, code;
    setup_pal4(ui, t);
    ui_sprites_clear(ui);
    ui_write(ui, R_SPR_PATBASE, (uint32_t)ui->sprite_base_byte);
    ui_write(ui, R_GEOM_W, (uint32_t)ui->cfg.width);
    ui_write(ui, R_GEOM_H, (uint32_t)ui->cfg.height);
    ui_write(ui, R_SPR_CTRL, 1);
    write_bg_regs(ui, 1);
    write_bg_regs(ui, 0);
    ui_write(ui, R_BG_ENABLE, BG_EN0 | BG_EN1);
    zero_pattern(ui, 1);

    k->tile_px = 8;
    k->cols = ui->cfg.map_w[1] > 0 ? ui->cfg.map_w[1] : ui->cfg.map_w[0];
    k->rows = ui->cfg.map_h[1] > 0 ? ui->cfg.map_h[1] : ui->cfg.map_h[0];
    k->glyph_stride = 1;
    k->bar_fill = -1;
    k->bar_track = -1;
    k->glyph_accent_base = -1;
    k->graph_bg = -1;
    k->radio_off = k->radio_on = k->check_off = k->check_on = -1;
    k->arrow_l = k->arrow_r = k->led_on = k->led_off = -1;
    for (i = 0; i < 9; ++i) k->bar_l[i] = k->bar_r[i] = -1;

    if ((k->bg = make_tile4(ui, 8, 8, pix_solid1, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->surface = make_tile4(ui, 8, 8, pix_solid2, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->surface_line = make_tile4(ui, 8, 8, pix_surface_line, NULL)) == 0) return UI_ERR_TILE_FULL;
    for (i = 0; i < 9; ++i) {
        panel_user_t p; p.kind = i;
        if ((k->panel[i] = make_tile4(ui, 8, 8, pix_panel, &p)) == 0)
            return UI_ERR_TILE_FULL;
    }
    if ((k->divider = make_tile4(ui, 8, 8, pix_divider, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->dark = make_tile4(ui, 8, 8, pix_dark, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->checker = make_tile4(ui, 8, 8, pix_checker, NULL)) == 0) return UI_ERR_TILE_FULL;
    for (i = 0; i <= 8; ++i) {
        bar_user_t b;
        b.k = i; b.right = 0;
        if ((k->bar_l[i] = make_tile4(ui, 8, 8, pix_bar4, &b)) == 0)
            return UI_ERR_TILE_FULL;
        b.right = 1;
        if ((k->bar_r[i] = make_tile4(ui, 8, 8, pix_bar4, &b)) == 0)
            return UI_ERR_TILE_FULL;
    }
    k->radio_off = make_tile4(ui, 8, 8, pix_radio, (void *)(uintptr_t)0);
    k->radio_on  = make_tile4(ui, 8, 8, pix_radio, (void *)(uintptr_t)1);
    k->check_off = make_tile4(ui, 8, 8, pix_checkbox, (void *)(uintptr_t)0);
    k->check_on  = make_tile4(ui, 8, 8, pix_checkbox, (void *)(uintptr_t)1);
    k->arrow_l   = make_tile4(ui, 8, 8, pix_arrow, (void *)(uintptr_t)0);
    k->arrow_r   = make_tile4(ui, 8, 8, pix_arrow, (void *)(uintptr_t)1);
    k->led_on    = make_tile4(ui, 8, 8, pix_led4, NULL);
    k->led_off   = make_tile4(ui, 8, 8, pix_led4_off, NULL);
    if (k->radio_off == 0 || k->radio_on == 0 || k->check_off == 0 ||
        k->check_on == 0 || k->arrow_l == 0 || k->arrow_r == 0 ||
        k->led_on == 0 || k->led_off == 0)
        return UI_ERR_TILE_FULL;

    k->glyph_chars = kChars;
    k->glyph_count = (int)strlen(kChars);
    if (create_glyph_tiles4(ui, &k->glyph_base, kChars, k->glyph_count, 0) != UI_OK)
        return UI_ERR_TILE_FULL;
    k->glyph_accent_chars = kChars;
    k->glyph_accent_count = k->glyph_count;
    k->glyph_accent_base = -1;

    code = ui_sprite_tile_create(ui, 8, 8, pix_spr_cursor8, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_cursor = code;
    code = ui_sprite_tile_create(ui, 8, 8, pix_spr_marker8, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_marker = code;
    code = ui_sprite_tile_create(ui, 16, 16, pix_spr_icon16, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_icon16 = code;
    code = ui_sprite_tile_create(ui, 8, 8, pix_spr_swatch8, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_swatch = code;
    return UI_OK;
}

static int init_kit8(ui_t *ui, ui_kit_t *k, const ui_theme_t *t) {
    int i, code;
    setup_pal11(ui, t);
    ui_sprites_clear(ui);
    ui_write(ui, R_SPR_PATBASE, (uint32_t)ui->sprite_base_byte);
    ui_write(ui, R_GEOM_W, (uint32_t)ui->cfg.width);
    ui_write(ui, R_GEOM_H, (uint32_t)ui->cfg.height);
    ui_write(ui, R_SPR_CTRL, 1);
    write_bg_regs(ui, 0);
    ui_write(ui, R_BG_ENABLE, BG_EN0);
    zero_pattern(ui, 1);

    k->tile_px = 8;
    k->cols = ui->cfg.map_w[0];
    k->rows = ui->cfg.map_h[0];
    k->glyph_stride = 1;
    k->bar_fill = -1;
    k->bar_track = -1;
    k->glyph_accent_base = -1;
    k->graph_bg = -1;
    k->checker = -1;
    k->radio_off = k->radio_on = k->check_off = k->check_on = -1;
    k->arrow_l = k->arrow_r = k->led_on = k->led_off = -1;
    for (i = 0; i < 9; ++i) k->bar_l[i] = k->bar_r[i] = -1;

    if ((k->bg = make_tile4(ui, 8, 8, pix_solid1, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->surface = make_tile4(ui, 8, 8, pix_solid2, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->surface_line = make_tile4(ui, 8, 8, pix_surface_line, NULL)) == 0) return UI_ERR_TILE_FULL;
    for (i = 0; i < 9; ++i) {
        panel_user_t p; p.kind = i;
        if ((k->panel[i] = make_tile4(ui, 8, 8, pix_panel, &p)) == 0)
            return UI_ERR_TILE_FULL;
    }
    if ((k->divider = make_tile4(ui, 8, 8, pix_divider, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->dark = make_tile4(ui, 8, 8, pix_dark, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->graph_bg = make_tile4(ui, 8, 8, pix_graph_bg, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->bar_fill = make_tile4(ui, 8, 8, pix_bar_fill11, NULL)) == 0) return UI_ERR_TILE_FULL;
    if ((k->bar_track = make_tile4(ui, 8, 8, pix_bar_track11, NULL)) == 0) return UI_ERR_TILE_FULL;
    k->led_on  = make_tile4(ui, 8, 8, pix_led11, NULL);
    k->led_off = make_tile4(ui, 8, 8, pix_led11_off, NULL);
    if (k->led_on == 0 || k->led_off == 0) return UI_ERR_TILE_FULL;

    k->glyph_chars = kMeasureChars;
    k->glyph_count = (int)strlen(kMeasureChars);
    if (create_glyph_tiles8(ui, &k->glyph_base, kMeasureChars,
                            k->glyph_count, 0) != UI_OK)
        return UI_ERR_TILE_FULL;
    k->glyph_accent_chars = kAccentChars;
    k->glyph_accent_count = (int)strlen(kAccentChars);
    if (create_glyph_tiles8(ui, &k->glyph_accent_base, kAccentChars,
                            k->glyph_accent_count, 1) != UI_OK)
        return UI_ERR_TILE_FULL;

    code = ui_sprite_tile_create(ui, 8, 8, pix_spr_marker11, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_marker = code;
    k->spr_cursor = -1;
    k->spr_icon16 = -1;
    return UI_OK;
}

static int init_kit16(ui_t *ui, ui_kit_t *k, const ui_theme_t *t) {
    int i, code;
    const int glyph_count = (int)strlen(kChars);
    setup_pal_overlay(ui, t);
    ui_sprites_clear(ui);
    ui_write(ui, R_SPR_PATBASE, (uint32_t)ui->sprite_base_byte);
    ui_write(ui, R_GEOM_W, (uint32_t)ui->cfg.width);
    ui_write(ui, R_GEOM_H, (uint32_t)ui->cfg.height);
    ui_write(ui, R_SPR_CTRL, 1);
    write_bg_regs(ui, 0);
    ui_write(ui, R_BG_ENABLE, BG_EN0);
    zero_pattern(ui, 4);

    k->tile_px = 16;
    k->cols = ui->cfg.map_w[0];
    k->rows = ui->cfg.map_h[0];
    k->glyph_stride = 4;
    k->bar_fill = -1;
    k->bar_track = -1;
    k->graph_bg = -1;
    k->checker = -1;
    k->bg = k->surface = k->surface_line = -1;
    k->divider = k->dark = -1;
    k->radio_off = k->radio_on = k->check_off = k->check_on = -1;
    k->arrow_l = k->arrow_r = k->led_on = k->led_off = -1;
    for (i = 0; i < 9; ++i) k->bar_l[i] = k->bar_r[i] = -1;

    for (i = 0; i < 9; ++i) {
        panel16_user_t p;
        p.panel = 1;
        p.kind = i;
        if ((k->panel[i] = make_tile4(ui, 16, 16, pix_panel16, &p)) == 0)
            return UI_ERR_TILE_FULL;
    }
    k->glyph_chars = kChars;
    k->glyph_count = glyph_count;
    if (create_glyph_tiles16(ui, &k->glyph_base, kChars, glyph_count) != UI_OK)
        return UI_ERR_TILE_FULL;
    k->glyph_accent_base = -1;
    k->glyph_accent_chars = kChars;
    k->glyph_accent_count = glyph_count;

    code = ui_sprite_tile_create(ui, 16, 16, pix_spr_cursor16, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_cursor = code;
    code = ui_sprite_tile_create(ui, 16, 16, pix_spr_cross16, NULL);
    if (code < 0) return UI_ERR_SPRITE_FULL;
    k->spr_marker = code;
    k->spr_icon16 = -1;
    return UI_OK;
}

int ui_kit_init(ui_t *ui, ui_kit_t *kit, const ui_theme_t *theme) {
    ui_theme_t local;
    if (!ui || !ui->ready || !kit) return UI_ERR_ARG;
    if (!theme) {
        ui_theme_default(&local);
        theme = &local;
    }
    memset(kit, 0, sizeof(*kit));
    if (ui->mode == UI_MODE_2X4BPP) return init_kit4(ui, kit, theme);
    if (ui->mode == UI_MODE_1X8BPP) return init_kit8(ui, kit, theme);
    return init_kit16(ui, kit, theme);
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------
int ui_fill(ui_t *ui, int layer, int x0, int y0, int x1, int y1, int tile,
            int pal) {
    return ui_map_fill(ui, layer, x0, y0, x1, y1, tile, pal, 0);
}

int ui_panel(ui_t *ui, int layer, int x0, int y0, int x1, int y1,
             const ui_kit_t *kit, int pal) {
    int x, y;
    if (!ui || !ui->ready || !kit) return UI_ERR_ARG;
    if (x1 < x0 || y1 < y0) return UI_ERR_ARG;
    for (y = y0; y <= y1; ++y) {
        for (x = x0; x <= x1; ++x) {
            const int left = (x == x0);
            const int right = (x == x1);
            const int top = (y == y0);
            const int bottom = (y == y1);
            int kind;
            if (top && left) kind = 0;
            else if (top && right) kind = 2;
            else if (bottom && left) kind = 6;
            else if (bottom && right) kind = 8;
            else if (top) kind = 1;
            else if (bottom) kind = 7;
            else if (left) kind = 3;
            else if (right) kind = 5;
            else kind = 4;
            const int tile = kit->panel[kind];
            if (tile <= 0) return UI_ERR_ARG;
            const int r = ui_map_put(ui, layer, x, y, tile, pal, 0);
            if (r != UI_OK) return r;
        }
    }
    return UI_OK;
}

int ui_bar(ui_t *ui, int layer, int x0, int ty, int cells, int fill_px,
           const ui_kit_t *kit, int pal) {
    int i;
    if (!ui || !ui->ready || !kit || cells < 0) return UI_ERR_ARG;
    if (kit->bar_l[0] > 0) {
        for (i = 0; i < cells; ++i) {
            int k = fill_px - i * 8;
            if (k < 0) k = 0;
            if (k > 8) k = 8;
            const int tile = kit->bar_l[k];
            if (tile <= 0) return UI_ERR_ARG;
            const int r = ui_map_put(ui, layer, x0 + i, ty, tile, pal, 0);
            if (r != UI_OK) return r;
        }
        return UI_OK;
    }
    if (kit->bar_fill > 0 && kit->bar_track > 0) {
        for (i = 0; i < cells; ++i) {
            const int tile = (i * 8 < fill_px) ? kit->bar_fill
                                                : kit->bar_track;
            const int r = ui_map_put(ui, layer, x0 + i, ty, tile, pal, 0);
            if (r != UI_OK) return r;
        }
        return UI_OK;
    }
    return ui_fail(ui, UI_ERR_ARG);
}

static int find_glyph(const char *chars, int count, char ch) {
    int i;
    if (!chars) return -1;
    for (i = 0; i < count; ++i) {
        if (chars[i] == ch) return i;
    }
    return -1;
}

int ui_text(ui_t *ui, int layer, int tx, int ty, const char *s,
            const ui_kit_t *kit, ui_text_style_t style) {
    const char *chars;
    int count, base, stride, len, start_x, i;
    if (!ui || !ui->ready || !s || !kit) return UI_ERR_ARG;
    if (style.accent && kit->glyph_accent_base >= 0) {
        base = kit->glyph_accent_base;
        chars = kit->glyph_accent_chars;
        count = kit->glyph_accent_count;
    } else {
        base = kit->glyph_base;
        chars = kit->glyph_chars;
        count = kit->glyph_count;
    }
    stride = kit->glyph_stride > 0 ? kit->glyph_stride : 1;
    len = (int)strlen(s);
    if (style.align == UI_ALIGN_RIGHT) start_x = tx - len + 1;
    else if (style.align == UI_ALIGN_CENTER) start_x = tx - (len - 1) / 2;
    else start_x = tx;
    for (i = 0; i < len; ++i) {
        if (s[i] == ' ') continue;
        const int gi = find_glyph(chars, count, s[i]);
        if (gi < 0) continue;
        const int tile = base + gi * stride;
        const int r = ui_map_put(ui, layer, start_x + i, ty, tile,
                                 style.palette, 0);
        if (r != UI_OK) return r;
    }
    return UI_OK;
}

int ui_softkeys(ui_t *ui, int chrome_layer, int content_layer,
                const ui_kit_t *kit, const char *k1, const char *k2,
                const char *k3) {
    const char *keys[3];
    int i;
    if (!ui || !ui->ready || !kit) return UI_ERR_ARG;
    keys[0] = k1 ? k1 : "";
    keys[1] = k2 ? k2 : "";
    keys[2] = k3 ? k3 : "";
    const int cols = kit->cols;
    const int rows = kit->rows;
    if (cols < 8 || rows < 3) return UI_ERR_ARG;
    const int fy0 = rows - 3;
    const int fy1 = rows - 1;
    const int ly = rows - 2;
    if (ui_fill(ui, chrome_layer, 0, fy0, cols - 1, fy1, kit->dark, 1) != UI_OK)
        return ui_fail(ui, UI_ERR_ARG);
    const int avail = cols - 2;
    const int panel_w = (avail - 2) / 3;
    for (i = 0; i < 3; ++i) {
        const int x0 = 1 + i * (panel_w + 1);
        const int x1 = x0 + panel_w - 1;
        if (ui_panel(ui, chrome_layer, x0, fy0, x1, fy1, kit, 1) != UI_OK)
            return ui_fail(ui, UI_ERR_ARG);
        const char *s = keys[i];
        const int len = (int)strlen(s);
        const int start = x0 + (x1 - x0 + 1 - len) / 2;
        int j;
        for (j = 0; j < len && j < 2; ++j) {
            if (s[j] == ' ') continue;
            const int gi = find_glyph(kit->glyph_chars, kit->glyph_count, s[j]);
            if (gi >= 0) {
                const int tile = kit->glyph_base + gi * kit->glyph_stride;
                if (ui_map_put(ui, content_layer, start + j, ly, tile, 3, 0)
                    != UI_OK)
                    return UI_ERR_ARG;
            }
        }
        if (len > 2) {
            ui_text_style_t st = ui_text_style(1, UI_ALIGN_LEFT, 0);
            if (ui_text(ui, content_layer, start + 2, ly, s + 2, kit, st)
                != UI_OK)
                return UI_ERR_ARG;
        }
    }
    return UI_OK;
}
