#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace tileveil {

// RGB888 pixel packed into the low 24 bits of a uint32 (0x00RRGGBB).
using Pixel = uint32_t;

inline constexpr uint32_t pr(Pixel p) { return (p >> 16) & 0xFF; }
inline constexpr uint32_t pg(Pixel p) { return (p >> 8) & 0xFF; }
inline constexpr uint32_t pb(Pixel p) { return p & 0xFF; }
inline constexpr Pixel    rgb(uint32_t r, uint32_t g, uint32_t b) {
    return (r << 16) | (g << 8) | b;
}

// RGB888 frame buffer — the renderer's output type.
class Frame {
public:
    Frame() = default;
    Frame(int w, int h) { resize(w, h); }

    void resize(int w, int h) {
        w_ = w;
        h_ = h;
        px_.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0x00000000u);
    }

    int  width()  const { return w_; }
    int  height() const { return h_; }
    bool empty()  const { return px_.empty(); }

    void set(int x, int y, Pixel p) {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return;
        px_[index(x, y)] = p;
    }

    Pixel get(int x, int y) const {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return 0;
        return px_[index(x, y)];
    }

    const std::vector<Pixel>& pixels() const { return px_; }

    // Binary PPM (P6) dump — for headless verification / diffing.
    void write_ppm(const std::string& path) const;

private:
    size_t index(int x, int y) const {
        return static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x);
    }
    int w_ = 0;
    int h_ = 0;
    std::vector<Pixel> px_;
};

}  // namespace tileveil