// tb_vga.cpp — integration test for tileveil_vga_top: generation-mode
// AXI4-Lite setup -> TileVeil core -> VGA bridge -> 640x480 active frame.
//
// Verifies the captured active pixels against the golden TileVeil model and
// checks standard 640x480 VGA timing (800-clock lines, 96-clock HSYNC,
// 1600-clock VSYNC, 420000-clock frame overlap).

#include "Vtileveil_vga_top.h"
#include "verilated.h"
#include "tileveil.hpp"
#include "tileveil_regmap.hpp"

#include <cstdint>
#include <cstdio>
#include <vector>

using namespace tileveil;
using namespace tileveil::regs;

static int g_fail = 0;

static void check(bool cond, const char* what) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_fail;
    }
}

static std::vector<uint8_t> tile4(uint8_t v) {
    return std::vector<uint8_t>(32, static_cast<uint8_t>((v << 4) | v));
}

struct VgaRig {
    Vtileveil_vga_top* dut;
    TileVeil model;

    VgaRig() : dut(new Vtileveil_vga_top) {
        init();
        dut->eval();
    }
    ~VgaRig() { delete dut; }

    void init() {
        dut->aclk = 0;
        dut->areset_n = 0;
        dut->s_axil_awaddr = 0;
        dut->s_axil_awprot = 0;
        dut->s_axil_awvalid = 0;
        dut->s_axil_wdata = 0;
        dut->s_axil_wstrb = 0;
        dut->s_axil_wvalid = 0;
        dut->s_axil_bready = 0;
        dut->s_axil_araddr = 0;
        dut->s_axil_arprot = 0;
        dut->s_axil_arvalid = 0;
        dut->s_axil_rready = 0;
    }

    void settle() { dut->aclk = 0; dut->eval(); }
    void rise()   { dut->aclk = 1; dut->eval(); }
    void low()    { dut->aclk = 0; dut->eval(); }
    void step() {
        dut->aclk = 0; dut->eval();
        dut->aclk = 1; dut->eval();
        dut->aclk = 0; dut->eval();
    }

    void reset() {
        init();
        dut->areset_n = 0;
        for (int i = 0; i < 4; ++i) step();
        dut->areset_n = 1;
        step();
    }

    void write(uint32_t addr, uint32_t data) {
        bool aw_done = false, w_done = false, b_done = false;
        for (int cyc = 0; cyc < 128 && !b_done; ++cyc) {
            dut->s_axil_awaddr  = addr;
            dut->s_axil_awprot  = 0;
            dut->s_axil_awvalid = aw_done ? 0 : 1;
            dut->s_axil_wdata   = data;
            dut->s_axil_wstrb   = 0xF;
            dut->s_axil_wvalid  = w_done ? 0 : 1;
            dut->s_axil_bready  = 1;

            settle();
            bool aw_hs = dut->s_axil_awvalid && dut->s_axil_awready;
            bool w_hs  = dut->s_axil_wvalid  && dut->s_axil_wready;
            bool b_hs  = dut->s_axil_bvalid  && dut->s_axil_bready;
            uint32_t bresp = dut->s_axil_bresp;

            rise();
            low();

            if (aw_hs) aw_done = true;
            if (w_hs)  w_done  = true;
            if (b_hs) {
                check(bresp == 0, "AXI-Lite write BRESP != OKAY");
                b_done = true;
            }
        }
        check(b_done, "AXI-Lite write timeout");
        dut->s_axil_awvalid = 0;
        dut->s_axil_wvalid = 0;
        dut->s_axil_bready = 0;
        dut->aclk = 0;
        dut->eval();
    }

    uint32_t read(uint32_t addr) {
        bool ar_done = false, r_done = false;
        uint32_t value = 0;
        for (int cyc = 0; cyc < 128 && !r_done; ++cyc) {
            dut->s_axil_araddr  = addr;
            dut->s_axil_arprot  = 0;
            dut->s_axil_arvalid = ar_done ? 0 : 1;
            dut->s_axil_rready  = 1;

            settle();
            bool ar_hs = dut->s_axil_arvalid && dut->s_axil_arready;
            bool r_hs  = dut->s_axil_rvalid  && dut->s_axil_rready;
            uint32_t rd    = dut->s_axil_rdata;
            uint32_t rresp = dut->s_axil_rresp;

            rise();
            low();

            if (ar_hs) ar_done = true;
            if (r_hs) {
                check(rresp == 0, "AXI-Lite read RRESP != OKAY");
                value = rd;
                r_done = true;
            }
        }
        check(r_done, "AXI-Lite read timeout");
        dut->s_axil_arvalid = 0;
        dut->s_axil_rready = 0;
        dut->aclk = 0;
        dut->eval();
        return value;
    }

    void wr(uint32_t addr, uint32_t val) {
        write(addr, val);
        model.write(addr, val);
    }

    void pal(int idx, uint32_t rgbv, uint8_t a = 255) {
        wr(kRegClutWr, static_cast<uint32_t>(idx));
        wr(kRegClutData, (static_cast<uint32_t>(a) << 24) | (rgbv & 0xFFFFFFu));
    }

    void pat(int base, const std::vector<uint8_t>& bytes) {
        wr(kRegPatWr, static_cast<uint32_t>(base));
        for (uint8_t b : bytes) wr(kRegPatData, b);
    }

    void map(int idx, uint16_t e) {
        wr(kRegMapWr, static_cast<uint32_t>(idx));
        wr(kRegMapData, e);
    }
};

static void test_vga_frame() {
    VgaRig rig;
    rig.reset();

    check(rig.read(kRegId) == kId, "VGA top ID read");

    const int W = 640;
    const int H = 480;
    const int HC = 800;
    const int VC = 525;

    rig.pal(0, 0x102030, 255);   // backdrop
    rig.pal(1, 0xE04020, 255);   // tile 1
    rig.pal(2, 0x20C040, 255);   // tile 2
    rig.pat(0, tile4(0));        // tile 0 sentinel
    rig.pat(32, tile4(1));       // 8x8 4bpp tile 1
    rig.pat(64, tile4(2));       // 8x8 4bpp tile 2

    // Sparse active cells on an otherwise transparent backdrop.
    rig.map(10 * 80 + 10, 1);
    rig.map(10 * 80 + 11, 2);
    rig.map(50 * 80 + 70, 1);

    rig.wr(kRegBgBase + kRegBgMapBase, 0);
    rig.wr(kRegBgBase + kRegBgPatBase, 0);
    rig.wr(kRegBgBase + kRegBgScrollX, 0);
    rig.wr(kRegBgBase + kRegBgScrollY, 0);
    rig.wr(kRegBgBase + kRegBgMapW, 80);
    rig.wr(kRegBgBase + kRegBgMapH, 60);
    rig.wr(kRegBgBase + kRegBgStrideReg, 80);
    rig.wr(kRegBgBase + kRegBgAlpha, 255);
    rig.wr(kRegGeomW, W);
    rig.wr(kRegGeomH, H);
    rig.wr(kRegBgEnable, kBgEn0);

    // Start generation.
    rig.wr(kRegCtrl, kCtrlEnable | (kMode8 << kCtrlModeShift));

    Frame expected;
    rig.model.render_frame(expected);

    Frame got(W, H);
    int cycles = 0;
    int max_cycles = 2000000;
    bool started = false;
    bool frame_done = false;
    bool next_started = false;
    int x = 0, y = 0;
    bool prev_de = false;
    bool prev_hs = true, prev_vs = true;
    int last_hs_fall = -1;
    int hs_fall = -1;
    int vs_fall = -1;
    int first_pixel_cycle = -1;
    int next_frame_cycle = -1;

    while (!next_started && cycles < max_cycles) {
        rig.step();
        ++cycles;

        bool de = rig.dut->vga_de;
        bool hs = rig.dut->vga_hsync;
        bool vs = rig.dut->vga_vsync;
        uint32_t pix = (static_cast<uint32_t>(rig.dut->vga_r) << 16) |
                       (static_cast<uint32_t>(rig.dut->vga_g) << 8) |
                       static_cast<uint32_t>(rig.dut->vga_b);

        if (started) {
            if (prev_hs && !hs) {
                if (last_hs_fall >= 0)
                    check(cycles - last_hs_fall == HC, "HSYNC period != 800");
                last_hs_fall = cycles;
                hs_fall = cycles;
            }
            if (!prev_hs && hs)
                check(cycles - hs_fall == 96, "HSYNC low width != 96");

            if (!vs && prev_vs)
                vs_fall = cycles;
            if (vs && !prev_vs && vs_fall >= 0)
                check(cycles - vs_fall == 1600, "VSYNC low width != 1600");
        }

        if (de) {
            if (!started) {
                started = true;
                first_pixel_cycle = cycles;
                x = 0;
                y = 0;
            }
            if (!frame_done) {
                check(x == 0 || x < W, "active line overflow");
                if (x >= 0 && x < W && y >= 0 && y < H)
                    got.set(x, y, pix);
                ++x;
            } else {
                next_frame_cycle = cycles;
                next_started = true;
            }
        } else if (prev_de) {
            if (!frame_done) {
                check(x == W, "active line width != 640");
                x = 0;
                ++y;
                if (y == H)
                    frame_done = true;
            }
        }

        prev_de = de;
        prev_hs = hs;
        prev_vs = vs;
    }

    check(started, "VGA frame did not start");
    check(frame_done, "VGA frame did not finish");
    check(next_started, "next VGA frame did not start");
    check(cycles < max_cycles, "VGA capture timeout");
    if (started && next_started)
        check(next_frame_cycle - first_pixel_cycle == HC * VC,
              "frame overlap != 420000 cycles");

    int diffs = 0;
    int first_x = -1, first_y = -1;
    uint32_t first_got = 0, first_exp = 0;
    for (int yy = 0; yy < H; ++yy) {
        for (int xx = 0; xx < W; ++xx) {
            uint32_t a = got.get(xx, yy);
            uint32_t b = expected.get(xx, yy);
            if (a != b) {
                if (diffs == 0) {
                    first_x = xx; first_y = yy; first_got = a; first_exp = b;
                }
                ++diffs;
            }
        }
    }
    if (diffs != 0) {
        std::fprintf(stderr,
                     "FAIL: VGA pixel mismatch (%d), first at (%d,%d): "
                     "vga=%06X model=%06X\n",
                     diffs, first_x, first_y, first_got, first_exp);
        ++g_fail;
    }
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    test_vga_frame();
    if (g_fail != 0) {
        std::fprintf(stderr, "rtl_tileveil_vga: %d failure(s)\n", g_fail);
        return 1;
    }
    std::printf("rtl_tileveil_vga: PASS\n");
    return 0;
}
