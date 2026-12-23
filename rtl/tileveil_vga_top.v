// tileveil_vga_top.v — standalone generation-only VGA demo wrapper.
//
// Instantiates the regular TileVeil core with a 640-pixel line width and
// connects its generate-mode AXI4-Stream output to tileveil_vga_bridge.
// Software must configure GEOM_W=640, GEOM_H=480 and generation mode (CTRL.MODE=0)
// before enabling the core. For real video systems use the normal AXI4-Stream
// video output path and an external VTC / AXI4-Stream-to-Video Out core.

module tileveil_vga_top #(
    parameter MAX_W       = 640,
    parameter LINE_ADDR_W = 10
) (
    input  wire        aclk,
    input  wire        areset_n,

    // AXI4-Lite slave (same CSR map as tileveil_top)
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

    // 640x480 VGA output (negative HSYNC/VSYNC, active-high DE)
    output wire [7:0]  vga_r,
    output wire [7:0]  vga_g,
    output wire [7:0]  vga_b,
    output wire        vga_hsync,
    output wire        vga_vsync,
    output wire        vga_de
);

    wire [23:0] m_axis_tdata;
    wire        m_axis_tvalid;
    wire        m_axis_tready;
    wire        m_axis_tuser;
    wire        m_axis_tlast;

    tileveil_top #(
        .MAX_W         (MAX_W),
        .LINE_ADDR_W   (LINE_ADDR_W),
        .GENERATE_ONLY (1)
    ) u_core (
        .aclk                (aclk),
        .areset_n            (areset_n),

        .s_axil_awaddr       (s_axil_awaddr),
        .s_axil_awprot       (s_axil_awprot),
        .s_axil_awvalid      (s_axil_awvalid),
        .s_axil_awready      (s_axil_awready),
        .s_axil_wdata        (s_axil_wdata),
        .s_axil_wstrb        (s_axil_wstrb),
        .s_axil_wvalid       (s_axil_wvalid),
        .s_axil_wready       (s_axil_wready),
        .s_axil_bresp        (s_axil_bresp),
        .s_axil_bvalid       (s_axil_bvalid),
        .s_axil_bready       (s_axil_bready),
        .s_axil_araddr       (s_axil_araddr),
        .s_axil_arprot       (s_axil_arprot),
        .s_axil_arvalid      (s_axil_arvalid),
        .s_axil_arready      (s_axil_arready),
        .s_axil_rdata        (s_axil_rdata),
        .s_axil_rresp        (s_axil_rresp),
        .s_axil_rvalid       (s_axil_rvalid),
        .s_axil_rready       (s_axil_rready),

        .s_axis_tdata        (24'd0),
        .s_axis_tvalid       (1'b0),
        .s_axis_tready       (),
        .s_axis_tuser        (1'b0),
        .s_axis_tlast        (1'b0),
        .m_axis_tdata        (m_axis_tdata),
        .m_axis_tvalid       (m_axis_tvalid),
        .m_axis_tready       (m_axis_tready),
        .m_axis_tuser        (m_axis_tuser),
        .m_axis_tlast        (m_axis_tlast)
    );

    tileveil_vga_bridge u_bridge (
        .clk           (aclk),
        .rst_n         (areset_n),
        .s_axis_tdata  (m_axis_tdata),
        .s_axis_tvalid (m_axis_tvalid),
        .s_axis_tready (m_axis_tready),
        .s_axis_tuser  (m_axis_tuser),
        .s_axis_tlast  (m_axis_tlast),
        .vga_r         (vga_r),
        .vga_g         (vga_g),
        .vga_b         (vga_b),
        .vga_hsync     (vga_hsync),
        .vga_vsync     (vga_vsync),
        .vga_de        (vga_de)
    );

endmodule
