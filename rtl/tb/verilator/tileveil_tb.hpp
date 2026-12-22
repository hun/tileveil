// tileveil_tb.hpp — Verilator harness helpers for tileveil_top.
#pragma once

#include "Vtileveil_top.h"
#include "verilated.h"

#include <cstdint>
#include <cstdio>

inline int& tileveil_tb_failures() {
    static int failures = 0;
    return failures;
}

inline void tileveil_check(bool cond, const char* what) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++tileveil_tb_failures();
    }
}

class TileVeilTb {
public:
    TileVeilTb() : dut(new Vtileveil_top) {
        init_inputs();
        dut->eval();
    }
    ~TileVeilTb() { delete dut; }

    void init_inputs() {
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
        dut->s_axis_tdata = 0;
        dut->s_axis_tvalid = 0;
        dut->s_axis_tuser = 0;
        dut->s_axis_tlast = 0;
        dut->m_axis_tready = 0;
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
        init_inputs();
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
                tileveil_check(bresp == 0, "AXI-Lite write BRESP != OKAY");
                b_done = true;
            }
        }
        tileveil_check(b_done, "AXI-Lite write timeout");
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
                tileveil_check(rresp == 0, "AXI-Lite read RRESP != OKAY");
                value = rd;
                r_done = true;
            }
        }
        tileveil_check(r_done, "AXI-Lite read timeout");
        dut->s_axil_arvalid = 0;
        dut->s_axil_rready = 0;
        dut->aclk = 0;
        dut->eval();
        return value;
    }

    Vtileveil_top* dut;
};
