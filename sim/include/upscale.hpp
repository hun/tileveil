#pragma once

// upscale.hpp — deterministic frame scaling helpers shared by the SDL display
// backend and headless screenshot paths.
//
// ScaleFilter::Nearest duplicates source pixels (crisp pixel-art look).
// ScaleFilter::Bilinear performs center-aligned separable 2-tap interpolation,
// producing an anti-aliased upscale at x2, x3, x4 (any positive integer
// factor) for smooth UI/video presentation.

#include "frame.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace tileveil {

enum class ScaleFilter {
    Nearest,
    Bilinear,
};

inline const char* scale_filter_name(ScaleFilter filter) {
    return (filter == ScaleFilter::Bilinear) ? "aa" : "nearest";
}

inline bool parse_scale_filter(const char* s, ScaleFilter& out) {
    if (std::strcmp(s, "nearest") == 0 || std::strcmp(s, "point") == 0 ||
        std::strcmp(s, "none") == 0) {
        out = ScaleFilter::Nearest;
        return true;
    }
    if (std::strcmp(s, "aa") == 0 || std::strcmp(s, "linear") == 0 ||
        std::strcmp(s, "bilinear") == 0) {
        out = ScaleFilter::Bilinear;
        return true;
    }
    return false;
}

// Common CLI handling for SDL apps:
//   --filter nearest|aa|linear|bilinear
//   --aa          shorthand for --filter aa
//   --nearest     shorthand for --filter nearest
inline bool try_parse_filter_arg(int argc, char** argv, int& i,
                                 ScaleFilter& filter) {
    if (std::strcmp(argv[i], "--filter") == 0 && i + 1 < argc) {
        ScaleFilter parsed;
        if (!parse_scale_filter(argv[++i], parsed)) {
            std::fprintf(stderr, "unknown --filter value '%s' "
                                 "(use nearest or aa)\n", argv[i]);
            std::exit(2);
        }
        filter = parsed;
        return true;
    }
    if (std::strcmp(argv[i], "--aa") == 0) {
        filter = ScaleFilter::Bilinear;
        return true;
    }
    if (std::strcmp(argv[i], "--nearest") == 0) {
        filter = ScaleFilter::Nearest;
        return true;
    }
    return false;
}

inline uint32_t lerp_channel(uint32_t a, uint32_t b, uint32_t w) {
    if (w == 0) return a;
    if (w == 256) return b;
    return (a * (256u - w) + b * w + 128u) >> 8;
}

inline Pixel lerp_pixel(Pixel a, Pixel b, uint32_t w) {
    if (w == 0) return a;
    if (w == 256) return b;
    const uint32_t r = lerp_channel((a >> 16) & 0xFFu, (b >> 16) & 0xFFu, w);
    const uint32_t g = lerp_channel((a >> 8) & 0xFFu, (b >> 8) & 0xFFu, w);
    const uint32_t bl = lerp_channel(a & 0xFFu, b & 0xFFu, w);
    return (r << 16) | (g << 8) | bl;
}

inline Frame upscale_frame(const Frame& src, int factor, ScaleFilter filter) {
    if (factor < 1) factor = 1;
    if (src.empty() || factor == 1) {
        Frame copy;
        copy.resize(src.width(), src.height());
        for (int y = 0; y < src.height(); ++y)
            for (int x = 0; x < src.width(); ++x)
                copy.set(x, y, src.get(x, y));
        return copy;
    }

    const int w = src.width();
    const int h = src.height();
    const int ow = w * factor;
    const int oh = h * factor;
    Frame out;
    out.resize(ow, oh);

    if (filter == ScaleFilter::Nearest) {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const Pixel p = src.get(x, y);
                for (int dy = 0; dy < factor; ++dy)
                    for (int dx = 0; dx < factor; ++dx)
                        out.set(x * factor + dx, y * factor + dy, p);
            }
        }
        return out;
    }

    // Center-aligned sampling: destination pixel o maps to source position
    // s = (o + 0.5) / factor - 0.5.  In 8-bit fractional fixed point:
    // pos256 = 128 * (2*o + 1 - factor) / factor, clamped to [0, dim-1].
    struct Tap {
        int a;
        int b;
        uint32_t w;
    };
    auto build_taps = [factor](int dim, int out_dim) {
        std::vector<Tap> taps(static_cast<size_t>(out_dim));
        const int max_pos = (dim - 1) * 256;
        for (int o = 0; o < out_dim; ++o) {
            const int num = 128 * (2 * o + 1 - factor);
            int pos = (num <= 0) ? 0 : (num / factor);
            Tap t;
            if (pos <= 0) {
                t = {0, 0, 0};
            } else if (pos >= max_pos) {
                t = {dim - 1, dim - 1, 0};
            } else {
                t.a = pos >> 8;
                t.b = t.a + 1;
                t.w = static_cast<uint32_t>(pos & 255);
            }
            taps[static_cast<size_t>(o)] = t;
        }
        return taps;
    };

    const std::vector<Tap> tx = build_taps(w, ow);
    const std::vector<Tap> ty = build_taps(h, oh);

    // Separable pass 1: horizontal interpolation into a temporary row buffer.
    const auto& sp = src.pixels();
    std::vector<Pixel> tmp(static_cast<size_t>(h) * static_cast<size_t>(ow));
    for (int y = 0; y < h; ++y) {
        const Pixel* row = &sp[static_cast<size_t>(y) * static_cast<size_t>(w)];
        Pixel* dst = &tmp[static_cast<size_t>(y) * static_cast<size_t>(ow)];
        for (int x = 0; x < ow; ++x) {
            const Tap& t = tx[static_cast<size_t>(x)];
            dst[x] = (t.a == t.b) ? row[t.a] : lerp_pixel(row[t.a], row[t.b], t.w);
        }
    }

    // Separable pass 2: vertical interpolation.
    for (int y = 0; y < oh; ++y) {
        const Tap& t = ty[static_cast<size_t>(y)];
        const Pixel* r0 = &tmp[static_cast<size_t>(t.a) * static_cast<size_t>(ow)];
        const Pixel* r1 = &tmp[static_cast<size_t>(t.b) * static_cast<size_t>(ow)];
        for (int x = 0; x < ow; ++x)
            out.set(x, y, (t.a == t.b) ? r0[x] : lerp_pixel(r0[x], r1[x], t.w));
    }
    return out;
}

inline Frame upscale_aa(const Frame& src, int factor) {
    return upscale_frame(src, factor, ScaleFilter::Bilinear);
}

// Headless screenshot helper: nearest dumps the native frame; AA applies the
// same integer-factor bilinear upscale used by the SDL backend's x2/x3/x4 mode.
inline bool write_ppm_filtered(const Frame& src, const std::string& path,
                               int scale, ScaleFilter filter) {
    if (path.empty()) return true;
    if (filter == ScaleFilter::Bilinear && scale > 1) {
        Frame up = upscale_frame(src, scale, ScaleFilter::Bilinear);
        up.write_ppm(path);
    } else {
        src.write_ppm(path);
    }
    return true;
}

}  // namespace tileveil
