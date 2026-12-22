// tileveil_pattern_ram.v — 1024 x 64-bit packed pattern RAM for TileVeil.
//
// Byte-granular CPU writes (pattern aperture) are mapped onto byte write
// enables of a 64-bit-wide BRAM word. Read port returns one 64-bit word per
// cycle (registered output). Kept separate from tileveil_ram_sdp so the CPU
// aperture can write individual pattern bytes without read-modify-write.

module tileveil_pattern_ram (
    input  wire        clk,
    input  wire        we,
    input  wire [9:0]  waddr,
    input  wire [2:0]  wbyte,
    input  wire [7:0]  wdata,
    input  wire        re,
    input  wire [9:0]  raddr,
    output reg  [63:0] rdata
);

    reg [63:0] mem [0:1023];

    always @(posedge clk) begin
        if (we) begin
            // Big-endian byte lanes inside the 64-bit word: byte 0 at [63:56].
            case (wbyte)
                3'd0: mem[waddr][63:56] <= wdata;
                3'd1: mem[waddr][55:48] <= wdata;
                3'd2: mem[waddr][47:40] <= wdata;
                3'd3: mem[waddr][39:32] <= wdata;
                3'd4: mem[waddr][31:24] <= wdata;
                3'd5: mem[waddr][23:16] <= wdata;
                3'd6: mem[waddr][15:8]  <= wdata;
                default: mem[waddr][7:0] <= wdata;
            endcase
        end
        if (re)
            rdata <= mem[raddr];
    end

endmodule
