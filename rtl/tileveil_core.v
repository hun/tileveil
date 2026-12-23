// tileveil_core.v — scanline renderer and output engine for TileVeil.
//
// Implements EXT modes 8-11 with sparse transparent-tile fast path, palette
// alpha, 32 4bpp sprites, generate/overlay output, and a shift-add alpha
// blender. The line buffer and sprite line RAM are SDP RAMs internal to the
// core. Map/pattern/palette RAMs and OAM storage live in tileveil_top and are
// accessed through dedicated read ports.

module tileveil_core #(
    parameter MAX_W        = 1920,
    parameter LINE_ADDR_W  = 11,
    parameter GENERATE_ONLY = 0
) (
    input  wire        clk,
    input  wire        rst_n,

    // Raw CSR config (latched internally on CTRL.ENABLE rising edge)
    input  wire        ctrl_enable_i,
    input  wire        ctrl_overlay_i,
    input  wire        ctrl_bypass_i,
    input  wire        ctrl_sprite_en_i,
    input  wire [1:0]  ctrl_mode_sel_i,
    input  wire [31:0] geom_w_i,
    input  wire [31:0] geom_h_i,
    input  wire [3:0]  bg_enable_i,     // bit0 BG0 en, bit1 BG1 en, bit2 BG0 tile16, bit3 BG1 tile16
    input  wire [15:0] spr_pat_base_i,
    input  wire [31:0] bg_map_base_i,   // [15:0] BG0, [31:16] BG1
    input  wire [31:0] bg_pat_base_i,
    input  wire [31:0] bg_scroll_x_i,
    input  wire [31:0] bg_scroll_y_i,
    input  wire [31:0] bg_map_w_i,
    input  wire [31:0] bg_map_h_i,
    input  wire [31:0] bg_stride_i,
    input  wire [15:0] bg_alpha_i,      // [7:0] BG0, [15:8] BG1
    input  wire [3:0]  bg_pal_bank_i,   // [1:0] BG0, [3:2] BG1
    input  wire        spr_pal_bank_i,  // global sprite palette bank high bit

    // Status
    output wire        active_o,
    output wire        busy_o,
    output wire        frame_toggle_o,

    // Map read port
    output wire        map_re_o,
    output wire [12:0] map_raddr_o,
    input  wire [15:0] map_rdata_i,

    // Pattern read port (64-bit word)
    output wire        pat_re_o,
    output wire [9:0]  pat_raddr_o,
    input  wire [63:0] pat_rdata_i,

    // Palette read port (32-bit {alpha8, RGB888})
    output wire        pal_re_o,
    output wire [8:0]  pal_raddr_o,
    input  wire [31:0] pal_rdata_i,

    // OAM read port (synchronous 1-cycle RAMs in top)
    output wire        oam_re_o,
    output wire [4:0]  oam_raddr_o,
    input  wire [31:0] oam_xy_i,
    input  wire [8:0]  oam_attr_i,

    // Base video input (overlay mode)
    input  wire [23:0] s_axis_tdata_i,
    input  wire        s_axis_tvalid_i,
    output wire        s_axis_tready_o,
    input  wire        s_axis_tuser_i,
    input  wire        s_axis_tlast_i,

    // Composed output stream (to tileveil_stream_out in top)
    output wire [23:0] out_data_o,
    output wire        out_valid_o,
    input  wire        out_ready_i,
    output wire        out_user_o,
    output wire        out_last_o
);

    // -----------------------------------------------------------------------
    // Helper functions (wiring-only bit reversals; shift-add 9x4 multiply)
    // -----------------------------------------------------------------------
    function [31:0] rev_nib32;
        input [31:0] v;
        begin
            rev_nib32 = {v[3:0], v[7:4], v[11:8], v[15:12],
                         v[19:16], v[23:20], v[27:24], v[31:28]};
        end
    endfunction

    function [63:0] rev_nib64;
        input [63:0] v;
        begin
            rev_nib64 = {v[3:0], v[7:4], v[11:8], v[15:12],
                         v[19:16], v[23:20], v[27:24], v[31:28],
                         v[35:32], v[39:36], v[43:40], v[47:44],
                         v[51:48], v[55:52], v[59:56], v[63:60]};
        end
    endfunction

    function [63:0] rev_bytes64;
        input [63:0] v;
        begin
            rev_bytes64 = {v[7:0], v[15:8], v[23:16], v[31:24],
                           v[39:32], v[47:40], v[55:48], v[63:56]};
        end
    endfunction

    function [127:0] rev_bytes128;
        input [127:0] v;
        begin
            rev_bytes128 = {v[7:0], v[15:8], v[23:16], v[31:24],
                            v[39:32], v[47:40], v[55:48], v[63:56],
                            v[71:64], v[79:72], v[87:80], v[95:88],
                            v[103:96], v[111:104], v[119:112], v[127:120]};
        end
    endfunction

    function signed [12:0] mul9x4;
        input signed [8:0] d;
        input [3:0] a;
        reg signed [12:0] de;
        begin
            de = {{4{d[8]}}, d};
            mul9x4 = 13'sd0;
            if (a[0]) mul9x4 = mul9x4 + de;
            if (a[1]) mul9x4 = mul9x4 + (de <<< 1);
            if (a[2]) mul9x4 = mul9x4 + (de <<< 2);
            if (a[3]) mul9x4 = mul9x4 + (de <<< 3);
        end
    endfunction

    // -----------------------------------------------------------------------
    // Config latch + sequential frame setup (signed modulo + stride multiply)
    // -----------------------------------------------------------------------
    reg        cfg_enabled_q;
    reg        cfg_valid_q;
    reg        prep_done_q;
    reg        cfg_overlay_q, cfg_bypass_q, cfg_sprite_en_q;
    reg [15:0] cfg_w_q, cfg_h_q;
    reg [15:0] cfg_map_base_q [0:1];
    reg [15:0] cfg_pat_base_q [0:1];
    reg [15:0] cfg_scroll_x_q [0:1];
    reg [15:0] cfg_scroll_y_q [0:1];
    reg [15:0] cfg_map_w_q [0:1];
    reg [15:0] cfg_map_h_q [0:1];
    reg [7:0]  cfg_alpha_q [0:1];
    reg [1:0]  cfg_bg_bank_q [0:1];
    reg        cfg_spr_bank_q;
    reg [15:0] cfg_spr_pat_q;
    reg [15:0] cfg_stride_eff_q [0:1];
    reg        cfg_tile16_q [0:1];
    reg        cfg_bpp4_q [0:1];
    reg        cfg_layer_run_q [0:1];

    reg [15:0] start_tx_q [0:1];
    reg [3:0]  start_lx_q [0:1];
    reg [15:0] start_ty_q [0:1];
    reg [3:0]  start_ly_q [0:1];
    reg [31:0] start_row_base_q [0:1];

    localparam [2:0] P_IDLE      = 3'd0;
    localparam [2:0] P_LAYER     = 3'd1;
    localparam [2:0] P_MODX_RUN  = 3'd2;
    localparam [2:0] P_MODX_DONE = 3'd3;
    localparam [2:0] P_MODY_RUN  = 3'd4;
    localparam [2:0] P_MODY_DONE = 3'd5;
    localparam [2:0] P_MUL_RUN   = 3'd6;
    localparam [2:0] P_DONE      = 3'd7;

    reg [2:0]  prep_state;
    reg [1:0]  p_layer;
    reg [15:0] p_div, p_shift, p_rem, p_mod_x;
    reg        p_neg;
    reg [3:0]  p_cnt;
    reg [31:0] p_mc, p_acc;
    reg [15:0] p_mp;

    wire p_idx = p_layer[0];
    wire [3:0] p_shift4_w = cfg_tile16_q[p_idx] ? 4'd4 : 4'd3;
    wire [15:0] p_map_px_w = cfg_map_w_q[p_idx] << p_shift4_w;
    wire [15:0] p_map_py_h = cfg_map_h_q[p_idx] << p_shift4_w;
    wire [15:0] p_scroll_x_w = cfg_scroll_x_q[p_idx];
    wire [15:0] p_scroll_y_w = cfg_scroll_y_q[p_idx];
    wire [15:0] p_abs_x_w = p_scroll_x_w[15] ? ((~p_scroll_x_w) + 16'd1) : p_scroll_x_w;
    wire [15:0] p_abs_y_w = p_scroll_y_w[15] ? ((~p_scroll_y_w) + 16'd1) : p_scroll_y_w;
    wire [16:0] mod_shifted_w = {p_rem[15:0], p_shift[15]};
    wire [16:0] mod_next_w = (mod_shifted_w >= {1'b0, p_div})
                           ? (mod_shifted_w - {1'b0, p_div}) : mod_shifted_w;
    wire [15:0] mod_signed_w = (p_neg && (p_rem != 16'd0))
                             ? (p_div - p_rem) : p_rem;
    wire [31:0] mul_acc_next_w = p_acc + (p_mp[0] ? p_mc : 32'd0);
    wire [3:0]  p_lx_mask_w = cfg_tile16_q[p_idx] ? 4'd15 : 4'd7;

    wire geom_ok_w = (geom_w_i != 32'd0) && (geom_w_i <= MAX_W) &&
                     (geom_h_i != 32'd0) && (geom_h_i <= 32'd4095);

    integer ci;
    always @(posedge clk) begin
        if (!rst_n) begin
            cfg_enabled_q <= 1'b0;
            cfg_valid_q <= 1'b0;
            prep_done_q <= 1'b0;
            prep_state <= P_IDLE;
            p_layer <= 2'd0;
            cfg_overlay_q <= 1'b0;
            cfg_bypass_q <= 1'b0;
            cfg_sprite_en_q <= 1'b0;
            cfg_spr_bank_q <= 1'b0;
            cfg_w_q <= 16'd0;
            cfg_h_q <= 16'd0;
            cfg_spr_pat_q <= 16'd0;
            for (ci = 0; ci < 2; ci = ci + 1) begin
                cfg_map_base_q[ci] <= 16'd0;
                cfg_pat_base_q[ci] <= 16'd0;
                cfg_scroll_x_q[ci] <= 16'd0;
                cfg_scroll_y_q[ci] <= 16'd0;
                cfg_map_w_q[ci] <= 16'd0;
                cfg_map_h_q[ci] <= 16'd0;
                cfg_alpha_q[ci] <= 8'd0;
                cfg_bg_bank_q[ci] <= 2'd0;
                cfg_stride_eff_q[ci] <= 16'd0;
                cfg_tile16_q[ci] <= 1'b0;
                cfg_bpp4_q[ci] <= 1'b1;
                cfg_layer_run_q[ci] <= 1'b0;
                start_tx_q[ci] <= 16'd0;
                start_lx_q[ci] <= 4'd0;
                start_ty_q[ci] <= 16'd0;
                start_ly_q[ci] <= 4'd0;
                start_row_base_q[ci] <= 32'd0;
            end
            p_div <= 16'd0; p_shift <= 16'd0;
            p_rem <= 16'd0; p_mod_x <= 16'd0; p_neg <= 1'b0;
            p_cnt <= 4'd0; p_mc <= 32'd0; p_acc <= 32'd0; p_mp <= 16'd0;
        end else if (!ctrl_enable_i) begin
            cfg_enabled_q <= 1'b0;
            cfg_valid_q <= 1'b0;
            prep_done_q <= 1'b0;
            prep_state <= P_IDLE;
            p_layer <= 2'd0;
        end else if (!cfg_enabled_q) begin
            cfg_enabled_q <= 1'b1;
            cfg_valid_q <= geom_ok_w;
            prep_done_q <= 1'b0;
            cfg_overlay_q <= ctrl_overlay_i;
            cfg_bypass_q <= ctrl_bypass_i;
            cfg_sprite_en_q <= ctrl_sprite_en_i;
            cfg_spr_bank_q <= spr_pal_bank_i;
            cfg_w_q <= geom_w_i[15:0];
            cfg_h_q <= geom_h_i[15:0];
            cfg_spr_pat_q <= spr_pat_base_i & 16'hFFF8;

            cfg_map_base_q[0] <= bg_map_base_i[15:0];
            cfg_map_base_q[1] <= bg_map_base_i[31:16];
            cfg_pat_base_q[0] <= bg_pat_base_i[15:0];
            cfg_pat_base_q[1] <= bg_pat_base_i[31:16];
            cfg_scroll_x_q[0] <= bg_scroll_x_i[15:0];
            cfg_scroll_x_q[1] <= bg_scroll_x_i[31:16];
            cfg_scroll_y_q[0] <= bg_scroll_y_i[15:0];
            cfg_scroll_y_q[1] <= bg_scroll_y_i[31:16];
            cfg_map_w_q[0] <= bg_map_w_i[15:0];
            cfg_map_w_q[1] <= bg_map_w_i[31:16];
            cfg_map_h_q[0] <= bg_map_h_i[15:0];
            cfg_map_h_q[1] <= bg_map_h_i[31:16];
            cfg_alpha_q[0] <= bg_alpha_i[7:0];
            cfg_alpha_q[1] <= bg_alpha_i[15:8];
            cfg_bg_bank_q[0] <= bg_pal_bank_i[1:0];
            cfg_bg_bank_q[1] <= bg_pal_bank_i[3:2];

            cfg_tile16_q[0] <= (ctrl_mode_sel_i == 2'd2) ? 1'b1 :
                               (ctrl_mode_sel_i == 2'd3) ? bg_enable_i[2] : 1'b0;
            cfg_tile16_q[1] <= (ctrl_mode_sel_i == 2'd3) ? bg_enable_i[3] : 1'b0;
            cfg_bpp4_q[0] <= (ctrl_mode_sel_i != 2'd3);
            cfg_bpp4_q[1] <= (ctrl_mode_sel_i != 2'd3);
            cfg_layer_run_q[0] <= bg_enable_i[0] &&
                                  (bg_map_w_i[15:0] != 16'd0) &&
                                  (bg_map_h_i[15:0] != 16'd0);
            cfg_layer_run_q[1] <= (ctrl_mode_sel_i == 2'd1) && bg_enable_i[1] &&
                                  (bg_map_w_i[31:16] != 16'd0) &&
                                  (bg_map_h_i[31:16] != 16'd0);
            cfg_stride_eff_q[0] <= (bg_stride_i[15:0] != 16'd0)
                                   ? bg_stride_i[15:0] : bg_map_w_i[15:0];
            cfg_stride_eff_q[1] <= (bg_stride_i[31:16] != 16'd0)
                                   ? bg_stride_i[31:16] : bg_map_w_i[31:16];

            for (ci = 0; ci < 2; ci = ci + 1) begin
                start_tx_q[ci] <= 16'd0;
                start_lx_q[ci] <= 4'd0;
                start_ty_q[ci] <= 16'd0;
                start_ly_q[ci] <= 4'd0;
                start_row_base_q[ci] <= 32'd0;
            end
            p_layer <= 2'd0;
            prep_state <= geom_ok_w ? P_LAYER : P_DONE;
        end else begin
            case (prep_state)
                P_LAYER: begin
                    if (p_layer == 2'd2) begin
                        prep_state <= P_DONE;
                    end else if (!cfg_layer_run_q[p_idx]) begin
                        start_tx_q[p_idx] <= 16'd0;
                        start_lx_q[p_idx] <= 4'd0;
                        start_ty_q[p_idx] <= 16'd0;
                        start_ly_q[p_idx] <= 4'd0;
                        start_row_base_q[p_idx] <= 32'd0;
                        p_layer <= p_layer + 2'd1;
                    end else begin
                        p_div <= p_map_px_w;
                        p_shift <= p_abs_x_w;
                        p_rem <= 16'd0;
                        p_neg <= p_scroll_x_w[15];
                        p_cnt <= 4'd0;
                        prep_state <= P_MODX_RUN;
                    end
                end
                P_MODX_RUN: begin
                    p_rem <= mod_next_w[15:0];
                    p_shift <= {p_shift[14:0], 1'b0};
                    if (p_cnt == 4'd15) prep_state <= P_MODX_DONE;
                    else p_cnt <= p_cnt + 4'd1;
                end
                P_MODX_DONE: begin
                    p_mod_x <= mod_signed_w;
                    p_div <= p_map_py_h;
                    p_shift <= p_abs_y_w;
                    p_rem <= 16'd0;
                    p_neg <= p_scroll_y_w[15];
                    p_cnt <= 4'd0;
                    prep_state <= P_MODY_RUN;
                end
                P_MODY_RUN: begin
                    p_rem <= mod_next_w[15:0];
                    p_shift <= {p_shift[14:0], 1'b0};
                    if (p_cnt == 4'd15) prep_state <= P_MODY_DONE;
                    else p_cnt <= p_cnt + 4'd1;
                end
                P_MODY_DONE: begin
                    start_tx_q[p_idx] <= p_mod_x >> p_shift4_w;
                    start_lx_q[p_idx] <= p_mod_x[3:0] & p_lx_mask_w;
                    start_ty_q[p_idx] <= mod_signed_w >> p_shift4_w;
                    start_ly_q[p_idx] <= mod_signed_w[3:0] & p_lx_mask_w;
                    p_mc <= {16'd0, (mod_signed_w >> p_shift4_w)};
                    p_mp <= cfg_stride_eff_q[p_idx];
                    p_acc <= 32'd0;
                    p_cnt <= 4'd0;
                    prep_state <= P_MUL_RUN;
                end
                P_MUL_RUN: begin
                    p_acc <= mul_acc_next_w;
                    p_mc <= {p_mc[30:0], 1'b0};
                    p_mp <= {1'b0, p_mp[15:1]};
                    if (p_cnt == 4'd15) begin
                        start_row_base_q[p_idx] <= {16'd0, cfg_map_base_q[p_idx]} + mul_acc_next_w;
                        p_layer <= p_layer + 2'd1;
                        prep_state <= P_LAYER;
                    end else p_cnt <= p_cnt + 4'd1;
                end
                P_DONE: begin
                    prep_done_q <= 1'b1;
                    prep_state <= P_IDLE;
                end
                default: prep_state <= P_IDLE;
            endcase
        end
    end

    // -----------------------------------------------------------------------
    // Line buffer / sprite line RAM
    // -----------------------------------------------------------------------
    localparam LINE_DEPTH = (1 << (LINE_ADDR_W + 1));

    // Renderer-owned write port
    localparam LB_W = GENERATE_ONLY ? 24 : 32;
    wire                    lb_we_render;
    wire [LINE_ADDR_W-1:0]  lb_waddr_render;
    wire [LB_W-1:0]         lb_wdata_render;
    wire                    wr_buf;
    // Output-owned read port
    wire                    lb_re_out;
    wire [LINE_ADDR_W-1:0]  lb_raddr_out;
    wire [LB_W-1:0]         lb_rdata;
    wire                    rd_buf;

    tileveil_ram_sdp #(
        .WIDTH(LB_W), .DEPTH(LINE_DEPTH), .ADDR_W(LINE_ADDR_W + 1)
    ) u_linebuf (
        .clk   (clk),
        .we    (lb_we_render),
        .waddr ({wr_buf, lb_waddr_render}),
        .wdata (lb_wdata_render),
        .re    (lb_re_out),
        .raddr ({rd_buf, lb_raddr_out}),
        .rdata (lb_rdata)
    );

    // Sprite line RAM (9-bit entries: {behind, pal[3:0], pix[3:0]}).
    // Double-buffered: the active bank is read while the other bank is cleared
    // during line emission, removing the per-pixel 12-bit line tag.
    wire                    spr_lb_we;
    wire [LINE_ADDR_W:0]    spr_lb_waddr;
    wire [8:0]              spr_lb_wdata;
    wire                    spr_lb_re;
    wire [LINE_ADDR_W:0]    spr_lb_raddr;
    wire [8:0]              spr_lb_rdata;

    tileveil_ram_sdp #(
        .WIDTH(9), .DEPTH(1 << (LINE_ADDR_W + 1)), .ADDR_W(LINE_ADDR_W + 1)
    ) u_sprline (
        .clk   (clk),
        .we    (spr_lb_we),
        .waddr (spr_lb_waddr),
        .wdata (spr_lb_wdata),
        .re    (spr_lb_re),
        .raddr (spr_lb_raddr),
        .rdata (spr_lb_rdata)
    );

    // -----------------------------------------------------------------------
    // Renderer state registers
    // -----------------------------------------------------------------------
    localparam [3:0] RS_IDLE        = 4'd0;
    localparam [3:0] RS_FRAME_INIT0 = 4'd1;
    localparam [3:0] RS_FRAME_INIT1 = 4'd2;
    localparam [3:0] RS_SPR_CLEAR   = 4'd3;
    localparam [3:0] RS_LINE_WAIT   = 4'd4;
    localparam [3:0] RS_LINE_INIT   = 4'd5;
    localparam [3:0] RS_SPR_FILL    = 4'd6;
    localparam [3:0] RS_EMIT_INIT   = 4'd7;
    localparam [3:0] RS_EMIT_RUN    = 4'd8;
    localparam [3:0] RS_EMIT_FLUSH  = 4'd9;
    localparam [3:0] RS_LINE_DONE   = 4'd10;
    localparam [3:0] RS_EMIT_SKIP   = 4'd11;

    reg [3:0]  r_state;
    reg [15:0] render_y;
    reg [1:0]  buf_full;
    reg        wr_buf_q;
    assign wr_buf = wr_buf_q;
    assign rd_buf = rd_buf_q;

    reg        spr_bank;
    reg [23:0] backdrop_rgb_q;
    reg [LINE_ADDR_W-1:0] clr_idx;

    reg [15:0] line_ty [0:1];
    reg [3:0]  line_ly [0:1];
    reg [31:0] line_row_base [0:1];

    // Prefetch state
    reg [15:0] pf_tx [0:1];
    reg [15:0] pf_rem [0:1];
    reg        pf_first [0:1];

    localparam [3:0] J_IDLE       = 4'd0;
    localparam [3:0] J_NEED_MAP   = 4'd1;
    localparam [3:0] J_WAIT_MAP   = 4'd2;
    localparam [3:0] J_DECODE     = 4'd3;
    localparam [3:0] J_NEED_PAT_L = 4'd4;
    localparam [3:0] J_WAIT_PAT_L = 4'd5;
    localparam [3:0] J_NEED_PAT_R = 4'd6;
    localparam [3:0] J_WAIT_PAT_R = 4'd7;
    localparam [3:0] J_PUSH       = 4'd8;

    reg [3:0]  job_stage [0:1];
    reg [12:0] job_map_addr [0:1];
    reg [2:0]  job_pal [0:1];
    reg        job_prio [0:1];
    reg        job_trans [0:1];
    reg        job_hflip [0:1];
    reg        job_bpp4 [0:1];
    reg        job_need_r [0:1];
    reg        job_pat_l_ok [0:1];
    reg        job_pat_r_ok [0:1];
    reg        job_pat_l_half [0:1];
    reg        job_pat_r_half [0:1];
    reg [9:0]  job_pat_l_word [0:1];
    reg [9:0]  job_pat_r_word [0:1];
    reg [31:0] job_left32 [0:1];
    reg [63:0] job_left64 [0:1];
    reg [127:0] job_push_row [0:1];

    // Per-layer tile-row FIFO (depth 2 each, flat index {layer,ptr})
    reg [127:0] fifo_row [0:3];
    reg [2:0]   fifo_pal [0:3];
    reg         fifo_prio [0:3];
    reg         fifo_trans [0:3];
    reg [0:0]   fifo_wptr [0:1];
    reg [0:0]   fifo_rptr [0:1];
    reg [1:0]   fifo_cnt [0:1];
    reg         map_rr, pat_rr;
    reg         map_resp_valid_q, map_resp_layer_q;
    reg         pat_resp_valid_q, pat_resp_layer_q, pat_resp_right_q;
    reg         dec_valid;
    reg         dec_layer;
    reg [2:0]   dec_pal;
    reg         dec_prio, dec_hflip, dec_bpp4, dec_tile16;
    reg [2:0]   dec_py;
    reg [9:0]   dec_tile_l;

    // Emitter current tile registers
    reg [127:0] cur_row [0:1];
    reg [2:0]   cur_pal [0:1];
    reg         cur_prio [0:1];
    reg         cur_trans [0:1];
    reg [4:0]   cur_rem [0:1];
    reg [3:0]   cur_skip [0:1];
    reg [15:0]  emit_x;

    // Emitter pipeline stages
    reg         s0_valid;
    reg [LINE_ADDR_W-1:0] s0_x;
    reg         s0_l0_opaque, s0_l0_high;
    reg [8:0]   s0_l0_palidx;
    reg         s0_l1_opaque, s0_l1_high;
    reg [8:0]   s0_l1_palidx;
    reg         s1_valid;
    reg [LINE_ADDR_W-1:0] s1_x;
    reg         s1_opaque;
    reg [8:0]   s1_palidx;
    reg [7:0]   s1_layer_alpha;
    reg         s2_valid;
    reg [LINE_ADDR_W-1:0] s2_x;
    reg         s2_opaque;
    reg [7:0]   s2_layer_alpha;

    reg        frame_toggle_q;
    assign frame_toggle_o = frame_toggle_q;

    // -----------------------------------------------------------------------
    // Sprite fill state
    // -----------------------------------------------------------------------
    localparam [2:0] SP_SCAN  = 3'd0;
    localparam [2:0] SP_REQ_L = 3'd1;
    localparam [2:0] SP_CAP_L = 3'd2;
    localparam [2:0] SP_REQ_R = 3'd3;
    localparam [2:0] SP_CAP_R = 3'd4;
    localparam [2:0] SP_WRITE = 3'd5;
    localparam [2:0] SP_SCAN_WAIT = 3'd6;

    reg [2:0]  spr_phase;
    reg [4:0]  spr_scan_idx;
    reg signed [15:0] sp_x_s;
    reg        sp_behind, sp_hflip, sp_size16;
    reg [3:0]  sp_pal;
    reg [16:0] sp_addr_l, sp_addr_r;
    reg [31:0] sp_left32;
    reg [127:0] sp_row;
    reg [4:0]  sp_pix_rem, sp_col;

    // -----------------------------------------------------------------------
    // Prefetch combinational control
    // -----------------------------------------------------------------------
    wire fetch_enable = (r_state == RS_EMIT_INIT) || (r_state == RS_EMIT_RUN);

    wire [15:0] l0_tile_px = cfg_tile16_q[0] ? 16'd16 : 16'd8;
    wire [15:0] l0_first_lx = pf_first[0] ? {12'd0, start_lx_q[0]} : 16'd0;
    wire [15:0] l0_avail = l0_tile_px - l0_first_lx;
    wire [15:0] l0_use = (pf_rem[0] < l0_avail) ? pf_rem[0] : l0_avail;
    wire [31:0] l0_map_addr = line_row_base[0] + {16'd0, pf_tx[0]};
    wire l0_map_ok = (l0_map_addr < 32'd8192);
    wire l0_start = fetch_enable && (job_stage[0] == J_IDLE) &&
                    (pf_rem[0] != 16'd0) && (fifo_cnt[0] < 2'd2) &&
                    cfg_layer_run_q[0];

    wire [15:0] l1_tile_px = cfg_tile16_q[1] ? 16'd16 : 16'd8;
    wire [15:0] l1_first_lx = pf_first[1] ? {12'd0, start_lx_q[1]} : 16'd0;
    wire [15:0] l1_avail = l1_tile_px - l1_first_lx;
    wire [15:0] l1_use = (pf_rem[1] < l1_avail) ? pf_rem[1] : l1_avail;
    wire [31:0] l1_map_addr = line_row_base[1] + {16'd0, pf_tx[1]};
    wire l1_map_ok = (l1_map_addr < 32'd8192);
    wire l1_start = fetch_enable && (job_stage[1] == J_IDLE) &&
                    (pf_rem[1] != 16'd0) && (fifo_cnt[1] < 2'd2) &&
                    cfg_layer_run_q[1];

    // Map scheduler
    wire map_need0 = fetch_enable && (job_stage[0] == J_NEED_MAP);
    wire map_need1 = fetch_enable && (job_stage[1] == J_NEED_MAP);
    wire map_sched_valid = map_need0 || map_need1;
    wire map_sched_layer = (map_need0 && map_need1) ? map_rr :
                           map_need1 ? 1'b1 : 1'b0;
    assign map_re_o = map_sched_valid;
    assign map_raddr_o = map_sched_layer ? job_map_addr[1] : job_map_addr[0];

    // Pattern scheduler
    wire pat_need0 = fetch_enable &&
        ((job_stage[0] == J_NEED_PAT_L) || (job_stage[0] == J_NEED_PAT_R));
    wire pat_need1 = fetch_enable &&
        ((job_stage[1] == J_NEED_PAT_L) || (job_stage[1] == J_NEED_PAT_R));
    wire pat_sched_valid = pat_need0 || pat_need1;
    wire pat_sched_layer = (pat_need0 && pat_need1) ? pat_rr :
                           pat_need1 ? 1'b1 : 1'b0;
    wire pat_sched_right = pat_sched_layer ? (job_stage[1] == J_NEED_PAT_R)
                                           : (job_stage[0] == J_NEED_PAT_R);
    wire [9:0] pat_sched_addr = pat_sched_layer ?
        (pat_sched_right ? job_pat_r_word[1] : job_pat_l_word[1]) :
        (pat_sched_right ? job_pat_r_word[0] : job_pat_l_word[0]);

    // Sprite pattern read port (used during sprite fill; BG fetch disabled there)
    wire spr_pat_re = (r_state == RS_SPR_FILL) &&
                      ((spr_phase == SP_REQ_L) || (spr_phase == SP_REQ_R));
    wire spr_pat_right = (spr_phase == SP_REQ_R);
    wire sp_ok_l_w = (sp_addr_l < 17'd8192);
    wire sp_ok_r_w = (sp_addr_r < 17'd8192);
    wire [9:0] spr_pat_addr = spr_pat_right
        ? (sp_ok_r_w ? sp_addr_r[12:3] : 10'd0)
        : (sp_ok_l_w ? sp_addr_l[12:3] : 10'd0);

    assign pat_re_o = (fetch_enable && pat_sched_valid) || spr_pat_re;
    assign pat_raddr_o = spr_pat_re ? spr_pat_addr : pat_sched_addr;

    // -----------------------------------------------------------------------
    // Map response decode (combinational from current response + job/layer state)
    // -----------------------------------------------------------------------
    wire [15:0] mr_ly = {12'd0, line_ly[map_resp_layer_q]};
    wire [15:0] mr_tile_px = cfg_tile16_q[map_resp_layer_q] ? 16'd16 : 16'd8;
    wire [15:0] mr_row_eff = map_rdata_i[15]
        ? (mr_tile_px - 16'd1 - mr_ly) : mr_ly;
    wire [2:0]  mr_py = mr_row_eff[2:0];
    wire        mr_sub_y = cfg_tile16_q[map_resp_layer_q] ? mr_row_eff[3] : 1'b0;
    wire [9:0]  mr_tile_l = cfg_tile16_q[map_resp_layer_q]
        ? ((map_rdata_i[9:0] & 10'h3FC) + {8'd0, mr_sub_y, 1'b0})
        : map_rdata_i[9:0];
    wire        mr_bpp4 = cfg_bpp4_q[map_resp_layer_q];

    // Decode-stage pattern address calculation (registered map-response fields)
    wire [16:0] dec_pat_base = {1'b0, cfg_pat_base_q[dec_layer][15:3], 3'b000};
    wire [16:0] dec_addr_l = dec_bpp4
        ? (dec_pat_base + ({7'd0, dec_tile_l} << 5) + ({14'd0, dec_py} << 2))
        : (dec_pat_base + ({7'd0, dec_tile_l} << 6) + ({14'd0, dec_py} << 3));
    wire [16:0] dec_addr_r = dec_addr_l + (dec_bpp4 ? 17'd32 : 17'd64);
    wire        dec_ok_l = (dec_addr_l < 17'd8192);
    wire        dec_ok_r = (dec_addr_r < 17'd8192);
    wire [9:0]  dec_word_l = dec_addr_l[12:3];
    wire [9:0]  dec_word_r = dec_addr_r[12:3];
    wire        dec_half_l = dec_addr_l[2];
    wire        dec_half_r = dec_addr_r[2];

    // Pattern response decode
    wire        pr_layer = pat_resp_layer_q;
    wire        pr_bpp4 = job_bpp4[pr_layer];
    wire        pr_ok = pat_resp_right_q ? job_pat_r_ok[pr_layer]
                                         : job_pat_l_ok[pr_layer];
    wire        pr_half = pat_resp_right_q ? job_pat_r_half[pr_layer]
                                           : job_pat_l_half[pr_layer];
    wire [31:0] pr_word32_raw = pr_half ? pat_rdata_i[31:0] : pat_rdata_i[63:32];
    wire [31:0] pr_word32 = pr_ok ? pr_word32_raw : 32'd0;
    wire [63:0] pr_word64 = pr_ok ? pat_rdata_i : 64'd0;

    // -----------------------------------------------------------------------
    // Emitter combinational: E0 layer pixel extraction, E1 winner, palette,
    // compose and line-buffer write.
    // -----------------------------------------------------------------------
    wire [7:0] e0_l0_pix = cfg_bpp4_q[0]
        ? {4'd0, cur_row[0][127:124]} : cur_row[0][127:120];
    wire e0_l0_opaque = cfg_layer_run_q[0] && !cur_trans[0] && (e0_l0_pix != 8'd0);
    wire e0_l0_high = cur_prio[0];
    wire [8:0] e0_l0_palidx = cfg_bpp4_q[0]
        ? {cfg_bg_bank_q[0], cur_pal[0], e0_l0_pix[3:0]}
        : {cfg_bg_bank_q[0][0], e0_l0_pix};

    wire [7:0] e0_l1_pix = cfg_bpp4_q[1]
        ? {4'd0, cur_row[1][127:124]} : cur_row[1][127:120];
    wire e0_l1_opaque = cfg_layer_run_q[1] && !cur_trans[1] && (e0_l1_pix != 8'd0);
    wire e0_l1_high = cur_prio[1];
    wire [8:0] e0_l1_palidx = cfg_bpp4_q[1]
        ? {cfg_bg_bank_q[1], cur_pal[1], e0_l1_pix[3:0]}
        : {cfg_bg_bank_q[1][0], e0_l1_pix};

    wire s0_spr_valid = cfg_sprite_en_q && (spr_lb_rdata[3:0] != 4'd0);
    wire s0_spr_behind = spr_lb_rdata[8];
    wire s0_spr_front = s0_spr_valid && !s0_spr_behind;
    wire s0_spr_back  = s0_spr_valid && s0_spr_behind;

    reg        e1_opaque_c;
    reg [8:0]  e1_palidx_c;
    reg [7:0]  e1_alpha_c;
    always @* begin
        e1_opaque_c = 1'b0;
        e1_palidx_c = 9'd0;
        e1_alpha_c  = 8'd0;
        if (s0_l0_opaque && s0_l0_high) begin
            e1_opaque_c = 1'b1; e1_palidx_c = s0_l0_palidx; e1_alpha_c = cfg_alpha_q[0];
        end else if (s0_l1_opaque && s0_l1_high) begin
            e1_opaque_c = 1'b1; e1_palidx_c = s0_l1_palidx; e1_alpha_c = cfg_alpha_q[1];
        end else if (s0_spr_front) begin
            e1_opaque_c = 1'b1; e1_palidx_c = {cfg_spr_bank_q, spr_lb_rdata[7:0]}; e1_alpha_c = 8'hFF;
        end else if (s0_l0_opaque && !s0_l0_high) begin
            e1_opaque_c = 1'b1; e1_palidx_c = s0_l0_palidx; e1_alpha_c = cfg_alpha_q[0];
        end else if (s0_l1_opaque && !s0_l1_high) begin
            e1_opaque_c = 1'b1; e1_palidx_c = s0_l1_palidx; e1_alpha_c = cfg_alpha_q[1];
        end else if (s0_spr_back) begin
            e1_opaque_c = 1'b1; e1_palidx_c = {cfg_spr_bank_q, spr_lb_rdata[7:0]}; e1_alpha_c = 8'hFF;
        end
    end

    // Emitter FIFO head / pop control
    wire [1:0] head_idx0 = {1'b0, fifo_rptr[0]};
    wire [1:0] head_idx1 = {1'b1, fifo_rptr[1]};
    wire [127:0] head_row0 = fifo_row[head_idx0];
    wire [2:0]   head_pal0 = fifo_pal[head_idx0];
    wire         head_prio0 = fifo_prio[head_idx0];
    wire         head_trans0 = fifo_trans[head_idx0];
    wire [127:0] head_row1 = fifo_row[head_idx1];
    wire [2:0]   head_pal1 = fifo_pal[head_idx1];
    wire         head_prio1 = fifo_prio[head_idx1];
    wire         head_trans1 = fifo_trans[head_idx1];

    wire init_ready = (!cfg_layer_run_q[0] || (fifo_cnt[0] != 2'd0)) &&
                      (!cfg_layer_run_q[1] || (fifo_cnt[1] != 2'd0));
    wire emit_ready = (!cfg_layer_run_q[0] || (cur_rem[0] != 5'd0)) &&
                      (!cfg_layer_run_q[1] || (cur_rem[1] != 5'd0));
    wire emit_fire = (r_state == RS_EMIT_RUN) && emit_ready &&
                     (emit_x < cfg_w_q);
    wire emit_last = emit_fire && (emit_x == (cfg_w_q - 16'd1));

    wire pop_init0 = (r_state == RS_EMIT_INIT) && init_ready && cfg_layer_run_q[0];
    wire pop_init1 = (r_state == RS_EMIT_INIT) && init_ready && cfg_layer_run_q[1];
    wire pop_emit0 = emit_fire && cfg_layer_run_q[0] && (cur_rem[0] == 5'd1) &&
                     (fifo_cnt[0] != 2'd0);
    wire pop_emit1 = emit_fire && cfg_layer_run_q[1] && (cur_rem[1] == 5'd1) &&
                     (fifo_cnt[1] != 2'd0);
    wire pop_stall0 = (r_state == RS_EMIT_RUN) && !emit_ready && cfg_layer_run_q[0] &&
                      (cur_rem[0] == 5'd0) && (fifo_cnt[0] != 2'd0);
    wire pop_stall1 = (r_state == RS_EMIT_RUN) && !emit_ready && cfg_layer_run_q[1] &&
                      (cur_rem[1] == 5'd0) && (fifo_cnt[1] != 2'd0);
    wire fifo_pop0 = pop_init0 || pop_emit0 || pop_stall0;
    wire fifo_pop1 = pop_init1 || pop_emit1 || pop_stall1;
    wire fifo_push0 = (job_stage[0] == J_PUSH);
    wire fifo_push1 = (job_stage[1] == J_PUSH);

    // Palette read port mux: frame-init backdrop read or emitter palette read.
    assign pal_re_o = (r_state == RS_FRAME_INIT0) ? 1'b1 :
                      (s1_valid && s1_opaque);
    assign pal_raddr_o = (r_state == RS_FRAME_INIT0) ? 9'd0 : s1_palidx;

    // Compose / line-buffer write
    wire [7:0]  pal_alpha_w = pal_rdata_i[31:24];
    wire [7:0]  eff_alpha_w = s2_opaque
        ? ((s2_layer_alpha < pal_alpha_w) ? s2_layer_alpha : pal_alpha_w)
        : 8'd0;
    wire [23:0] comp_rgb_w = s2_opaque ? pal_rdata_i[23:0] : backdrop_rgb_q;
    assign lb_we_render = s2_valid;
    assign lb_waddr_render = s2_x;
    generate
        if (GENERATE_ONLY) begin : g_lb_rgb
            assign lb_wdata_render = comp_rgb_w;
        end else begin : g_lb_rgba
            assign lb_wdata_render = {eff_alpha_w, comp_rgb_w};
        end
    endgenerate

    // -----------------------------------------------------------------------
    // Output engine state
    // -----------------------------------------------------------------------
    localparam [2:0] OS_IDLE      = 3'd0;
    localparam [2:0] OS_GEN_WAIT  = 3'd1;
    localparam [2:0] OS_GEN_RUN   = 3'd2;
    localparam [2:0] OS_OV_WAIT   = 3'd3;
    localparam [2:0] OS_OV_RUN    = 3'd4;
    localparam [2:0] OS_BYPASS    = 3'd5;

    reg [2:0]  o_state;
    reg        rd_buf_q;
    reg [15:0] out_x, out_y;
    reg        gen_rd_valid, gen_user_q, gen_last_q;
    reg        ov_rd_valid;
    reg [15:0] ov_x;
    reg        out_line_consumed_q, out_line_buf_q;

    // Blend pipeline (overlay)
    reg        b0_valid;
    reg [23:0] b0_base, b0_ov;
    reg [7:0]  b0_alpha;
    reg        b0_user, b0_last;
    reg        b1_valid;
    reg [23:0] b1_base, b1_ov;
    reg [7:0]  b1_alpha;
    reg signed [12:0] b1_plo_r, b1_phi_r, b1_plo_g, b1_phi_g,
                      b1_plo_b, b1_phi_b;
    reg        b1_user, b1_last;
    reg        bc_valid;
    reg [23:0] bc_base, bc_ov;
    reg [7:0]  bc_alpha;
    reg signed [8:0] bc_delta_r, bc_delta_g, bc_delta_b;
    reg        bc_user, bc_last;
    reg        b2_valid;
    reg [23:0] b2_data;
    reg        b2_user, b2_last;

    wire ov_blend_advance = !b2_valid || out_ready_i;

    // Generate read issue / done
    wire gen_issue = (o_state == OS_GEN_RUN) &&
                     (!gen_rd_valid || out_ready_i) &&
                     (out_x < cfg_w_q);
    // Overlay input handshake and line prefetch
    wire ov_running = (o_state == OS_OV_RUN);
    assign s_axis_tready_o = (o_state == OS_BYPASS) ? out_ready_i :
                             (ov_running && ov_rd_valid && ov_blend_advance);
    wire ov_input_fire = s_axis_tvalid_i && s_axis_tready_o && (o_state == OS_OV_RUN);
    wire ov_prefetch_start = (o_state == OS_OV_WAIT) && buf_full[rd_buf_q];

    // Output line buffer read port mux
    assign lb_re_out = gen_issue || ov_prefetch_start ||
                       (ov_input_fire && (ov_x != (cfg_w_q - 16'd1)));
    wire [15:0] ov_next_x = ov_x + 16'd1;
    assign lb_raddr_out = gen_issue ? out_x[LINE_ADDR_W-1:0] :
                          ov_prefetch_start ? {LINE_ADDR_W{1'b0}} :
                          ov_next_x[LINE_ADDR_W-1:0];

    // Blend arithmetic
    wire [23:0] lb_rgb_w = lb_rdata[23:0];
    wire [7:0]  lb_alpha_w;
    generate
        if (GENERATE_ONLY) begin : g_lb_alpha_zero
            assign lb_alpha_w = 8'd0;
        end else begin : g_lb_alpha
            assign lb_alpha_w = lb_rdata[31:24];
        end
    endgenerate
    wire signed [8:0] bd_r = $signed({1'b0, b0_ov[23:16]}) -
                             $signed({1'b0, b0_base[23:16]});
    wire signed [8:0] bd_g = $signed({1'b0, b0_ov[15:8]}) -
                             $signed({1'b0, b0_base[15:8]});
    wire signed [8:0] bd_b = $signed({1'b0, b0_ov[7:0]}) -
                             $signed({1'b0, b0_base[7:0]});

    wire signed [16:0] b1_sum_r = {{4{b1_plo_r[12]}}, b1_plo_r} +
                                  ({{4{b1_phi_r[12]}}, b1_phi_r} <<< 4);
    wire signed [16:0] b1_sum_g = {{4{b1_plo_g[12]}}, b1_plo_g} +
                                  ({{4{b1_phi_g[12]}}, b1_phi_g} <<< 4);
    wire signed [16:0] b1_sum_b = {{4{b1_plo_b[12]}}, b1_plo_b} +
                                  ({{4{b1_phi_b[12]}}, b1_phi_b} <<< 4);
    wire signed [16:0] b1_delta17_r = b1_sum_r >>> 8;
    wire signed [16:0] b1_delta17_g = b1_sum_g >>> 8;
    wire signed [16:0] b1_delta17_b = b1_sum_b >>> 8;

    function [7:0] blend_final;
        input [7:0] base;
        input [7:0] ov;
        input [7:0] alpha;
        input signed [8:0] delta;
        reg signed [16:0] val;
        begin
            if (alpha == 8'd0) begin
                blend_final = base;
            end else if (alpha == 8'hFF) begin
                blend_final = ov;
            end else begin
                val = $signed({9'd0, base}) + {{8{delta[8]}}, delta};
                if (val < 0) blend_final = 8'd0;
                else if (val > 255) blend_final = 8'hFF;
                else blend_final = val[7:0];
            end
        end
    endfunction

    wire [7:0] b2_r_w = blend_final(bc_base[23:16], bc_ov[23:16], bc_alpha, bc_delta_r);
    wire [7:0] b2_g_w = blend_final(bc_base[15:8],  bc_ov[15:8],  bc_alpha, bc_delta_g);
    wire [7:0] b2_b_w = blend_final(bc_base[7:0],   bc_ov[7:0],   bc_alpha, bc_delta_b);
    wire [23:0] b2_rgb_w = {b2_r_w, b2_g_w, b2_b_w};

    // Output mux
    reg [23:0] out_data_c;
    reg        out_valid_c, out_user_c, out_last_c;
    always @* begin
        if (o_state == OS_BYPASS) begin
            out_data_c  = s_axis_tdata_i;
            out_valid_c = s_axis_tvalid_i;
            out_user_c  = s_axis_tuser_i;
            out_last_c  = s_axis_tlast_i;
        end else if (cfg_overlay_q) begin
            out_data_c  = b2_data;
            out_valid_c = b2_valid;
            out_user_c  = b2_user;
            out_last_c  = b2_last;
        end else begin
            out_data_c  = lb_rdata[23:0];
            out_valid_c = gen_rd_valid;
            out_user_c  = gen_user_q;
            out_last_c  = gen_last_q;
        end
    end
    assign out_data_o  = out_data_c;
    assign out_valid_o = out_valid_c;
    assign out_user_o  = out_user_c;
    assign out_last_o  = out_last_c;

    // OAM scan read port
    assign oam_re_o = (r_state == RS_SPR_FILL) && (spr_phase == SP_SCAN);
    assign oam_raddr_o = spr_scan_idx;

    // Sprite fill combinational decode from OAM read data
    wire [11:0] sp_x_raw_w = oam_xy_i[11:0];
    wire [11:0] sp_y_raw_w = oam_xy_i[23:12];
    wire [7:0]  sp_tile_raw_w = oam_xy_i[31:24];
    wire signed [15:0] sp_y_s_w = {{4{sp_y_raw_w[11]}}, sp_y_raw_w};
    wire signed [15:0] sp_x_s_w = {{4{sp_x_raw_w[11]}}, sp_x_raw_w};
    wire signed [16:0] spr_line_s = $signed({1'b0, render_y});
    wire signed [16:0] sp_y_s17 = {sp_y_s_w[15], sp_y_s_w};
    wire signed [16:0] sp_y_end = sp_y_s17 + (oam_attr_i[3] ? 17'sd16 : 17'sd8);
    wire sp_hit = oam_attr_i[0] && (spr_line_s >= sp_y_s17) && (spr_line_s < sp_y_end);
    wire [15:0] sp_row_raw = render_y - {{4{sp_y_raw_w[11]}}, sp_y_raw_w};
    wire [15:0] sp_row_eff = oam_attr_i[2]
        ? ((oam_attr_i[3] ? 16'd15 : 16'd7) - sp_row_raw) : sp_row_raw;
    wire sp_sub_y = oam_attr_i[3] ? sp_row_eff[3] : 1'b0;
    wire [2:0] sp_py = sp_row_eff[2:0];
    wire [9:0] sp_tile_l = oam_attr_i[3]
        ? (({2'b00, sp_tile_raw_w} & 10'h3FC) + {8'd0, sp_sub_y, 1'b0})
        : {2'b00, sp_tile_raw_w};
    wire [16:0] sp_addr_l_w = {1'b0, cfg_spr_pat_q} +
                              ({7'd0, sp_tile_l} << 5) + ({14'd0, sp_py} << 2);
    wire [16:0] sp_addr_r_w = sp_addr_l_w + 17'd32;

    wire [3:0] sp_pix_cur = sp_row[127:124];
    wire signed [16:0] sp_sx = {sp_x_s[15], sp_x_s} + $signed({12'd0, sp_col});
    wire sp_sx_in_range = (sp_sx >= 0) && (sp_sx < $signed({1'b0, cfg_w_q}));

    // Sprite line RAM combinational write mux
    reg spr_lb_we_c;
    reg [LINE_ADDR_W:0] spr_lb_waddr_c;
    reg [8:0] spr_lb_wdata_c;
    always @* begin
        spr_lb_we_c = 1'b0;
        spr_lb_waddr_c = {(LINE_ADDR_W + 1){1'b0}};
        spr_lb_wdata_c = 9'd0;
        if (r_state == RS_SPR_CLEAR) begin
            spr_lb_we_c = 1'b1;
            spr_lb_waddr_c = {1'b0, clr_idx};
            spr_lb_wdata_c = 9'd0;
        end else if ((r_state == RS_EMIT_RUN) && emit_fire && cfg_sprite_en_q) begin
            // Clear the inactive bank for the next line while emitting.
            spr_lb_we_c = 1'b1;
            spr_lb_waddr_c = {~spr_bank, emit_x[LINE_ADDR_W-1:0]};
            spr_lb_wdata_c = 9'd0;
        end else if ((r_state == RS_SPR_FILL) && (spr_phase == SP_WRITE) &&
                     (sp_pix_cur != 4'd0) && sp_sx_in_range) begin
            spr_lb_we_c = 1'b1;
            spr_lb_waddr_c = {spr_bank, sp_sx[LINE_ADDR_W-1:0]};
            spr_lb_wdata_c = {sp_behind, sp_pal, sp_pix_cur};
        end
    end
    assign spr_lb_we = spr_lb_we_c;
    assign spr_lb_waddr = spr_lb_waddr_c;
    assign spr_lb_wdata = spr_lb_wdata_c;
    assign spr_lb_re = emit_fire && cfg_sprite_en_q;
    assign spr_lb_raddr = {spr_bank, emit_x[LINE_ADDR_W-1:0]};

    // -----------------------------------------------------------------------
    // Renderer sequential logic
    // -----------------------------------------------------------------------
    integer ri;
    always @(posedge clk) begin
        if (!rst_n || !cfg_enabled_q || !cfg_valid_q ||
            (cfg_overlay_q && cfg_bypass_q)) begin
            r_state <= RS_IDLE;
            render_y <= 16'd0;
            wr_buf_q <= 1'b0;
            buf_full <= 2'b00;
            frame_toggle_q <= 1'b0;
            spr_bank <= 1'b0;
            backdrop_rgb_q <= 24'd0;
            clr_idx <= {LINE_ADDR_W{1'b0}};
            s0_valid <= 1'b0; s1_valid <= 1'b0; s2_valid <= 1'b0;
            cur_rem[0] <= 5'd0; cur_rem[1] <= 5'd0;
            cur_skip[0] <= 4'd0; cur_skip[1] <= 4'd0;
            map_resp_valid_q <= 1'b0;
            pat_resp_valid_q <= 1'b0;
            dec_valid <= 1'b0;
            job_stage[0] <= J_IDLE; job_stage[1] <= J_IDLE;
            fifo_cnt[0] <= 2'd0; fifo_cnt[1] <= 2'd0;
            fifo_wptr[0] <= 1'b0; fifo_wptr[1] <= 1'b0;
            fifo_rptr[0] <= 1'b0; fifo_rptr[1] <= 1'b0;
            spr_phase <= SP_SCAN;
            spr_scan_idx <= 5'd31;
            emit_x <= 16'd0;
            sp_row <= 128'd0;
            sp_left32 <= 32'd0;
            sp_pix_rem <= 5'd0;
            sp_col <= 5'd0;
            for (ri = 0; ri < 2; ri = ri + 1) begin
                line_ty[ri] <= 16'd0;
                line_ly[ri] <= 4'd0;
                line_row_base[ri] <= 32'd0;
                pf_tx[ri] <= 16'd0;
                pf_rem[ri] <= 16'd0;
                pf_first[ri] <= 1'b0;
                cur_skip[ri] <= 4'd0;
            end
        end else if (!prep_done_q) begin
            r_state <= RS_IDLE;
            s0_valid <= 1'b0; s1_valid <= 1'b0; s2_valid <= 1'b0;
            map_resp_valid_q <= 1'b0;
            pat_resp_valid_q <= 1'b0;
            dec_valid <= 1'b0;
            job_stage[0] <= J_IDLE; job_stage[1] <= J_IDLE;
        end else if (r_state == RS_IDLE) begin
            r_state <= RS_FRAME_INIT0;
            render_y <= 16'd0;
            wr_buf_q <= 1'b0;
            buf_full <= 2'b00;
            frame_toggle_q <= 1'b0;
            s0_valid <= 1'b0; s1_valid <= 1'b0; s2_valid <= 1'b0;
            map_resp_valid_q <= 1'b0;
            pat_resp_valid_q <= 1'b0;
            dec_valid <= 1'b0;
            job_stage[0] <= J_IDLE; job_stage[1] <= J_IDLE;
            fifo_cnt[0] <= 2'd0; fifo_cnt[1] <= 2'd0;
            fifo_wptr[0] <= 1'b0; fifo_wptr[1] <= 1'b0;
            fifo_rptr[0] <= 1'b0; fifo_rptr[1] <= 1'b0;
            emit_x <= 16'd0;
            map_rr <= 1'b0;
            pat_rr <= 1'b0;
        end else begin
            // Clear line-buffer ownership when the output engine consumes it.
            if (out_line_consumed_q)
                buf_full[out_line_buf_q] <= 1'b0;

            // ---------------- Emitter pipeline (always advances) ------------
            s0_valid <= 1'b0;
            if (emit_fire) begin
                s0_valid <= 1'b1;
                s0_x <= emit_x[LINE_ADDR_W-1:0];
                s0_l0_opaque <= e0_l0_opaque;
                s0_l0_high <= e0_l0_high;
                s0_l0_palidx <= e0_l0_palidx;
                s0_l1_opaque <= e0_l1_opaque;
                s0_l1_high <= e0_l1_high;
                s0_l1_palidx <= e0_l1_palidx;
            end
            s1_valid <= s0_valid;
            if (s0_valid) begin
                s1_x <= s0_x;
                s1_opaque <= e1_opaque_c;
                s1_palidx <= e1_palidx_c;
                s1_layer_alpha <= e1_alpha_c;
            end
            s2_valid <= s1_valid;
            if (s1_valid) begin
                s2_x <= s1_x;
                s2_opaque <= s1_opaque;
                s2_layer_alpha <= s1_layer_alpha;
            end

            // ---------------- Prefetch / FIFO / job updates ------------------
            if (r_state != RS_LINE_INIT) begin
                map_resp_valid_q <= map_re_o;
                if (map_re_o) map_resp_layer_q <= map_sched_layer;
                pat_resp_valid_q <= pat_re_o && !spr_pat_re;
                if (pat_re_o && !spr_pat_re) begin
                    pat_resp_layer_q <= pat_sched_layer;
                    pat_resp_right_q <= pat_sched_right;
                end

                if (map_re_o) begin
                    job_stage[map_sched_layer] <= J_WAIT_MAP;
                    map_rr <= ~map_sched_layer;
                end
                if (pat_re_o && !spr_pat_re) begin
                    job_stage[pat_sched_layer] <= pat_sched_right ? J_WAIT_PAT_R : J_WAIT_PAT_L;
                    pat_rr <= ~pat_sched_layer;
                end

                // Start new jobs
                if (l0_start) begin
                    job_stage[0] <= l0_map_ok ? J_NEED_MAP : J_PUSH;
                    job_trans[0] <= !l0_map_ok;
                    job_pal[0] <= 3'd0;
                    job_prio[0] <= 1'b0;
                    job_hflip[0] <= 1'b0;
                    job_push_row[0] <= 128'd0;
                    job_map_addr[0] <= l0_map_addr[12:0];
                    pf_tx[0] <= (pf_tx[0] + 16'd1 >= cfg_map_w_q[0])
                                ? 16'd0 : pf_tx[0] + 16'd1;
                    pf_rem[0] <= pf_rem[0] - l0_use;
                    pf_first[0] <= 1'b0;
                end
                if (l1_start) begin
                    job_stage[1] <= l1_map_ok ? J_NEED_MAP : J_PUSH;
                    job_trans[1] <= !l1_map_ok;
                    job_pal[1] <= 3'd0;
                    job_prio[1] <= 1'b0;
                    job_hflip[1] <= 1'b0;
                    job_push_row[1] <= 128'd0;
                    job_map_addr[1] <= l1_map_addr[12:0];
                    pf_tx[1] <= (pf_tx[1] + 16'd1 >= cfg_map_w_q[1])
                                ? 16'd0 : pf_tx[1] + 16'd1;
                    pf_rem[1] <= pf_rem[1] - l1_use;
                    pf_first[1] <= 1'b0;
                end

                // Map response decode: transparent/out-of-range entries push
                // immediately; active tiles enter the registered decode stage
                // so map BRAM output does not feed the address adders in the
                // same cycle.
                dec_valid <= 1'b0;
                if (map_resp_valid_q) begin
                    if (job_stage[map_resp_layer_q] == J_WAIT_MAP) begin
                        if (map_rdata_i[9:0] == 10'd0) begin
                            job_trans[map_resp_layer_q] <= 1'b1;
                            job_push_row[map_resp_layer_q] <= 128'd0;
                            job_stage[map_resp_layer_q] <= J_PUSH;
                        end else begin
                            dec_valid <= 1'b1;
                            dec_layer <= map_resp_layer_q;
                            dec_pal <= map_rdata_i[12:10];
                            dec_prio <= map_rdata_i[13];
                            dec_hflip <= map_rdata_i[14];
                            dec_py <= mr_py;
                            dec_tile_l <= mr_tile_l;
                            dec_bpp4 <= cfg_bpp4_q[map_resp_layer_q];
                            dec_tile16 <= cfg_tile16_q[map_resp_layer_q];
                            job_stage[map_resp_layer_q] <= J_DECODE;
                        end
                    end
                end

                // Complete previous decode-stage tile.
                if (dec_valid) begin
                    job_trans[dec_layer] <= 1'b0;
                    job_pal[dec_layer] <= dec_pal;
                    job_prio[dec_layer] <= dec_prio;
                    job_hflip[dec_layer] <= dec_hflip;
                    job_bpp4[dec_layer] <= dec_bpp4;
                    job_need_r[dec_layer] <= dec_tile16;
                    job_pat_l_ok[dec_layer] <= dec_ok_l;
                    job_pat_r_ok[dec_layer] <= dec_ok_r;
                    job_pat_l_half[dec_layer] <= dec_half_l;
                    job_pat_r_half[dec_layer] <= dec_half_r;
                    job_pat_l_word[dec_layer] <= dec_word_l;
                    job_pat_r_word[dec_layer] <= dec_word_r;
                    job_stage[dec_layer] <= J_NEED_PAT_L;
                end

                // Pattern response decode
                if (pat_resp_valid_q) begin
                    if (job_stage[pr_layer] == J_WAIT_PAT_L) begin
                        if (pr_bpp4) begin
                            if (job_need_r[pr_layer]) begin
                                job_left32[pr_layer] <= pr_word32;
                                job_stage[pr_layer] <= J_NEED_PAT_R;
                            end else begin
                                job_push_row[pr_layer] <= job_hflip[pr_layer]
                                    ? {rev_nib32(pr_word32), 96'd0}
                                    : {pr_word32, 96'd0};
                                job_stage[pr_layer] <= J_PUSH;
                            end
                        end else begin
                            if (job_need_r[pr_layer]) begin
                                job_left64[pr_layer] <= pr_word64;
                                job_stage[pr_layer] <= J_NEED_PAT_R;
                            end else begin
                                job_push_row[pr_layer] <= job_hflip[pr_layer]
                                    ? {rev_bytes64(pr_word64), 64'd0}
                                    : {pr_word64, 64'd0};
                                job_stage[pr_layer] <= J_PUSH;
                            end
                        end
                    end else if (job_stage[pr_layer] == J_WAIT_PAT_R) begin
                        if (pr_bpp4) begin
                            job_push_row[pr_layer] <= job_hflip[pr_layer]
                                ? {rev_nib64({job_left32[pr_layer], pr_word32}), 64'd0}
                                : {job_left32[pr_layer], pr_word32, 64'd0};
                        end else begin
                            job_push_row[pr_layer] <= job_hflip[pr_layer]
                                ? rev_bytes128({job_left64[pr_layer], pr_word64})
                                : {job_left64[pr_layer], pr_word64};
                        end
                        job_stage[pr_layer] <= J_PUSH;
                    end
                end

                // FIFO pushes / pops
                if (fifo_push0) begin
                    fifo_row[{1'b0, fifo_wptr[0]}] <= job_trans[0] ? 128'd0 : job_push_row[0];
                    fifo_pal[{1'b0, fifo_wptr[0]}] <= job_pal[0];
                    fifo_prio[{1'b0, fifo_wptr[0]}] <= job_prio[0];
                    fifo_trans[{1'b0, fifo_wptr[0]}] <= job_trans[0];
                    fifo_wptr[0] <= ~fifo_wptr[0];
                    job_stage[0] <= J_IDLE;
                end
                if (fifo_push1) begin
                    fifo_row[{1'b1, fifo_wptr[1]}] <= job_trans[1] ? 128'd0 : job_push_row[1];
                    fifo_pal[{1'b1, fifo_wptr[1]}] <= job_pal[1];
                    fifo_prio[{1'b1, fifo_wptr[1]}] <= job_prio[1];
                    fifo_trans[{1'b1, fifo_wptr[1]}] <= job_trans[1];
                    fifo_wptr[1] <= ~fifo_wptr[1];
                    job_stage[1] <= J_IDLE;
                end
                if (fifo_pop0) fifo_rptr[0] <= ~fifo_rptr[0];
                if (fifo_pop1) fifo_rptr[1] <= ~fifo_rptr[1];
                case ({fifo_push0, fifo_pop0})
                    2'b10: fifo_cnt[0] <= fifo_cnt[0] + 2'd1;
                    2'b01: fifo_cnt[0] <= fifo_cnt[0] - 2'd1;
                    default: fifo_cnt[0] <= fifo_cnt[0];
                endcase
                case ({fifo_push1, fifo_pop1})
                    2'b10: fifo_cnt[1] <= fifo_cnt[1] + 2'd1;
                    2'b01: fifo_cnt[1] <= fifo_cnt[1] - 2'd1;
                    default: fifo_cnt[1] <= fifo_cnt[1];
                endcase
            end

            // ---------------- Renderer main state machine --------------------
            case (r_state)
                RS_FRAME_INIT0: begin
                    render_y <= 16'd0;
                    spr_bank <= 1'b0;
                    line_ty[0] <= start_ty_q[0];
                    line_ly[0] <= start_ly_q[0];
                    line_row_base[0] <= start_row_base_q[0];
                    line_ty[1] <= start_ty_q[1];
                    line_ly[1] <= start_ly_q[1];
                    line_row_base[1] <= start_row_base_q[1];
                    r_state <= RS_FRAME_INIT1;
                end
                RS_FRAME_INIT1: begin
                    backdrop_rgb_q <= pal_rdata_i[23:0];
                    if (cfg_sprite_en_q) begin
                        clr_idx <= {LINE_ADDR_W{1'b0}};
                        r_state <= RS_SPR_CLEAR;
                    end else begin
                        r_state <= RS_LINE_WAIT;
                    end
                end
                RS_SPR_CLEAR: begin
                    if (clr_idx == (cfg_w_q[LINE_ADDR_W-1:0] - 1'b1)) begin
                        r_state <= RS_LINE_WAIT;
                    end else begin
                        clr_idx <= clr_idx + 1'b1;
                    end
                end
                RS_LINE_WAIT: begin
                    if (!buf_full[wr_buf_q])
                        r_state <= RS_LINE_INIT;
                end
                RS_LINE_INIT: begin
                    for (ri = 0; ri < 2; ri = ri + 1) begin
                        pf_tx[ri] <= start_tx_q[ri];
                        pf_rem[ri] <= cfg_layer_run_q[ri] ? cfg_w_q : 16'd0;
                        pf_first[ri] <= 1'b1;
                        fifo_cnt[ri] <= 2'd0;
                        fifo_wptr[ri] <= 1'b0;
                        fifo_rptr[ri] <= 1'b0;
                        job_stage[ri] <= J_IDLE;
                        cur_rem[ri] <= 5'd0;
                        cur_skip[ri] <= 4'd0;
                    end
                    map_resp_valid_q <= 1'b0;
                    pat_resp_valid_q <= 1'b0;
                    dec_valid <= 1'b0;
                    map_rr <= 1'b0;
                    pat_rr <= 1'b0;
                    s0_valid <= 1'b0;
                    s1_valid <= 1'b0;
                    s2_valid <= 1'b0;
                    emit_x <= 16'd0;
                    spr_phase <= SP_SCAN;
                    spr_scan_idx <= 5'd31;
                    sp_row <= 128'd0;
                    sp_left32 <= 32'd0;
                    sp_pix_rem <= 5'd0;
                    sp_col <= 5'd0;
                    if (cfg_sprite_en_q) r_state <= RS_SPR_FILL;
                    else                 r_state <= RS_EMIT_INIT;
                end
                RS_SPR_FILL: begin
                    case (spr_phase)
                        SP_SCAN: begin
                            // Issue OAM RAM read; data returns next cycle.
                            spr_phase <= SP_SCAN_WAIT;
                        end
                        SP_SCAN_WAIT: begin
                            if (!sp_hit) begin
                                if (spr_scan_idx == 5'd0) begin
                                    r_state <= RS_EMIT_INIT;
                                end else begin
                                    spr_scan_idx <= spr_scan_idx - 5'd1;
                                    spr_phase <= SP_SCAN;
                                end
                            end else begin
                                sp_x_s <= sp_x_s_w;
                                sp_behind <= oam_attr_i[8];
                                sp_pal <= oam_attr_i[7:4];
                                sp_hflip <= oam_attr_i[1];
                                sp_size16 <= oam_attr_i[3];
                                sp_addr_l <= sp_addr_l_w;
                                sp_addr_r <= sp_addr_r_w;
                                spr_phase <= SP_REQ_L;
                            end
                        end
                        SP_REQ_L: spr_phase <= SP_CAP_L;
                        SP_CAP_L: begin
                            sp_left32 <= sp_ok_l_w
                                ? (sp_addr_l[2] ? pat_rdata_i[31:0] : pat_rdata_i[63:32])
                                : 32'd0;
                            if (sp_size16) begin
                                spr_phase <= SP_REQ_R;
                            end else begin
                                sp_row <= sp_hflip
                                    ? {rev_nib32(sp_ok_l_w
                                        ? (sp_addr_l[2] ? pat_rdata_i[31:0] : pat_rdata_i[63:32])
                                        : 32'd0), 96'd0}
                                    : {(sp_ok_l_w
                                        ? (sp_addr_l[2] ? pat_rdata_i[31:0] : pat_rdata_i[63:32])
                                        : 32'd0), 96'd0};
                                sp_pix_rem <= 5'd8;
                                sp_col <= 5'd0;
                                spr_phase <= SP_WRITE;
                            end
                        end
                        SP_REQ_R: spr_phase <= SP_CAP_R;
                        SP_CAP_R: begin
                            sp_row <= sp_hflip
                                ? {rev_nib64({sp_left32,
                                    sp_ok_r_w ? (sp_addr_r[2] ? pat_rdata_i[31:0] : pat_rdata_i[63:32])
                                              : 32'd0}), 64'd0}
                                : {sp_left32,
                                   sp_ok_r_w ? (sp_addr_r[2] ? pat_rdata_i[31:0] : pat_rdata_i[63:32])
                                             : 32'd0, 64'd0};
                            sp_pix_rem <= 5'd16;
                            sp_col <= 5'd0;
                            spr_phase <= SP_WRITE;
                        end
                        SP_WRITE: begin
                            sp_row <= {sp_row[123:0], 4'b0000};
                            if (sp_pix_rem == 5'd1) begin
                                if (spr_scan_idx == 5'd0) begin
                                    r_state <= RS_EMIT_INIT;
                                end else begin
                                    spr_scan_idx <= spr_scan_idx - 5'd1;
                                    spr_phase <= SP_SCAN;
                                end
                            end else begin
                                sp_pix_rem <= sp_pix_rem - 5'd1;
                                sp_col <= sp_col + 5'd1;
                            end
                        end
                        default: spr_phase <= SP_SCAN;
                    endcase
                end
                RS_EMIT_INIT: begin
                    if (init_ready) begin
                        if (cfg_layer_run_q[0]) begin
                            cur_row[0] <= head_row0;
                            cur_pal[0] <= head_pal0;
                            cur_prio[0] <= head_prio0;
                            cur_trans[0] <= head_trans0;
                            cur_rem[0] <= (cfg_tile16_q[0] ? 5'd16 : 5'd8) -
                                          {1'b0, start_lx_q[0]};
                            cur_skip[0] <= start_lx_q[0];
                        end
                        if (cfg_layer_run_q[1]) begin
                            cur_row[1] <= head_row1;
                            cur_pal[1] <= head_pal1;
                            cur_prio[1] <= head_prio1;
                            cur_trans[1] <= head_trans1;
                            cur_rem[1] <= (cfg_tile16_q[1] ? 5'd16 : 5'd8) -
                                          {1'b0, start_lx_q[1]};
                            cur_skip[1] <= start_lx_q[1];
                        end
                        emit_x <= 16'd0;
                        r_state <= RS_EMIT_SKIP;
                    end
                end
                RS_EMIT_SKIP: begin
                    if ((!cfg_layer_run_q[0] || (cur_skip[0] == 4'd0)) &&
                        (!cfg_layer_run_q[1] || (cur_skip[1] == 4'd0))) begin
                        r_state <= RS_EMIT_RUN;
                    end else begin
                        if (cfg_layer_run_q[0] && (cur_skip[0] != 4'd0)) begin
                            cur_row[0] <= cfg_bpp4_q[0]
                                ? {cur_row[0][123:0], 4'd0}
                                : {cur_row[0][119:0], 8'd0};
                            cur_skip[0] <= cur_skip[0] - 4'd1;
                        end
                        if (cfg_layer_run_q[1] && (cur_skip[1] != 4'd0)) begin
                            cur_row[1] <= cfg_bpp4_q[1]
                                ? {cur_row[1][123:0], 4'd0}
                                : {cur_row[1][119:0], 8'd0};
                            cur_skip[1] <= cur_skip[1] - 4'd1;
                        end
                    end
                end
                RS_EMIT_RUN: begin
                    if (emit_fire) begin
                        if (cfg_layer_run_q[0]) begin
                            if (cur_rem[0] == 5'd1) begin
                                if (fifo_cnt[0] != 2'd0) begin
                                    cur_row[0] <= head_row0;
                                    cur_pal[0] <= head_pal0;
                                    cur_prio[0] <= head_prio0;
                                    cur_trans[0] <= head_trans0;
                                    cur_rem[0] <= cfg_tile16_q[0] ? 5'd16 : 5'd8;
                                end else begin
                                    cur_rem[0] <= 5'd0;
                                end
                            end else begin
                                cur_row[0] <= cfg_bpp4_q[0]
                                    ? {cur_row[0][123:0], 4'd0}
                                    : {cur_row[0][119:0], 8'd0};
                                cur_rem[0] <= cur_rem[0] - 5'd1;
                            end
                        end
                        if (cfg_layer_run_q[1]) begin
                            if (cur_rem[1] == 5'd1) begin
                                if (fifo_cnt[1] != 2'd0) begin
                                    cur_row[1] <= head_row1;
                                    cur_pal[1] <= head_pal1;
                                    cur_prio[1] <= head_prio1;
                                    cur_trans[1] <= head_trans1;
                                    cur_rem[1] <= cfg_tile16_q[1] ? 5'd16 : 5'd8;
                                end else begin
                                    cur_rem[1] <= 5'd0;
                                end
                            end else begin
                                cur_row[1] <= cfg_bpp4_q[1]
                                    ? {cur_row[1][123:0], 4'd0}
                                    : {cur_row[1][119:0], 8'd0};
                                cur_rem[1] <= cur_rem[1] - 5'd1;
                            end
                        end
                        if (emit_last) begin
                            r_state <= RS_EMIT_FLUSH;
                        end else begin
                            emit_x <= emit_x + 16'd1;
                        end
                    end else if (!emit_ready) begin
                        if (cfg_layer_run_q[0] && (cur_rem[0] == 5'd0) &&
                            (fifo_cnt[0] != 2'd0)) begin
                            cur_row[0] <= head_row0;
                            cur_pal[0] <= head_pal0;
                            cur_prio[0] <= head_prio0;
                            cur_trans[0] <= head_trans0;
                            cur_rem[0] <= cfg_tile16_q[0] ? 5'd16 : 5'd8;
                        end
                        if (cfg_layer_run_q[1] && (cur_rem[1] == 5'd0) &&
                            (fifo_cnt[1] != 2'd0)) begin
                            cur_row[1] <= head_row1;
                            cur_pal[1] <= head_pal1;
                            cur_prio[1] <= head_prio1;
                            cur_trans[1] <= head_trans1;
                            cur_rem[1] <= cfg_tile16_q[1] ? 5'd16 : 5'd8;
                        end
                    end
                end
                RS_EMIT_FLUSH: begin
                    if (!s0_valid && !s1_valid && !s2_valid &&
                        (job_stage[0] == J_IDLE) && (job_stage[1] == J_IDLE) &&
                        !map_resp_valid_q && !pat_resp_valid_q && !dec_valid) begin
                        r_state <= RS_LINE_DONE;
                    end
                end
                RS_LINE_DONE: begin
                    buf_full[wr_buf_q] <= 1'b1;
                    wr_buf_q <= ~wr_buf_q;
                    if (cfg_sprite_en_q)
                        spr_bank <= ~spr_bank;
                    if (cfg_layer_run_q[0]) begin
                        if (line_ly[0] == (cfg_tile16_q[0] ? 4'd15 : 4'd7)) begin
                            line_ly[0] <= 4'd0;
                            if (line_ty[0] + 16'd1 >= cfg_map_h_q[0]) begin
                                line_ty[0] <= 16'd0;
                                line_row_base[0] <= {16'd0, cfg_map_base_q[0]};
                            end else begin
                                line_ty[0] <= line_ty[0] + 16'd1;
                                line_row_base[0] <= line_row_base[0] + {16'd0, cfg_stride_eff_q[0]};
                            end
                        end else begin
                            line_ly[0] <= line_ly[0] + 4'd1;
                        end
                    end
                    if (cfg_layer_run_q[1]) begin
                        if (line_ly[1] == (cfg_tile16_q[1] ? 4'd15 : 4'd7)) begin
                            line_ly[1] <= 4'd0;
                            if (line_ty[1] + 16'd1 >= cfg_map_h_q[1]) begin
                                line_ty[1] <= 16'd0;
                                line_row_base[1] <= {16'd0, cfg_map_base_q[1]};
                            end else begin
                                line_ty[1] <= line_ty[1] + 16'd1;
                                line_row_base[1] <= line_row_base[1] + {16'd0, cfg_stride_eff_q[1]};
                            end
                        end else begin
                            line_ly[1] <= line_ly[1] + 4'd1;
                        end
                    end
                    if (render_y + 16'd1 >= cfg_h_q) begin
                        render_y <= 16'd0;
                        frame_toggle_q <= ~frame_toggle_q;
                        r_state <= RS_FRAME_INIT0;
                    end else begin
                        render_y <= render_y + 16'd1;
                        r_state <= RS_LINE_WAIT;
                    end
                end
                default: r_state <= RS_IDLE;
            endcase
        end
    end

    // -----------------------------------------------------------------------
    // Output engine sequential logic
    // -----------------------------------------------------------------------
    always @(posedge clk) begin
        if (!rst_n || !cfg_enabled_q || !cfg_valid_q || !prep_done_q) begin
            o_state <= OS_IDLE;
            out_x <= 16'd0;
            out_y <= 16'd0;
            gen_rd_valid <= 1'b0;
            gen_user_q <= 1'b0;
            gen_last_q <= 1'b0;
            ov_rd_valid <= 1'b0;
            ov_x <= 16'd0;
            out_line_consumed_q <= 1'b0;
            out_line_buf_q <= 1'b0;
            b0_valid <= 1'b0;
            b0_base <= 24'd0;
            b0_ov <= 24'd0;
            b0_alpha <= 8'd0;
            b0_user <= 1'b0;
            b0_last <= 1'b0;
            b1_valid <= 1'b0;
            b2_valid <= 1'b0;
            b1_base <= 24'd0;
            b1_ov <= 24'd0;
            b1_alpha <= 8'd0;
            b1_plo_r <= 13'sd0; b1_phi_r <= 13'sd0;
            b1_plo_g <= 13'sd0; b1_phi_g <= 13'sd0;
            b1_plo_b <= 13'sd0; b1_phi_b <= 13'sd0;
            b1_user <= 1'b0; b1_last <= 1'b0;
            bc_valid <= 1'b0;
            bc_base <= 24'd0; bc_ov <= 24'd0; bc_alpha <= 8'd0;
            bc_delta_r <= 9'sd0; bc_delta_g <= 9'sd0; bc_delta_b <= 9'sd0;
            bc_user <= 1'b0; bc_last <= 1'b0;
            b2_data <= 24'd0;
            b2_user <= 1'b0; b2_last <= 1'b0;
        end else begin
            out_line_consumed_q <= 1'b0;

            if (o_state == OS_IDLE) begin
                    out_x <= 16'd0;
                out_y <= 16'd0;
                gen_rd_valid <= 1'b0;
                ov_rd_valid <= 1'b0;
                ov_x <= 16'd0;
                b0_valid <= 1'b0;
                b1_valid <= 1'b0;
                bc_valid <= 1'b0;
                b2_valid <= 1'b0;
                if (cfg_overlay_q && cfg_bypass_q)
                    o_state <= OS_BYPASS;
                else if (cfg_overlay_q)
                    o_state <= OS_OV_WAIT;
                else
                    o_state <= OS_GEN_WAIT;
            end else begin
                // Blend pipeline advances for overlay modes regardless of line
                // wait/runs so pending pixels drain during inter-line gaps.
                if (cfg_overlay_q && !cfg_bypass_q) begin
                    if (ov_blend_advance) begin
                        b2_valid <= bc_valid;
                        if (bc_valid) begin
                            b2_data <= b2_rgb_w;
                            b2_user <= bc_user;
                            b2_last <= bc_last;
                        end
                        bc_valid <= b1_valid;
                        if (b1_valid) begin
                            bc_base <= b1_base;
                            bc_ov <= b1_ov;
                            bc_alpha <= b1_alpha;
                            bc_delta_r <= b1_delta17_r[8:0];
                            bc_delta_g <= b1_delta17_g[8:0];
                            bc_delta_b <= b1_delta17_b[8:0];
                            bc_user <= b1_user;
                            bc_last <= b1_last;
                        end
                        b1_valid <= b0_valid;
                        if (b0_valid) begin
                            b1_base <= b0_base;
                            b1_ov <= b0_ov;
                            b1_alpha <= b0_alpha;
                            b1_plo_r <= mul9x4(bd_r, b0_alpha[3:0]);
                            b1_phi_r <= mul9x4(bd_r, b0_alpha[7:4]);
                            b1_plo_g <= mul9x4(bd_g, b0_alpha[3:0]);
                            b1_phi_g <= mul9x4(bd_g, b0_alpha[7:4]);
                            b1_plo_b <= mul9x4(bd_b, b0_alpha[3:0]);
                            b1_phi_b <= mul9x4(bd_b, b0_alpha[7:4]);
                            b1_user <= b0_user;
                            b1_last <= b0_last;
                        end
                        b0_valid <= ov_input_fire;
                        if (ov_input_fire) begin
                            b0_base <= s_axis_tdata_i;
                            b0_ov <= lb_rgb_w;
                            b0_alpha <= lb_alpha_w;
                            b0_user <= s_axis_tuser_i;
                            b0_last <= s_axis_tlast_i;
                        end
                    end
                end

                case (o_state)
                    OS_GEN_WAIT: begin
                        if (buf_full[rd_buf_q]) begin
                            out_x <= 16'd0;
                            gen_rd_valid <= 1'b0;
                            o_state <= OS_GEN_RUN;
                        end
                    end
                    OS_GEN_RUN: begin
                        if (gen_issue) begin
                            gen_rd_valid <= 1'b1;
                            gen_user_q <= (out_y == 16'd0) && (out_x == 16'd0);
                            gen_last_q <= (out_x == (cfg_w_q - 16'd1));
                            if (out_x == (cfg_w_q - 16'd1)) begin
                                out_line_consumed_q <= 1'b1;
                                out_line_buf_q <= rd_buf_q;
                                out_x <= cfg_w_q;
                            end else begin
                                out_x <= out_x + 16'd1;
                            end
                        end else if (gen_rd_valid && out_ready_i) begin
                            gen_rd_valid <= 1'b0;
                            if (out_x == cfg_w_q) begin
                                rd_buf_q <= ~rd_buf_q;
                                out_y <= (out_y == (cfg_h_q - 16'd1)) ? 16'd0 : out_y + 16'd1;
                                o_state <= OS_GEN_WAIT;
                            end
                        end
                    end
                    OS_OV_WAIT: begin
                        if (buf_full[rd_buf_q]) begin
                            ov_rd_valid <= 1'b1;
                            ov_x <= 16'd0;
                            o_state <= OS_OV_RUN;
                        end
                    end
                    OS_OV_RUN: begin
                        if (ov_input_fire) begin
                            if (ov_x == (cfg_w_q - 16'd1)) begin
                                out_line_consumed_q <= 1'b1;
                                out_line_buf_q <= rd_buf_q;
                                ov_rd_valid <= 1'b0;
                                rd_buf_q <= ~rd_buf_q;
                                o_state <= OS_OV_WAIT;
                            end else begin
                                ov_x <= ov_x + 16'd1;
                            end
                        end
                    end
                    default: ;  // OS_BYPASS handled combinationally
                endcase
            end
        end
    end

    assign active_o = cfg_enabled_q && cfg_valid_q && prep_done_q;
    assign busy_o   = (r_state != RS_IDLE) || (o_state != OS_IDLE);

endmodule
