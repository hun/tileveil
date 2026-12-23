// tileveil_top.v — TileVeil top level.
//
// Compact AXI4-Lite CSR block (Cheby), write apertures, working-set RAMs
// (map 8192x16, packed pattern 1024x64 with byte writes, palette 512x32,
// 32-entry OAM XY 32-bit plus 9-bit attributes), the TileVeil scanline core,
// and a small stream output FIFO. See README.md and docs/ARCHITECTURE.md.

module tileveil_top #(
    parameter MAX_W         = 1920,
    parameter LINE_ADDR_W   = 11,
    parameter GENERATE_ONLY = 0
) (
    input  wire        aclk,
    input  wire        areset_n,

    // AXI4-Lite slave
    input  wire [11:0] s_axil_awaddr,
    input  wire [2:0]  s_axil_awprot,
    input  wire        s_axil_awvalid,
    output wire        s_axil_awready,
    input  wire [31:0] s_axil_wdata,
    input  wire [3:0]  s_axil_wstrb,
    input  wire        s_axil_wvalid,
    output wire        s_axil_wready,
    output wire [1:0]  s_axil_bresp,
    output wire        s_axil_bvalid,
    input  wire        s_axil_bready,
    input  wire [11:0] s_axil_araddr,
    input  wire [2:0]  s_axil_arprot,
    input  wire        s_axil_arvalid,
    output wire        s_axil_arready,
    output wire [31:0] s_axil_rdata,
    output wire [1:0]  s_axil_rresp,
    output wire        s_axil_rvalid,
    input  wire        s_axil_rready,

    // AXI4-Stream base video input (overlay mode)
    input  wire [23:0] s_axis_tdata,
    input  wire        s_axis_tvalid,
    output wire        s_axis_tready,
    input  wire        s_axis_tuser,
    input  wire        s_axis_tlast,

    // AXI4-Stream composed output
    output wire [23:0] m_axis_tdata,
    output wire        m_axis_tvalid,
    input  wire        m_axis_tready,
    output wire        m_axis_tuser,
    output wire        m_axis_tlast
);

    // -----------------------------------------------------------------------
    // CSR block
    // -----------------------------------------------------------------------
    wire        ctrl_enable, ctrl_mode, ctrl_bypass;
    wire [1:0]  ctrl_mode_sel;
    wire [31:0] geom_w, geom_h;
    wire        bg_en0, bg_en1, bg_tile16_0, bg_tile16_1;
    wire        sprite_en, sprite_pal_bank;
    wire [31:0] spr_pat_base;
    wire [15:0] bg0_map_base, bg0_pat_base, bg0_scroll_x, bg0_scroll_y;
    wire [15:0] bg0_map_w, bg0_map_h, bg0_stride;
    wire [7:0]  bg0_alpha;
    wire [1:0]  bg0_pal_bank;
    wire [15:0] bg1_map_base, bg1_pat_base, bg1_scroll_x, bg1_scroll_y;
    wire [15:0] bg1_map_w, bg1_map_h, bg1_stride;
    wire [7:0]  bg1_alpha;
    wire [1:0]  bg1_pal_bank;

    wire [31:0] clut_wr, clut_data;
    wire        clut_wr_stb, clut_data_stb;
    wire [31:0] map_wr, map_data;
    wire        map_wr_stb, map_data_stb;
    wire [31:0] pat_wr, pat_data;
    wire        pat_wr_stb, pat_data_stb;
    wire [31:0] oam_wr, oam_data;
    wire        oam_wr_stb, oam_data_stb;
    wire [31:0] oam_attr_wr, oam_attr_data;
    wire        oam_attr_wr_stb, oam_attr_data_stb;

    wire        core_active, core_busy, frame_toggle;
    wire [31:0] status_bus = {29'd0, frame_toggle, core_busy, core_active};

    tileveil_regs u_regs (
        .aclk                (aclk),
        .areset_n            (areset_n),

        .awvalid             (s_axil_awvalid),
        .awready             (s_axil_awready),
        .awaddr              (s_axil_awaddr),
        .awprot              (s_axil_awprot),
        .wvalid              (s_axil_wvalid),
        .wready              (s_axil_wready),
        .wdata               (s_axil_wdata),
        .wstrb               (s_axil_wstrb),
        .bvalid              (s_axil_bvalid),
        .bready              (s_axil_bready),
        .bresp               (s_axil_bresp),
        .arvalid             (s_axil_arvalid),
        .arready             (s_axil_arready),
        .araddr              (s_axil_araddr),
        .arprot              (s_axil_arprot),
        .rvalid              (s_axil_rvalid),
        .rready              (s_axil_rready),
        .rdata               (s_axil_rdata),
        .rresp               (s_axil_rresp),

        .CTRL_ENABLE_o       (ctrl_enable),
        .CTRL_MODE_o         (ctrl_mode),
        .CTRL_BYPASS_o       (ctrl_bypass),
        .CTRL_MODE_SEL_o     (ctrl_mode_sel),
        .STATUS_i            (status_bus),
        .GEOM_W_o            (geom_w),
        .GEOM_H_o            (geom_h),
        .BG_ENABLE_BG0_o     (bg_en0),
        .BG_ENABLE_BG1_o     (bg_en1),
        .BG_ENABLE_BG0_TILE16_o (bg_tile16_0),
        .BG_ENABLE_BG1_TILE16_o (bg_tile16_1),
        .SPRITE_CTRL_ENABLE_o(sprite_en),
        .SPRITE_CTRL_PAL_BANK_o(sprite_pal_bank),
        .SPR_PAT_BASE_o      (spr_pat_base),
        .BG0_MAP_BASE_INDEX_o(bg0_map_base),
        .BG0_PAT_BASE_OFFSET_o(bg0_pat_base),
        .BG0_SCROLL_X_SCROLL_o(bg0_scroll_x),
        .BG0_SCROLL_Y_SCROLL_o(bg0_scroll_y),
        .BG0_MAP_W_VALUE_o   (bg0_map_w),
        .BG0_MAP_H_VALUE_o   (bg0_map_h),
        .BG0_STRIDE_VALUE_o  (bg0_stride),
        .BG0_ALPHA_ALPHA_o   (bg0_alpha),
        .BG0_ALPHA_PAL_BANK_o(bg0_pal_bank),
        .BG1_MAP_BASE_INDEX_o(bg1_map_base),
        .BG1_PAT_BASE_OFFSET_o(bg1_pat_base),
        .BG1_SCROLL_X_SCROLL_o(bg1_scroll_x),
        .BG1_SCROLL_Y_SCROLL_o(bg1_scroll_y),
        .BG1_MAP_W_VALUE_o   (bg1_map_w),
        .BG1_MAP_H_VALUE_o   (bg1_map_h),
        .BG1_STRIDE_VALUE_o  (bg1_stride),
        .BG1_ALPHA_ALPHA_o   (bg1_alpha),
        .BG1_ALPHA_PAL_BANK_o(bg1_pal_bank),
        .CLUT_WR_o           (clut_wr),
        .CLUT_WR_wr_o        (clut_wr_stb),
        .CLUT_DATA_o         (clut_data),
        .CLUT_DATA_wr_o      (clut_data_stb),
        .MAP_WR_o            (map_wr),
        .MAP_WR_wr_o         (map_wr_stb),
        .MAP_DATA_o          (map_data),
        .MAP_DATA_wr_o       (map_data_stb),
        .PAT_WR_o            (pat_wr),
        .PAT_WR_wr_o         (pat_wr_stb),
        .PAT_DATA_o          (pat_data),
        .PAT_DATA_wr_o       (pat_data_stb),
        .OAM_WR_o            (oam_wr),
        .OAM_WR_wr_o         (oam_wr_stb),
        .OAM_DATA_o          (oam_data),
        .OAM_DATA_wr_o       (oam_data_stb),
        .OAM_ATTR_WR_o       (oam_attr_wr),
        .OAM_ATTR_WR_wr_o    (oam_attr_wr_stb),
        .OAM_ATTR_DATA_o     (oam_attr_data),
        .OAM_ATTR_DATA_wr_o  (oam_attr_data_stb)
    );

    // -----------------------------------------------------------------------
    // Apertures
    // -----------------------------------------------------------------------
    wire        clut_we, map_we, pat_we, oam_we, oam_attr_we;
    wire [8:0]  clut_addr;
    wire [31:0] clut_wdata;
    wire [12:0] map_addr;
    wire [15:0] map_wdata;
    wire [12:0] pat_addr;
    wire [7:0]  pat_wdata;
    wire [4:0]  oam_addr;
    wire [31:0] oam_wdata;
    wire [4:0]  oam_attr_addr;
    wire [31:0] oam_attr_wdata;

    tileveil_aperture u_aperture (
        .clk              (aclk),
        .rst_n            (areset_n),
        .clut_idx_i       (clut_wr),
        .clut_idx_wr_i    (clut_wr_stb),
        .clut_data_i      (clut_data),
        .clut_data_wr_i   (clut_data_stb),
        .clut_we_o        (clut_we),
        .clut_addr_o      (clut_addr),
        .clut_data_o      (clut_wdata),
        .map_idx_i        (map_wr),
        .map_idx_wr_i     (map_wr_stb),
        .map_data_i       (map_data),
        .map_data_wr_i    (map_data_stb),
        .map_we_o         (map_we),
        .map_addr_o       (map_addr),
        .map_data_o       (map_wdata),
        .pat_idx_i        (pat_wr),
        .pat_idx_wr_i     (pat_wr_stb),
        .pat_data_i       (pat_data),
        .pat_data_wr_i    (pat_data_stb),
        .pat_we_o         (pat_we),
        .pat_addr_o       (pat_addr),
        .pat_data_o       (pat_wdata),
        .oam_idx_i        (oam_wr),
        .oam_idx_wr_i     (oam_wr_stb),
        .oam_data_i       (oam_data),
        .oam_data_wr_i    (oam_data_stb),
        .oam_we_o         (oam_we),
        .oam_addr_o       (oam_addr),
        .oam_data_o       (oam_wdata),
        .oam_attr_idx_i   (oam_attr_wr),
        .oam_attr_idx_wr_i(oam_attr_wr_stb),
        .oam_attr_data_i  (oam_attr_data),
        .oam_attr_data_wr_i(oam_attr_data_stb),
        .oam_attr_we_o    (oam_attr_we),
        .oam_attr_addr_o  (oam_attr_addr),
        .oam_attr_data_o  (oam_attr_wdata)
    );

    // -----------------------------------------------------------------------
    // Working-set RAMs
    // -----------------------------------------------------------------------
    wire        map_re, pat_re, pal_re;
    wire [12:0] map_raddr;
    wire [9:0]  pat_raddr;
    wire [8:0]  pal_raddr;
    wire [15:0] map_rdata;
    wire [63:0] pat_rdata;
    wire [31:0] pal_rdata;
    wire        core_oam_re;
    wire [4:0]  core_oam_raddr;
    wire [31:0] core_oam_xy;
    wire [8:0]  core_oam_attr;

    tileveil_ram_sdp #(
        .WIDTH(16), .DEPTH(8192), .ADDR_W(13)
    ) u_map_ram (
        .clk   (aclk),
        .we    (map_we),
        .waddr (map_addr),
        .wdata (map_wdata),
        .re    (map_re),
        .raddr (map_raddr),
        .rdata (map_rdata)
    );

    tileveil_pattern_ram u_pattern_ram (
        .clk   (aclk),
        .we    (pat_we),
        .waddr (pat_addr[12:3]),
        .wbyte (pat_addr[2:0]),
        .wdata (pat_wdata),
        .re    (pat_re),
        .raddr (pat_raddr),
        .rdata (pat_rdata)
    );

    tileveil_ram_sdp #(
        .WIDTH(32), .DEPTH(512), .ADDR_W(9)
    ) u_palette_ram (
        .clk   (aclk),
        .we    (clut_we),
        .waddr (clut_addr),
        .wdata (clut_wdata),
        .re    (pal_re),
        .raddr (pal_raddr),
        .rdata (pal_rdata)
    );

    tileveil_ram_sdp #(
        .WIDTH(32), .DEPTH(32), .ADDR_W(5)
    ) u_oam_xy_ram (
        .clk   (aclk),
        .we    (oam_we),
        .waddr (oam_addr),
        .wdata (oam_wdata),
        .re    (core_oam_re),
        .raddr (core_oam_raddr),
        .rdata (core_oam_xy)
    );

    tileveil_ram_sdp #(
        .WIDTH(9), .DEPTH(32), .ADDR_W(5)
    ) u_oam_attr_ram (
        .clk   (aclk),
        .we    (oam_attr_we),
        .waddr (oam_attr_addr),
        .wdata (oam_attr_wdata[8:0]),
        .re    (core_oam_re),
        .raddr (core_oam_raddr),
        .rdata (core_oam_attr)
    );

    // -----------------------------------------------------------------------
    // Core
    // -----------------------------------------------------------------------
    wire [23:0] core_out_data;
    wire        core_out_valid, core_out_ready, core_out_user, core_out_last;

    wire [31:0] bg_map_base_bus = {bg1_map_base, bg0_map_base};
    wire [31:0] bg_pat_base_bus = {bg1_pat_base, bg0_pat_base};
    wire [31:0] bg_scroll_x_bus = {bg1_scroll_x, bg0_scroll_x};
    wire [31:0] bg_scroll_y_bus = {bg1_scroll_y, bg0_scroll_y};
    wire [31:0] bg_map_w_bus    = {bg1_map_w, bg0_map_w};
    wire [31:0] bg_map_h_bus    = {bg1_map_h, bg0_map_h};
    wire [31:0] bg_stride_bus   = {bg1_stride, bg0_stride};
    wire [15:0] bg_alpha_bus    = {bg1_alpha, bg0_alpha};
    wire [3:0]  bg_pal_bank_bus = {bg1_pal_bank, bg0_pal_bank};
    wire [3:0]  bg_enable_bus   = {bg_tile16_1, bg_tile16_0, bg_en1, bg_en0};

    tileveil_core #(
        .MAX_W(MAX_W), .LINE_ADDR_W(LINE_ADDR_W),
        .GENERATE_ONLY(GENERATE_ONLY)
    ) u_core (
        .clk              (aclk),
        .rst_n            (areset_n),
        .ctrl_enable_i    (ctrl_enable),
        .ctrl_overlay_i   (ctrl_mode),
        .ctrl_bypass_i    (ctrl_bypass),
        .ctrl_sprite_en_i (sprite_en),
        .ctrl_mode_sel_i  (ctrl_mode_sel),
        .geom_w_i         (geom_w),
        .geom_h_i         (geom_h),
        .bg_enable_i      (bg_enable_bus),
        .spr_pat_base_i   (spr_pat_base[15:0]),
        .bg_map_base_i    (bg_map_base_bus),
        .bg_pat_base_i    (bg_pat_base_bus),
        .bg_scroll_x_i    (bg_scroll_x_bus),
        .bg_scroll_y_i    (bg_scroll_y_bus),
        .bg_map_w_i       (bg_map_w_bus),
        .bg_map_h_i       (bg_map_h_bus),
        .bg_stride_i      (bg_stride_bus),
        .bg_alpha_i       (bg_alpha_bus),
        .bg_pal_bank_i    (bg_pal_bank_bus),
        .spr_pal_bank_i   (sprite_pal_bank),
        .active_o         (core_active),
        .busy_o           (core_busy),
        .frame_toggle_o   (frame_toggle),
        .map_re_o         (map_re),
        .map_raddr_o      (map_raddr),
        .map_rdata_i      (map_rdata),
        .pat_re_o         (pat_re),
        .pat_raddr_o      (pat_raddr),
        .pat_rdata_i      (pat_rdata),
        .pal_re_o         (pal_re),
        .pal_raddr_o      (pal_raddr),
        .pal_rdata_i      (pal_rdata),
        .oam_re_o         (core_oam_re),
        .oam_raddr_o      (core_oam_raddr),
        .oam_xy_i         (core_oam_xy),
        .oam_attr_i       (core_oam_attr),
        .s_axis_tdata_i   (s_axis_tdata),
        .s_axis_tvalid_i  (s_axis_tvalid),
        .s_axis_tready_o  (s_axis_tready),
        .s_axis_tuser_i   (s_axis_tuser),
        .s_axis_tlast_i   (s_axis_tlast),
        .out_data_o       (core_out_data),
        .out_valid_o      (core_out_valid),
        .out_ready_i      (core_out_ready),
        .out_user_o       (core_out_user),
        .out_last_o       (core_out_last)
    );

    // -----------------------------------------------------------------------
    // Output stream FIFO
    // -----------------------------------------------------------------------
    tileveil_stream_out #(
        .DATA_W(24), .DEPTH(4), .PTR_W(2)
    ) u_stream_out (
        .clk     (aclk),
        .rst_n   (areset_n),
        .flush   (!ctrl_enable),
        .s_valid (core_out_valid),
        .s_ready (core_out_ready),
        .s_data  (core_out_data),
        .s_user  (core_out_user),
        .s_last  (core_out_last),
        .m_valid (m_axis_tvalid),
        .m_ready (m_axis_tready),
        .m_data  (m_axis_tdata),
        .m_user  (m_axis_tuser),
        .m_last  (m_axis_tlast)
    );

endmodule
