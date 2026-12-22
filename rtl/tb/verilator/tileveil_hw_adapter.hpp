// tileveil_hw_adapter.hpp — Verilator hardware backend for the TileVeil
// toolkit/screens.
//
// The public surface matches TileVeil: write(offset, value), read(offset),
// render_frame(out) and render_overlay_frame(base, out). Register and aperture
// writes are sent through the real AXI4-Lite slave; generate/overlay frames
// are captured from the DUT's AXI4-Stream output. For overlay mode the base
// frame is driven on s_axis while the composed stream is captured.
//
// A real FPGA integration can provide the same write()/render_frame() surface
// over an AXI-Lite/MMIO transport and a video/DMA capture sink; the toolkit and
// tileveil_screens.hpp remain unchanged.

#pragma once

#include "tileveil_tb.hpp"
#include "frame.hpp"
#include "tileveil_regmap.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>

class HwTileVeil {
public:
    HwTileVeil() { tb_.reset(); reset_axis(); }
    ~HwTileVeil() = default;

    // Stop/flush the core before the toolkit rewrites CSRs and RAM apertures.
    void begin_update() {
        reset_axis();
        tb_.write(tileveil::regs::kRegCtrl, 0);
        for (int i = 0; i < 4; ++i) tb_.step();
    }

    // TileVeil-compatible register/aperture write path.
    void write(uint32_t offset, uint32_t value) {
        if (offset == tileveil::regs::kRegGeomW)
            geom_w_ = value;
        else if (offset == tileveil::regs::kRegGeomH)
            geom_h_ = value;
        tb_.write(offset, value);
    }

    uint32_t read(uint32_t offset) {
        return tb_.read(offset);
    }

    uint32_t status() {
        return tb_.read(tileveil::regs::kRegStatus);
    }

    // Capture one generate-mode frame from m_axis.
    void render_frame(tileveil::Frame& out) {
        const int w = static_cast<int>(geom_w_);
        const int h = static_cast<int>(geom_h_);
        if (w <= 0 || h <= 0 || w > tileveil::regs::kMaxW ||
            h > tileveil::regs::kMaxH) {
            out = tileveil::Frame();
            finish_frame();
            return;
        }
        out.resize(w, h);
        capture_generate(w, h, out);
        finish_frame();
    }

    // Drive `base` into s_axis while capturing the blended overlay output.
    void render_overlay_frame(const tileveil::Frame& base, tileveil::Frame& out) {
        const int w = static_cast<int>(geom_w_);
        const int h = static_cast<int>(geom_h_);
        if (w <= 0 || h <= 0 || w > tileveil::regs::kMaxW ||
            h > tileveil::regs::kMaxH) {
            out = tileveil::Frame();
            finish_frame();
            return;
        }
        out.resize(w, h);
        capture_overlay(base, w, h, out);
        finish_frame();
    }

    int errors() const { return errors_; }

private:
    void reset_axis() {
        tb_.dut->m_axis_tready = 0;
        tb_.dut->s_axis_tvalid = 0;
        tb_.dut->s_axis_tdata  = 0;
        tb_.dut->s_axis_tuser  = 0;
        tb_.dut->s_axis_tlast  = 0;
    }

    void finish_frame() {
        reset_axis();
        tb_.write(tileveil::regs::kRegCtrl, 0);
        for (int i = 0; i < 4; ++i) tb_.step();
    }

    void fail(const char* what) {
        if (errors_ < 8) std::fprintf(stderr, "HwTileVeil: %s\n", what);
        ++errors_;
    }

    int timeout_cycles(int w, int h) const {
        const long long pixels = static_cast<long long>(w) * h;
        const long long scaled = pixels * 8;
        return static_cast<int>(std::max<long long>(2000000, scaled));
    }

    void capture_generate(int w, int h, tileveil::Frame& out) {
        const int total = w * h;
        const int max_cycles = timeout_cycles(w, h);
        int got = 0;
        int cycles = 0;
        bool framing_reported = false;

        tb_.dut->s_axis_tvalid = 0;
        tb_.dut->s_axis_tdata = 0;
        tb_.dut->s_axis_tuser = 0;
        tb_.dut->s_axis_tlast = 0;

        while (got < total && cycles < max_cycles) {
            ++cycles;
            tb_.dut->m_axis_tready = 1;
            tb_.settle();

            const bool v = tb_.dut->m_axis_tvalid;
            const uint32_t d = tb_.dut->m_axis_tdata;
            const bool u = tb_.dut->m_axis_tuser;
            const bool l = tb_.dut->m_axis_tlast;
            const bool hs = v;  // m_axis_tready is 1

            tb_.rise();
            tb_.low();

            if (hs) {
                const int x = got % w;
                const int y = got / w;
                if (!framing_reported) {
                    if (got == 0 && !u) {
                        fail("generate tuser missing on first pixel");
                        framing_reported = true;
                    } else if (got != 0 && u) {
                        fail("generate tuser asserted mid-frame");
                        framing_reported = true;
                    } else if (l != (x == w - 1)) {
                        fail("generate tlast mismatch");
                        framing_reported = true;
                    }
                }
                out.set(x, y, d & 0xFFFFFFu);
                ++got;
            }
        }
        if (got != total) fail("generate capture timeout");
        tb_.dut->m_axis_tready = 0;
        tb_.settle();
    }

    void capture_overlay(const tileveil::Frame& base, int w, int h,
                         tileveil::Frame& out) {
        const int total = w * h;
        const int max_cycles = timeout_cycles(w, h);
        int in_idx = 0;
        int got = 0;
        int cycles = 0;
        bool framing_reported = false;

        while (got < total && cycles < max_cycles) {
            ++cycles;
            tb_.dut->m_axis_tready = 1;

            if (in_idx < total) {
                const int ix = in_idx % w;
                const int iy = in_idx / w;
                tb_.dut->s_axis_tvalid = 1;
                tb_.dut->s_axis_tdata = base.get(ix, iy) & 0xFFFFFFu;
                tb_.dut->s_axis_tuser = (in_idx == 0) ? 1 : 0;
                tb_.dut->s_axis_tlast = (ix == w - 1) ? 1 : 0;
            } else {
                tb_.dut->s_axis_tvalid = 0;
                tb_.dut->s_axis_tdata = 0;
                tb_.dut->s_axis_tuser = 0;
                tb_.dut->s_axis_tlast = 0;
            }

            tb_.settle();
            const bool in_hs = tb_.dut->s_axis_tvalid && tb_.dut->s_axis_tready;
            const bool v = tb_.dut->m_axis_tvalid;
            const uint32_t d = tb_.dut->m_axis_tdata;
            const bool u = tb_.dut->m_axis_tuser;
            const bool l = tb_.dut->m_axis_tlast;
            const bool hs = v;  // m_axis_tready is 1

            tb_.rise();
            tb_.low();

            if (in_hs) ++in_idx;
            if (hs) {
                const int x = got % w;
                const int y = got / w;
                if (!framing_reported) {
                    if (got == 0 && !u) {
                        fail("overlay tuser missing on first pixel");
                        framing_reported = true;
                    } else if (got != 0 && u) {
                        fail("overlay tuser asserted mid-frame");
                        framing_reported = true;
                    } else if (l != (x == w - 1)) {
                        fail("overlay tlast mismatch");
                        framing_reported = true;
                    }
                }
                out.set(x, y, d & 0xFFFFFFu);
                ++got;
            }
        }
        if (got != total) fail("overlay output capture timeout");
        if (in_idx != total) fail("overlay base stream not fully consumed");
        tb_.dut->m_axis_tready = 0;
        tb_.dut->s_axis_tvalid = 0;
        tb_.dut->s_axis_tdata = 0;
        tb_.dut->s_axis_tuser = 0;
        tb_.dut->s_axis_tlast = 0;
        tb_.settle();
    }

    TileVeilTb tb_;
    uint32_t geom_w_ = 0;
    uint32_t geom_h_ = 0;
    int errors_ = 0;
};
