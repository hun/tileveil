#include "frame.hpp"

#include <fstream>

namespace tileveil {

void Frame::write_ppm(const std::string& path) const {
    std::ofstream f(path, std::ios::binary);
    if (!f) return;
    f << "P6\n" << w_ << " " << h_ << "\n255\n";

    std::vector<uint8_t> row;
    row.reserve(static_cast<size_t>(w_) * 3);
    for (int y = 0; y < h_; ++y) {
        row.clear();
        for (int x = 0; x < w_; ++x) {
            const Pixel p = px_[index(x, y)];
            row.push_back(static_cast<uint8_t>((p >> 16) & 0xFF));
            row.push_back(static_cast<uint8_t>((p >> 8) & 0xFF));
            row.push_back(static_cast<uint8_t>(p & 0xFF));
        }
        f.write(reinterpret_cast<const char*>(row.data()),
                static_cast<std::streamsize>(row.size()));
    }
}

}  // namespace tileveil