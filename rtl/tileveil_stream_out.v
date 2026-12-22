// tileveil_stream_out.v — small AXI4-Stream output FIFO with sideband framing.
//
// Holds up to DEPTH pixels (power of two) and presents the head as a standard
// AXI4-Stream channel. tuser/tlast travel with each pixel. Data remains stable
// while tvalid && !tready. `flush` clears the FIFO and deasserts tvalid
// immediately (used when the core is disabled/reconfigured).

module tileveil_stream_out #(
    parameter DATA_W = 24,
    parameter DEPTH  = 4,
    parameter PTR_W  = 2
) (
    input  wire              clk,
    input  wire              rst_n,
    input  wire              flush,

    // Input side (from line-buffer read engine)
    input  wire              s_valid,
    output wire              s_ready,
    input  wire [DATA_W-1:0] s_data,
    input  wire              s_user,
    input  wire              s_last,

    // AXI4-Stream master
    output wire              m_valid,
    input  wire              m_ready,
    output wire [DATA_W-1:0] m_data,
    output wire              m_user,
    output wire              m_last
);

    localparam FIFO_W = DATA_W + 2;  // {user, last, data}

    reg [FIFO_W-1:0] mem [0:DEPTH-1];
    reg [PTR_W-1:0]  wr_ptr;
    reg [PTR_W-1:0]  rd_ptr;
    reg [PTR_W:0]    count;

    wire push = s_valid && s_ready;
    wire pop  = m_valid && m_ready;

    // DEPTH is a power of two, so the MSB of count indicates full.
    assign s_ready = !flush && !count[PTR_W];
    assign m_valid = !flush && (count != {(PTR_W+1){1'b0}});
    assign {m_user, m_last, m_data} = mem[rd_ptr];

    always @(posedge clk) begin
        if (!rst_n || flush) begin
            wr_ptr <= {PTR_W{1'b0}};
            rd_ptr <= {PTR_W{1'b0}};
            count  <= {(PTR_W+1){1'b0}};
        end else begin
            if (push) begin
                mem[wr_ptr] <= {s_user, s_last, s_data};
                wr_ptr      <= wr_ptr + 1'b1;
            end
            if (pop)
                rd_ptr <= rd_ptr + 1'b1;
            case ({push, pop})
                2'b10:   count <= count + 1'b1;
                2'b01:   count <= count - 1'b1;
                default: count <= count;
            endcase
        end
    end

endmodule
