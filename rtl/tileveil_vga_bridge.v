// tileveil_vga_bridge.v — small AXI4-Stream-to-VGA demo bridge.
//
// Generation-mode only: consumes active pixels from tileveil_top m_axis
// (`tuser` at frame start, `tlast` at active-line end) into two line buffers
// and emits a fixed 640x480@60-style VGA raster with negative HSYNC/VSYNC.
//
// The core remains stream-timed; production video systems should use their
// normal AXI4-Stream-to-Video/VTC path. This bridge exists for standalone
// generation demos and expects GEOM_W/H = H_ACTIVE/V_ACTIVE.
//
// Pixel clock is nominally 25.175 MHz for 640x480@60; the bridge itself only
// uses the supplied clock.

module tileveil_vga_bridge #(
    parameter H_ACTIVE = 640,
    parameter H_FP     = 16,
    parameter H_SYNC   = 96,
    parameter H_BP     = 48,
    parameter V_ACTIVE = 480,
    parameter V_FP     = 10,
    parameter V_SYNC   = 2,
    parameter V_BP     = 33,
    parameter MEM_AW   = 11
) (
    input  wire        clk,
    input  wire        rst_n,

    // Active-pixel stream from tileveil_top (generation mode).
    input  wire [23:0] s_axis_tdata,
    input  wire        s_axis_tvalid,
    output wire        s_axis_tready,
    input  wire        s_axis_tuser,
    input  wire        s_axis_tlast,

    // VGA output.
    output wire [7:0]  vga_r,
    output wire [7:0]  vga_g,
    output wire [7:0]  vga_b,
    output wire        vga_hsync,
    output wire        vga_vsync,
    output wire        vga_de
);

    localparam H_TOTAL = H_ACTIVE + H_FP + H_SYNC + H_BP;
    localparam V_TOTAL = V_ACTIVE + V_FP + V_SYNC + V_BP;
    localparam H_SYNC_START = H_ACTIVE + H_FP;
    localparam H_SYNC_END   = H_SYNC_START + H_SYNC;
    localparam V_SYNC_START = V_ACTIVE + V_FP;
    localparam V_SYNC_END   = V_SYNC_START + V_SYNC;

    localparam [1:0] V_IDLE = 2'd0;
    localparam [1:0] V_RUN  = 2'd1;

    reg [23:0] line_mem [0:2*H_ACTIVE-1];
    reg [23:0] rd_data;

    reg [1:0]  line_full;
    reg [1:0]  line_start;
    reg        wr_bank;
    reg [15:0] wr_x;
    reg        rd_bank;

    reg [1:0]  state;
    reg [15:0] h_cnt;
    reg [15:0] v_cnt;

    // -----------------------------------------------------------------------
    // Input side: fill one of two line buffers per incoming active line.
    // -----------------------------------------------------------------------
    assign s_axis_tready = rst_n && !line_full[wr_bank];

    wire wr_fire = s_axis_tvalid && s_axis_tready;
    wire wr_is_last = (wr_x == (H_ACTIVE - 1)) || s_axis_tlast;

    // -----------------------------------------------------------------------
    // Output side: 640x480 raster timing and line-buffer prefetch.
    // -----------------------------------------------------------------------
    wire line_active = (v_cnt < V_ACTIVE);
    wire pix_active  = (h_cnt < H_ACTIVE);
    wire frame_run   = (state == V_RUN);

    // Release the displayed bank after its last active pixel has been issued.
    wire rd_release = frame_run && line_active && pix_active &&
                      (h_cnt == (H_ACTIVE - 1));

    // At the final hblank cycle, prefetch the next active line (or the next
    // frame's first line) from the next bank. If it is not ready yet, hold at
    // the end of the blanking interval until the producer catches up.
    wire end_of_line = (h_cnt == (H_TOTAL - 1));
    wire next_line_active = (v_cnt < (V_ACTIVE - 1));
    wire next_frame_line = (v_cnt == (V_TOTAL - 1));
    wire next_line_ready = line_full[rd_bank];

    wire prefetch_idle = (state == V_IDLE) && line_full[rd_bank] &&
                         line_start[rd_bank];
    wire prefetch_hline = frame_run && pix_active &&
                          (h_cnt < (H_ACTIVE - 1));
    wire prefetch_next = frame_run && end_of_line &&
                         (next_line_active ? line_full[rd_bank] :
                          next_frame_line ? (line_full[rd_bank] &&
                                             line_start[rd_bank]) : 1'b0);

    wire rd_en = prefetch_idle || prefetch_hline || prefetch_next;
    wire [MEM_AW-1:0] rd_x =
        prefetch_hline ? (h_cnt[MEM_AW-1:0] + 1'b1) : {MEM_AW{1'b0}};
    wire [MEM_AW-1:0] rd_addr =
        (rd_bank ? H_ACTIVE : 0) + rd_x;
    wire [MEM_AW-1:0] wr_addr =
        (wr_bank ? H_ACTIVE : 0) + wr_x[MEM_AW-1:0];

    always @(posedge clk) begin
        if (wr_fire)
            line_mem[wr_addr] <= s_axis_tdata;
        if (rd_en)
            rd_data <= line_mem[rd_addr];
    end

    assign vga_de = frame_run && line_active && pix_active;
    assign vga_r  = vga_de ? rd_data[23:16] : 8'h00;
    assign vga_g  = vga_de ? rd_data[15:8]  : 8'h00;
    assign vga_b  = vga_de ? rd_data[7:0]   : 8'h00;

    assign vga_hsync = !(frame_run && (h_cnt >= H_SYNC_START) &&
                         (h_cnt < H_SYNC_END));
    assign vga_vsync = !(frame_run && (v_cnt >= V_SYNC_START) &&
                         (v_cnt < V_SYNC_END));

    always @(posedge clk) begin
        if (!rst_n) begin
            line_full  <= 2'b00;
            line_start <= 2'b00;
            wr_bank    <= 1'b0;
            wr_x       <= 16'd0;
            rd_bank    <= 1'b0;
            state      <= V_IDLE;
            h_cnt      <= 16'd0;
            v_cnt      <= 16'd0;
            rd_data    <= 24'd0;
        end else begin
            // Input line-buffer writer.
            if (wr_fire) begin
                if (wr_x == 16'd0)
                    line_start[wr_bank] <= s_axis_tuser;

                if (wr_is_last) begin
                    line_full[wr_bank] <= 1'b1;
                    wr_bank            <= ~wr_bank;
                    wr_x               <= 16'd0;
                end else begin
                    wr_x <= wr_x + 16'd1;
                end
            end

            // Output raster / line-buffer release.
            if (rd_release) begin
                line_full[rd_bank] <= 1'b0;
                rd_bank            <= ~rd_bank;
            end

            case (state)
                V_IDLE: begin
                    h_cnt <= 16'd0;
                    v_cnt <= 16'd0;
                    if (prefetch_idle)
                        state <= V_RUN;
                end

                V_RUN: begin
                    if (end_of_line) begin
                        if (next_line_active) begin
                            if (next_line_ready) begin
                                h_cnt <= 16'd0;
                                v_cnt <= v_cnt + 16'd1;
                            end
                        end else if (next_frame_line) begin
                            if (line_full[rd_bank] && line_start[rd_bank]) begin
                                h_cnt <= 16'd0;
                                v_cnt <= 16'd0;
                            end
                        end else begin
                            h_cnt <= 16'd0;
                            v_cnt <= v_cnt + 16'd1;
                        end
                    end else begin
                        h_cnt <= h_cnt + 16'd1;
                    end
                end

                default: state <= V_IDLE;
            endcase
        end
    end

endmodule
