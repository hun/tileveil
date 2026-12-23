// tileveil_ram_sdp.v — compact simple dual-port RAM wrapper for TileVeil.
//
// Inference wrapper for TileVeil SDP BRAMs (pattern RAM has its own byte-write
// wrapper): registered write request (one-cycle
// write commit) and registered synchronous read output (one-cycle read latency
// from re/raddr presentation to rdata). The shorter pipeline is appropriate
// for the TileVeil 148.5 MHz pixel-domain target; the tile prefetch engine hides
// the read latency.

module tileveil_ram_sdp #(
    parameter WIDTH  = 16,
    parameter DEPTH  = 1024,
    parameter ADDR_W = 10
) (
    input  wire              clk,
    input  wire              we,
    input  wire [ADDR_W-1:0] waddr,
    input  wire [WIDTH-1:0]  wdata,
    input  wire              re,
    input  wire [ADDR_W-1:0] raddr,
    output reg  [WIDTH-1:0]  rdata
);

    reg [WIDTH-1:0] mem [0:DEPTH-1];

    reg              we_q;
    reg [ADDR_W-1:0] wa_q;
    reg [WIDTH-1:0]  wd_q;

    always @(posedge clk) begin
        we_q <= we;
        wa_q <= waddr;
        wd_q <= wdata;

        if (we_q)
            mem[wa_q] <= wd_q;

        if (re)
            rdata <= mem[raddr];
    end

endmodule
