// test_upscale — verifies nearest and center-aligned bilinear frame upscaling
// used by the SDL backend's x2/x3/x4 AA mode and headless screenshot path.

#include "frame.hpp"
#include "upscale.hpp"

#include <cstdio>

using namespace tileveil;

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
        std::printf("  FAIL %-30s @(%2d,%2d): got %06X want %06X\n",
                    what, x, y, got, want);
        ++g_fail;
    }
}

int main() {
    ScaleFilter filter;
    check(parse_scale_filter("nearest", filter) && filter == ScaleFilter::Nearest,
          "parse nearest");
    check(parse_scale_filter("point", filter) && filter == ScaleFilter::Nearest,
          "parse point alias");
    check(parse_scale_filter("aa", filter) && filter == ScaleFilter::Bilinear,
          "parse aa");
    check(parse_scale_filter("linear", filter) && filter == ScaleFilter::Bilinear,
          "parse linear alias");
    check(parse_scale_filter("bilinear", filter) && filter == ScaleFilter::Bilinear,
          "parse bilinear alias");
    check(!parse_scale_filter("cubic", filter), "reject unknown filter");

    // Nearest must duplicate each source pixel into an exact factor x factor block.
    {
        Frame src(3, 2);
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 3; ++x)
                src.set(x, y, rgb(x * 70, y * 90, x * 30 + y * 20));
        for (int factor = 2; factor <= 4; ++factor) {
            Frame out = upscale_frame(src, factor, ScaleFilter::Nearest);
            check(out.width() == 3 * factor && out.height() == 2 * factor,
                  "nearest dimensions");
            for (int y = 0; y < out.height(); ++y)
                for (int x = 0; x < out.width(); ++x)
                    if (out.get(x, y) != src.get(x / factor, y / factor)) {
                        check(false, "nearest pixel block");
                        y = out.height();
                        break;
                    }
        }
    }

    // A uniform image must stay uniform through bilinear upscaling.
    {
        Frame src(5, 4);
        const Pixel c = rgb(37, 128, 219);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 5; ++x)
                src.set(x, y, c);
        for (int factor = 2; factor <= 4; ++factor) {
            Frame out = upscale_frame(src, factor, ScaleFilter::Bilinear);
            check(out.width() == 5 * factor && out.height() == 4 * factor,
                  "bilinear uniform dimensions");
            bool all = true;
            for (Pixel p : out.pixels())
                if (p != c) all = false;
            check(all, "bilinear uniform preserves color");
        }
    }

    // Horizontal black/white boundary: endpoints stay exact and the transition
    // is anti-aliased across the output pixels inside the source-pixel span.
    {
        Frame src(2, 1);
        src.set(0, 0, rgb(0, 0, 0));
        src.set(1, 0, rgb(255, 255, 255));
        const int expected_x2[4] = {0, 64, 191, 255};
        Frame out2 = upscale_frame(src, 2, ScaleFilter::Bilinear);
        check(out2.width() == 4 && out2.height() == 2, "AA x2 dimensions");
        for (int i = 0; i < 4; ++i)
            check_px(out2, i, 0, rgb(expected_x2[i], expected_x2[i], expected_x2[i]),
                     "AA x2 horizontal blend");
        check_px(out2, 0, 1, rgb(0, 0, 0), "AA x2 vertical copy");
        check_px(out2, 3, 1, rgb(255, 255, 255), "AA x2 vertical copy end");

        for (int factor = 3; factor <= 4; ++factor) {
            Frame out = upscale_frame(src, factor, ScaleFilter::Bilinear);
            check(out.width() == 2 * factor && out.height() == factor,
                  "AA x3/x4 dimensions");
            check_px(out, 0, 0, rgb(0, 0, 0), "AA left edge exact");
            check_px(out, out.width() - 1, 0, rgb(255, 255, 255),
                     "AA right edge exact");
            bool saw_mid = false;
            uint32_t prev = 0;
            bool mono = true;
            for (int x = 0; x < out.width(); ++x) {
                const uint32_t r = pr(out.get(x, 0));
                if (r > 0 && r < 255) saw_mid = true;
                if (r < prev) mono = false;
                prev = r;
            }
            check(saw_mid, "AA x3/x4 intermediate pixel");
            check(mono, "AA x3/x4 monotonic transition");
        }
    }

    // Vertical boundary blends in y as well.
    {
        Frame src(1, 2);
        src.set(0, 0, rgb(200, 0, 100));
        src.set(0, 1, rgb(0, 200, 100));
        for (int factor = 2; factor <= 4; ++factor) {
            Frame out = upscale_frame(src, factor, ScaleFilter::Bilinear);
            check(out.width() == factor && out.height() == 2 * factor,
                  "AA vertical dimensions");
            check_px(out, 0, 0, rgb(200, 0, 100), "AA top edge exact");
            check_px(out, 0, out.height() - 1, rgb(0, 200, 100),
                     "AA bottom edge exact");
            bool saw_mid = false;
            for (int y = 1; y < out.height() - 1; ++y) {
                const Pixel p = out.get(0, y);
                if ((pr(p) > 0 && pr(p) < 200) ||
                    (pg(p) > 0 && pg(p) < 200))
                    saw_mid = true;
            }
            check(saw_mid, "AA vertical intermediate pixel");
        }
    }

    // Corner preservation + factor 1 copy + empty frame.
    {
        Frame src(2, 2);
        src.set(0, 0, rgb(10, 20, 30));
        src.set(1, 0, rgb(220, 20, 30));
        src.set(0, 1, rgb(10, 220, 30));
        src.set(1, 1, rgb(10, 20, 230));
        for (int factor = 2; factor <= 4; ++factor) {
            Frame out = upscale_frame(src, factor, ScaleFilter::Bilinear);
            check_px(out, 0, 0, src.get(0, 0), "AA corner TL");
            check_px(out, out.width() - 1, 0, src.get(1, 0), "AA corner TR");
            check_px(out, 0, out.height() - 1, src.get(0, 1), "AA corner BL");
            check_px(out, out.width() - 1, out.height() - 1, src.get(1, 1),
                     "AA corner BR");
        }
        Frame same = upscale_frame(src, 1, ScaleFilter::Bilinear);
        check(same.width() == 2 && same.height() == 2, "factor 1 dimensions");
        bool same_px = true;
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 2; ++x)
                if (same.get(x, y) != src.get(x, y)) same_px = false;
        check(same_px, "factor 1 copy");
        Frame empty;
        Frame out_empty = upscale_frame(empty, 4, ScaleFilter::Bilinear);
        check(out_empty.empty(), "empty frame upscale");
    }

    if (g_fail != 0) {
        std::printf("test_upscale: %d check(s) FAILED\n", g_fail);
        return 1;
    }
    std::printf("test_upscale: PASS\n");
    return 0;
}
