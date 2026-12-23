// tileveil_aperture.v — auto-incrementing write apertures for TileVeil.
//
// Index writes set the aperture pointer; data writes emit a one-cycle
// registered write request to the target memory and increment the pointer
// (including past the end, matching the model semantics). Out-of-range writes
// are ignored.

module tileveil_aperture (
    input  wire        clk,
    input  wire        rst_n,

    // Palette aperture
    input  wire [31:0] clut_idx_i,
    input  wire        clut_idx_wr_i,
    input  wire [31:0] clut_data_i,
    input  wire        clut_data_wr_i,
    output reg         clut_we_o,
    output reg  [8:0]  clut_addr_o,
    output reg  [31:0] clut_data_o,

    // Map aperture
    input  wire [31:0] map_idx_i,
    input  wire        map_idx_wr_i,
    input  wire [31:0] map_data_i,
    input  wire        map_data_wr_i,
    output reg         map_we_o,
    output reg  [12:0] map_addr_o,
    output reg  [15:0] map_data_o,

    // Pattern byte aperture
    input  wire [31:0] pat_idx_i,
    input  wire        pat_idx_wr_i,
    input  wire [31:0] pat_data_i,
    input  wire        pat_data_wr_i,
    output reg         pat_we_o,
    output reg  [12:0] pat_addr_o,
    output reg  [7:0]  pat_data_o,

    // OAM XY/tile aperture
    input  wire [31:0] oam_idx_i,
    input  wire        oam_idx_wr_i,
    input  wire [31:0] oam_data_i,
    input  wire        oam_data_wr_i,
    output reg         oam_we_o,
    output reg  [4:0]  oam_addr_o,
    output reg  [31:0] oam_data_o,

    // OAM attribute aperture
    input  wire [31:0] oam_attr_idx_i,
    input  wire        oam_attr_idx_wr_i,
    input  wire [31:0] oam_attr_data_i,
    input  wire        oam_attr_data_wr_i,
    output reg         oam_attr_we_o,
    output reg  [4:0]  oam_attr_addr_o,
    output reg  [31:0] oam_attr_data_o
);

    reg [31:0] clut_idx, map_idx, pat_idx, oam_idx, oam_attr_idx;
    reg clut_in_range_q, map_in_range_q, pat_in_range_q;
    reg oam_in_range_q, oam_attr_in_range_q;

    always @(posedge clk) begin
        if (!rst_n) begin
            clut_idx <= 32'd0;
            map_idx <= 32'd0;
            pat_idx <= 32'd0;
            oam_idx <= 32'd0;
            oam_attr_idx <= 32'd0;
            clut_in_range_q <= 1'b1;
            map_in_range_q <= 1'b1;
            pat_in_range_q <= 1'b1;
            oam_in_range_q <= 1'b1;
            oam_attr_in_range_q <= 1'b1;
            clut_we_o <= 1'b0;
            map_we_o <= 1'b0;
            pat_we_o <= 1'b0;
            oam_we_o <= 1'b0;
            oam_attr_we_o <= 1'b0;
            clut_addr_o <= 9'd0;
            clut_data_o <= 32'd0;
            map_addr_o <= 13'd0;
            map_data_o <= 16'd0;
            pat_addr_o <= 13'd0;
            pat_data_o <= 8'd0;
            oam_addr_o <= 5'd0;
            oam_data_o <= 32'd0;
            oam_attr_addr_o <= 5'd0;
            oam_attr_data_o <= 32'd0;
        end else begin
            // Default write strobes low; one-cycle pulses are registered below.
            clut_we_o <= 1'b0;
            map_we_o <= 1'b0;
            pat_we_o <= 1'b0;
            oam_we_o <= 1'b0;
            oam_attr_we_o <= 1'b0;

            if (clut_idx_wr_i) begin
                clut_idx <= clut_idx_i;
                clut_in_range_q <= (clut_idx_i < 32'd512);
            end else if (clut_data_wr_i) begin
                if (clut_in_range_q) begin
                    clut_we_o <= 1'b1;
                    clut_addr_o <= clut_idx[8:0];
                    clut_data_o <= clut_data_i;
                end
                clut_idx <= clut_idx + 32'd1;
                clut_in_range_q <= (clut_idx < 32'd511);
            end

            if (map_idx_wr_i) begin
                map_idx <= map_idx_i;
                map_in_range_q <= (map_idx_i < 32'd8192);
            end else if (map_data_wr_i) begin
                if (map_in_range_q) begin
                    map_we_o <= 1'b1;
                    map_addr_o <= map_idx[12:0];
                    map_data_o <= map_data_i[15:0];
                end
                map_idx <= map_idx + 32'd1;
                map_in_range_q <= (map_idx < 32'd8191);
            end

            if (pat_idx_wr_i) begin
                pat_idx <= pat_idx_i;
                pat_in_range_q <= (pat_idx_i < 32'd8192);
            end else if (pat_data_wr_i) begin
                if (pat_in_range_q) begin
                    pat_we_o <= 1'b1;
                    pat_addr_o <= pat_idx[12:0];
                    pat_data_o <= pat_data_i[7:0];
                end
                pat_idx <= pat_idx + 32'd1;
                pat_in_range_q <= (pat_idx < 32'd8191);
            end

            if (oam_idx_wr_i) begin
                oam_idx <= oam_idx_i;
                oam_in_range_q <= (oam_idx_i < 32'd32);
            end else if (oam_data_wr_i) begin
                if (oam_in_range_q) begin
                    oam_we_o <= 1'b1;
                    oam_addr_o <= oam_idx[4:0];
                    oam_data_o <= oam_data_i;
                end
                oam_idx <= oam_idx + 32'd1;
                oam_in_range_q <= (oam_idx < 32'd31);
            end

            if (oam_attr_idx_wr_i) begin
                oam_attr_idx <= oam_attr_idx_i;
                oam_attr_in_range_q <= (oam_attr_idx_i < 32'd32);
            end else if (oam_attr_data_wr_i) begin
                if (oam_attr_in_range_q) begin
                    oam_attr_we_o <= 1'b1;
                    oam_attr_addr_o <= oam_attr_idx[4:0];
                    oam_attr_data_o <= oam_attr_data_i;
                end
                oam_attr_idx <= oam_attr_idx + 32'd1;
                oam_attr_in_range_q <= (oam_attr_idx < 32'd31);
            end
        end
    end

endmodule
