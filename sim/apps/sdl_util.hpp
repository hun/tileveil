#pragma once

// Minimal SDL2 helper: one window + streaming texture that presents a
// tileveil::Frame (RGB888, 0x00RRGGBB) scaled up with either nearest-neighbour or
// anti-aliased (bilinear) filtering.
//
// Runtime controls (handled by handle_scale_filter_key):
//   [ / - / KP-     : scale down (x1..x4)
//   ] / = / + / KP+ : scale up (x1..x4)
//   f / F5          : toggle nearest <-> anti-aliased (bilinear)

#include "frame.hpp"
#include "upscale.hpp"

#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

class SdlDisplay {
public:
    static constexpr int kMinScale = 1;
    static constexpr int kMaxStandardScale = 4;

    SdlDisplay() = default;
    ~SdlDisplay() { shutdown(); }
    SdlDisplay(const SdlDisplay&) = delete;
    SdlDisplay& operator=(const SdlDisplay&) = delete;

    bool init(const char* title, int w, int h, int scale,
              tileveil::ScaleFilter filter = tileveil::ScaleFilter::Nearest) {
        if (scale < 1) scale = 1;
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
            return false;
        }
        sdl_inited_ = true;
        w_ = w;
        h_ = h;
        scale_ = scale;
        max_scale_ = (scale > kMaxStandardScale) ? scale : kMaxStandardScale;
        filter_ = filter;
        title_ = title ? title : "";
        // Linear texture filtering gives anti-aliased scaling at integer
        // factors (x2/x3/x4, ...); "0" keeps crisp nearest-neighbour pixels.
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,
                    (filter_ == tileveil::ScaleFilter::Bilinear) ? "1" : "0");
        win_ = SDL_CreateWindow(title_.c_str(), SDL_WINDOWPOS_CENTERED,
                                SDL_WINDOWPOS_CENTERED, w * scale_, h * scale_,
                                SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
        if (!win_) {
            std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
            return false;
        }
        ren_ = SDL_CreateRenderer(win_, -1,
                                  SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren_) ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_SOFTWARE);
        if (!ren_) ren_ = SDL_CreateRenderer(win_, -1, 0);
        if (!ren_) {
            std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
            return false;
        }
        if (!recreate_texture()) {
            std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
            return false;
        }
        scratch_.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
        update_title();
        return true;
    }

    void present(const tileveil::Frame& f) {
        if (!ren_ || !tex_) return;
        if (f.width() != w_ || f.height() != h_) return;
        const auto& px = f.pixels();
        for (size_t i = 0; i < scratch_.size(); ++i) {
            scratch_[i] = 0xFF000000u | (px[i] & 0x00FFFFFFu);
        }
        SDL_UpdateTexture(tex_, nullptr, scratch_.data(), w_ * 4);
        SDL_RenderClear(ren_);
        SDL_RenderCopy(ren_, tex_, nullptr, nullptr);
        SDL_RenderPresent(ren_);
    }

    // Resize the presentation window. Interactive scaling is bounded to
    // x1..x4 (or the initial CLI scale if larger).
    bool set_scale(int scale) {
        if (!win_) return false;
        if (scale < kMinScale) scale = kMinScale;
        if (scale > max_scale_) scale = max_scale_;
        if (scale == scale_) return true;
        scale_ = scale;
        SDL_SetWindowSize(win_, w_ * scale_, h_ * scale_);
        update_title();
        return true;
    }

    bool step_scale(int delta) {
        if (!win_) return false;
        if (delta < 0) {
            if (scale_ > kMinScale) set_scale(scale_ - 1);
            return true;
        }
        if (delta > 0) {
            if (scale_ < max_scale_) set_scale(scale_ + 1);
            return true;
        }
        return true;
    }

    // Switch nearest/AA filtering at runtime. SDL2 reads the render scale
    // quality hint when a texture is created, so recreate the streaming
    // texture after changing the hint.
    bool set_filter(tileveil::ScaleFilter filter) {
        if (!ren_) return false;
        if (filter == filter_ && tex_) return true;
        filter_ = filter;
        if (!recreate_texture()) return false;
        update_title();
        return true;
    }

    bool handle_scale_filter_key(SDL_Keycode sym) {
        if (!win_ || !ren_) return false;
        switch (sym) {
            case SDLK_LEFTBRACKET:
            case SDLK_MINUS:
            case SDLK_KP_MINUS:
                return step_scale(-1);
            case SDLK_RIGHTBRACKET:
            case SDLK_EQUALS:
            case SDLK_PLUS:
            case SDLK_KP_PLUS:
                return step_scale(+1);
            case SDLK_f:
            case SDLK_F5:
                return set_filter(filter_ == tileveil::ScaleFilter::Nearest
                                      ? tileveil::ScaleFilter::Bilinear
                                      : tileveil::ScaleFilter::Nearest);
            default:
                return false;
        }
    }

    void shutdown() {
        if (tex_) { SDL_DestroyTexture(tex_); tex_ = nullptr; }
        if (ren_) { SDL_DestroyRenderer(ren_); ren_ = nullptr; }
        if (win_) { SDL_DestroyWindow(win_); win_ = nullptr; }
        if (sdl_inited_) { SDL_Quit(); sdl_inited_ = false; }
        w_ = 0;
        h_ = 0;
        scale_ = 1;
        max_scale_ = kMaxStandardScale;
        title_.clear();
    }

    int scale() const { return scale_; }
    tileveil::ScaleFilter filter() const { return filter_; }

private:
    bool recreate_texture() {
        if (!ren_) return false;
        if (tex_) { SDL_DestroyTexture(tex_); tex_ = nullptr; }
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,
                    (filter_ == tileveil::ScaleFilter::Bilinear) ? "1" : "0");
        tex_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING, w_, h_);
        return tex_ != nullptr;
    }

    void update_title() {
        if (!win_) return;
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s  [x%d %s]", title_.c_str(),
                      scale_, tileveil::scale_filter_name(filter_));
        SDL_SetWindowTitle(win_, buf);
    }

    SDL_Window*   win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    SDL_Texture*  tex_ = nullptr;
    int           w_ = 0, h_ = 0;
    int           scale_ = 1;
    int           max_scale_ = kMaxStandardScale;
    bool          sdl_inited_ = false;
    tileveil::ScaleFilter filter_ = tileveil::ScaleFilter::Nearest;
    std::string   title_;
    std::vector<uint32_t> scratch_;
};
