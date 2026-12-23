
module tileveil_regs
  (
    input   wire aclk,
    input   wire areset_n,
    input   wire awvalid,
    output  wire awready,
    input   wire [11:0] awaddr,
    input   wire [2:0] awprot,
    input   wire wvalid,
    output  wire wready,
    input   wire [31:0] wdata,
    input   wire [3:0] wstrb,
    output  wire bvalid,
    input   wire bready,
    output  wire [1:0] bresp,
    input   wire arvalid,
    output  wire arready,
    input   wire [11:0] araddr,
    input   wire [2:0] arprot,
    output  wire rvalid,
    input   wire rready,
    output  reg [31:0] rdata,
    output  wire [1:0] rresp,

    // REG CTRL
    output  wire CTRL_ENABLE_o,
    output  wire CTRL_MODE_o,
    output  wire CTRL_BYPASS_o,
    output  wire [1:0] CTRL_MODE_SEL_o,

    // REG STATUS
    input   wire [31:0] STATUS_i,

    // REG GEOM_W
    output  wire [31:0] GEOM_W_o,

    // REG GEOM_H
    output  wire [31:0] GEOM_H_o,

    // REG BG_ENABLE
    output  wire BG_ENABLE_BG0_o,
    output  wire BG_ENABLE_BG1_o,
    output  wire BG_ENABLE_BG0_TILE16_o,
    output  wire BG_ENABLE_BG1_TILE16_o,

    // REG SPRITE_CTRL
    output  wire SPRITE_CTRL_ENABLE_o,
    output  wire SPRITE_CTRL_PAL_BANK_o,

    // REG SPR_PAT_BASE
    output  wire [31:0] SPR_PAT_BASE_o,

    // REG MAP_BASE
    output  wire [15:0] BG0_MAP_BASE_INDEX_o,

    // REG PAT_BASE
    output  wire [15:0] BG0_PAT_BASE_OFFSET_o,

    // REG SCROLL_X
    output  wire [15:0] BG0_SCROLL_X_SCROLL_o,

    // REG SCROLL_Y
    output  wire [15:0] BG0_SCROLL_Y_SCROLL_o,

    // REG MAP_W
    output  wire [15:0] BG0_MAP_W_VALUE_o,

    // REG MAP_H
    output  wire [15:0] BG0_MAP_H_VALUE_o,

    // REG STRIDE
    output  wire [15:0] BG0_STRIDE_VALUE_o,

    // REG ALPHA
    output  wire [7:0] BG0_ALPHA_ALPHA_o,
    output  wire [1:0] BG0_ALPHA_PAL_BANK_o,

    // REG MAP_BASE
    output  wire [15:0] BG1_MAP_BASE_INDEX_o,

    // REG PAT_BASE
    output  wire [15:0] BG1_PAT_BASE_OFFSET_o,

    // REG SCROLL_X
    output  wire [15:0] BG1_SCROLL_X_SCROLL_o,

    // REG SCROLL_Y
    output  wire [15:0] BG1_SCROLL_Y_SCROLL_o,

    // REG MAP_W
    output  wire [15:0] BG1_MAP_W_VALUE_o,

    // REG MAP_H
    output  wire [15:0] BG1_MAP_H_VALUE_o,

    // REG STRIDE
    output  wire [15:0] BG1_STRIDE_VALUE_o,

    // REG ALPHA
    output  wire [7:0] BG1_ALPHA_ALPHA_o,
    output  wire [1:0] BG1_ALPHA_PAL_BANK_o,

    // REG CLUT_WR
    output  wire [31:0] CLUT_WR_o,
    output  wire CLUT_WR_wr_o,

    // REG CLUT_DATA
    output  wire [31:0] CLUT_DATA_o,
    output  wire CLUT_DATA_wr_o,

    // REG MAP_WR
    output  wire [31:0] MAP_WR_o,
    output  wire MAP_WR_wr_o,

    // REG MAP_DATA
    output  wire [31:0] MAP_DATA_o,
    output  wire MAP_DATA_wr_o,

    // REG PAT_WR
    output  wire [31:0] PAT_WR_o,
    output  wire PAT_WR_wr_o,

    // REG PAT_DATA
    output  wire [31:0] PAT_DATA_o,
    output  wire PAT_DATA_wr_o,

    // REG OAM_WR
    output  wire [31:0] OAM_WR_o,
    output  wire OAM_WR_wr_o,

    // REG OAM_DATA
    output  wire [31:0] OAM_DATA_o,
    output  wire OAM_DATA_wr_o,

    // REG OAM_ATTR_WR
    output  wire [31:0] OAM_ATTR_WR_o,
    output  wire OAM_ATTR_WR_wr_o,

    // REG OAM_ATTR_DATA
    output  wire [31:0] OAM_ATTR_DATA_o,
    output  wire OAM_ATTR_DATA_wr_o
  );
  reg wr_req;
  reg wr_ack;
  reg [11:2] wr_addr;
  reg [31:0] wr_data;
  reg axi_awset;
  reg axi_wset;
  reg axi_wdone;
  reg rd_req;
  reg rd_ack;
  reg [11:2] rd_addr;
  reg [31:0] rd_data;
  reg axi_arset;
  reg axi_rdone;
  reg CTRL_ENABLE_reg;
  reg CTRL_MODE_reg;
  reg CTRL_BYPASS_reg;
  reg [1:0] CTRL_MODE_SEL_reg;
  reg CTRL_wreq;
  wire CTRL_wack;
  reg [31:0] GEOM_W_reg;
  reg GEOM_W_wreq;
  wire GEOM_W_wack;
  reg [31:0] GEOM_H_reg;
  reg GEOM_H_wreq;
  wire GEOM_H_wack;
  reg BG_ENABLE_BG0_reg;
  reg BG_ENABLE_BG1_reg;
  reg BG_ENABLE_BG0_TILE16_reg;
  reg BG_ENABLE_BG1_TILE16_reg;
  reg BG_ENABLE_wreq;
  wire BG_ENABLE_wack;
  reg SPRITE_CTRL_ENABLE_reg;
  reg SPRITE_CTRL_PAL_BANK_reg;
  reg SPRITE_CTRL_wreq;
  wire SPRITE_CTRL_wack;
  reg [31:0] SPR_PAT_BASE_reg;
  reg SPR_PAT_BASE_wreq;
  wire SPR_PAT_BASE_wack;
  reg [15:0] BG0_MAP_BASE_INDEX_reg;
  reg BG0_MAP_BASE_wreq;
  wire BG0_MAP_BASE_wack;
  reg [15:0] BG0_PAT_BASE_OFFSET_reg;
  reg BG0_PAT_BASE_wreq;
  wire BG0_PAT_BASE_wack;
  reg [15:0] BG0_SCROLL_X_SCROLL_reg;
  reg BG0_SCROLL_X_wreq;
  wire BG0_SCROLL_X_wack;
  reg [15:0] BG0_SCROLL_Y_SCROLL_reg;
  reg BG0_SCROLL_Y_wreq;
  wire BG0_SCROLL_Y_wack;
  reg [15:0] BG0_MAP_W_VALUE_reg;
  reg BG0_MAP_W_wreq;
  wire BG0_MAP_W_wack;
  reg [15:0] BG0_MAP_H_VALUE_reg;
  reg BG0_MAP_H_wreq;
  wire BG0_MAP_H_wack;
  reg [15:0] BG0_STRIDE_VALUE_reg;
  reg BG0_STRIDE_wreq;
  wire BG0_STRIDE_wack;
  reg [7:0] BG0_ALPHA_ALPHA_reg;
  reg [1:0] BG0_ALPHA_PAL_BANK_reg;
  reg BG0_ALPHA_wreq;
  wire BG0_ALPHA_wack;
  reg [15:0] BG1_MAP_BASE_INDEX_reg;
  reg BG1_MAP_BASE_wreq;
  wire BG1_MAP_BASE_wack;
  reg [15:0] BG1_PAT_BASE_OFFSET_reg;
  reg BG1_PAT_BASE_wreq;
  wire BG1_PAT_BASE_wack;
  reg [15:0] BG1_SCROLL_X_SCROLL_reg;
  reg BG1_SCROLL_X_wreq;
  wire BG1_SCROLL_X_wack;
  reg [15:0] BG1_SCROLL_Y_SCROLL_reg;
  reg BG1_SCROLL_Y_wreq;
  wire BG1_SCROLL_Y_wack;
  reg [15:0] BG1_MAP_W_VALUE_reg;
  reg BG1_MAP_W_wreq;
  wire BG1_MAP_W_wack;
  reg [15:0] BG1_MAP_H_VALUE_reg;
  reg BG1_MAP_H_wreq;
  wire BG1_MAP_H_wack;
  reg [15:0] BG1_STRIDE_VALUE_reg;
  reg BG1_STRIDE_wreq;
  wire BG1_STRIDE_wack;
  reg [7:0] BG1_ALPHA_ALPHA_reg;
  reg [1:0] BG1_ALPHA_PAL_BANK_reg;
  reg BG1_ALPHA_wreq;
  wire BG1_ALPHA_wack;
  reg [31:0] CLUT_WR_reg;
  reg CLUT_WR_wreq;
  wire CLUT_WR_wack;
  reg CLUT_WR_wstrb;
  reg [31:0] CLUT_DATA_reg;
  reg CLUT_DATA_wreq;
  wire CLUT_DATA_wack;
  reg CLUT_DATA_wstrb;
  reg [31:0] MAP_WR_reg;
  reg MAP_WR_wreq;
  wire MAP_WR_wack;
  reg MAP_WR_wstrb;
  reg [31:0] MAP_DATA_reg;
  reg MAP_DATA_wreq;
  wire MAP_DATA_wack;
  reg MAP_DATA_wstrb;
  reg [31:0] PAT_WR_reg;
  reg PAT_WR_wreq;
  wire PAT_WR_wack;
  reg PAT_WR_wstrb;
  reg [31:0] PAT_DATA_reg;
  reg PAT_DATA_wreq;
  wire PAT_DATA_wack;
  reg PAT_DATA_wstrb;
  reg [31:0] OAM_WR_reg;
  reg OAM_WR_wreq;
  wire OAM_WR_wack;
  reg OAM_WR_wstrb;
  reg [31:0] OAM_DATA_reg;
  reg OAM_DATA_wreq;
  wire OAM_DATA_wack;
  reg OAM_DATA_wstrb;
  reg [31:0] OAM_ATTR_WR_reg;
  reg OAM_ATTR_WR_wreq;
  wire OAM_ATTR_WR_wack;
  reg OAM_ATTR_WR_wstrb;
  reg [31:0] OAM_ATTR_DATA_reg;
  reg OAM_ATTR_DATA_wreq;
  wire OAM_ATTR_DATA_wack;
  reg OAM_ATTR_DATA_wstrb;
  reg rd_ack_d0;
  reg [31:0] rd_dat_d0;
  reg wr_req_d0;
  reg [11:2] wr_adr_d0;
  reg [31:0] wr_dat_d0;

  // AW, W and B channels
  assign awready = ~axi_awset;
  assign wready = ~axi_wset;
  assign bvalid = axi_wdone;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        wr_req <= 1'b0;
        axi_awset <= 1'b0;
        axi_wset <= 1'b0;
        axi_wdone <= 1'b0;
      end
    else
      begin
        wr_req <= 1'b0;
        if (awvalid == 1'b1 & axi_awset == 1'b0)
          begin
            wr_addr <= awaddr[11:2];
            axi_awset <= 1'b1;
            wr_req <= axi_wset;
          end
        if (wvalid == 1'b1 & axi_wset == 1'b0)
          begin
            wr_data <= wdata;
            axi_wset <= 1'b1;
            wr_req <= axi_awset | awvalid;
          end
        if ((axi_wdone & bready) == 1'b1)
          begin
            axi_wset <= 1'b0;
            axi_awset <= 1'b0;
            axi_wdone <= 1'b0;
          end
        if (wr_ack == 1'b1)
          axi_wdone <= 1'b1;
      end
  end
  assign bresp = 2'b00;

  // AR and R channels
  assign arready = ~axi_arset;
  assign rvalid = axi_rdone;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        rd_req <= 1'b0;
        axi_arset <= 1'b0;
        axi_rdone <= 1'b0;
        rdata <= 32'b0;
      end
    else
      begin
        rd_req <= 1'b0;
        if (arvalid == 1'b1 & axi_arset == 1'b0)
          begin
            rd_addr <= araddr[11:2];
            axi_arset <= 1'b1;
            rd_req <= 1'b1;
          end
        if ((axi_rdone & rready) == 1'b1)
          begin
            axi_arset <= 1'b0;
            axi_rdone <= 1'b0;
          end
        if (rd_ack == 1'b1)
          begin
            axi_rdone <= 1'b1;
            rdata <= rd_data;
          end
      end
  end
  assign rresp = 2'b00;

  // pipelining for wr-in+rd-out
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        rd_ack <= 1'b0;
        rd_data <= 32'b00000000000000000000000000000000;
        wr_req_d0 <= 1'b0;
        wr_adr_d0 <= 10'b0000000000;
        wr_dat_d0 <= 32'b00000000000000000000000000000000;
      end
    else
      begin
        rd_ack <= rd_ack_d0;
        rd_data <= rd_dat_d0;
        wr_req_d0 <= wr_req;
        wr_adr_d0 <= wr_addr;
        wr_dat_d0 <= wr_data;
      end
  end

  // Register ID

  // Register CTRL
  assign CTRL_ENABLE_o = CTRL_ENABLE_reg;
  assign CTRL_MODE_o = CTRL_MODE_reg;
  assign CTRL_BYPASS_o = CTRL_BYPASS_reg;
  assign CTRL_MODE_SEL_o = CTRL_MODE_SEL_reg;
  assign CTRL_wack = CTRL_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        CTRL_ENABLE_reg <= 1'b0;
        CTRL_MODE_reg <= 1'b0;
        CTRL_BYPASS_reg <= 1'b0;
        CTRL_MODE_SEL_reg <= 2'b00;
      end
    else
      if (CTRL_wreq == 1'b1)
        begin
          CTRL_ENABLE_reg <= wr_dat_d0[0];
          CTRL_MODE_reg <= wr_dat_d0[1];
          CTRL_BYPASS_reg <= wr_dat_d0[2];
          CTRL_MODE_SEL_reg <= wr_dat_d0[5:4];
        end
  end

  // Register STATUS

  // Register GEOM_W
  assign GEOM_W_o = GEOM_W_reg;
  assign GEOM_W_wack = GEOM_W_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      GEOM_W_reg <= 32'b00000000000000000000000000000000;
    else
      if (GEOM_W_wreq == 1'b1)
        GEOM_W_reg <= wr_dat_d0;
  end

  // Register GEOM_H
  assign GEOM_H_o = GEOM_H_reg;
  assign GEOM_H_wack = GEOM_H_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      GEOM_H_reg <= 32'b00000000000000000000000000000000;
    else
      if (GEOM_H_wreq == 1'b1)
        GEOM_H_reg <= wr_dat_d0;
  end

  // Register BG_ENABLE
  assign BG_ENABLE_BG0_o = BG_ENABLE_BG0_reg;
  assign BG_ENABLE_BG1_o = BG_ENABLE_BG1_reg;
  assign BG_ENABLE_BG0_TILE16_o = BG_ENABLE_BG0_TILE16_reg;
  assign BG_ENABLE_BG1_TILE16_o = BG_ENABLE_BG1_TILE16_reg;
  assign BG_ENABLE_wack = BG_ENABLE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        BG_ENABLE_BG0_reg <= 1'b0;
        BG_ENABLE_BG1_reg <= 1'b0;
        BG_ENABLE_BG0_TILE16_reg <= 1'b0;
        BG_ENABLE_BG1_TILE16_reg <= 1'b0;
      end
    else
      if (BG_ENABLE_wreq == 1'b1)
        begin
          BG_ENABLE_BG0_reg <= wr_dat_d0[0];
          BG_ENABLE_BG1_reg <= wr_dat_d0[1];
          BG_ENABLE_BG0_TILE16_reg <= wr_dat_d0[4];
          BG_ENABLE_BG1_TILE16_reg <= wr_dat_d0[5];
        end
  end

  // Register SPRITE_CTRL
  assign SPRITE_CTRL_ENABLE_o = SPRITE_CTRL_ENABLE_reg;
  assign SPRITE_CTRL_PAL_BANK_o = SPRITE_CTRL_PAL_BANK_reg;
  assign SPRITE_CTRL_wack = SPRITE_CTRL_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n) begin
      SPRITE_CTRL_ENABLE_reg <= 1'b0;
      SPRITE_CTRL_PAL_BANK_reg <= 1'b0;
    end else if (SPRITE_CTRL_wreq == 1'b1) begin
      SPRITE_CTRL_ENABLE_reg <= wr_dat_d0[0];
      SPRITE_CTRL_PAL_BANK_reg <= wr_dat_d0[1];
    end
  end

  // Register SPR_PAT_BASE
  assign SPR_PAT_BASE_o = SPR_PAT_BASE_reg;
  assign SPR_PAT_BASE_wack = SPR_PAT_BASE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      SPR_PAT_BASE_reg <= 32'b00000000000000000000000000000000;
    else
      if (SPR_PAT_BASE_wreq == 1'b1)
        SPR_PAT_BASE_reg <= wr_dat_d0;
  end

  // Register BG0_MAP_BASE
  assign BG0_MAP_BASE_INDEX_o = BG0_MAP_BASE_INDEX_reg;
  assign BG0_MAP_BASE_wack = BG0_MAP_BASE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_MAP_BASE_INDEX_reg <= 16'b0000000000000000;
    else
      if (BG0_MAP_BASE_wreq == 1'b1)
        BG0_MAP_BASE_INDEX_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_PAT_BASE
  assign BG0_PAT_BASE_OFFSET_o = BG0_PAT_BASE_OFFSET_reg;
  assign BG0_PAT_BASE_wack = BG0_PAT_BASE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_PAT_BASE_OFFSET_reg <= 16'b0000000000000000;
    else
      if (BG0_PAT_BASE_wreq == 1'b1)
        BG0_PAT_BASE_OFFSET_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_SCROLL_X
  assign BG0_SCROLL_X_SCROLL_o = BG0_SCROLL_X_SCROLL_reg;
  assign BG0_SCROLL_X_wack = BG0_SCROLL_X_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_SCROLL_X_SCROLL_reg <= 16'b0000000000000000;
    else
      if (BG0_SCROLL_X_wreq == 1'b1)
        BG0_SCROLL_X_SCROLL_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_SCROLL_Y
  assign BG0_SCROLL_Y_SCROLL_o = BG0_SCROLL_Y_SCROLL_reg;
  assign BG0_SCROLL_Y_wack = BG0_SCROLL_Y_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_SCROLL_Y_SCROLL_reg <= 16'b0000000000000000;
    else
      if (BG0_SCROLL_Y_wreq == 1'b1)
        BG0_SCROLL_Y_SCROLL_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_MAP_W
  assign BG0_MAP_W_VALUE_o = BG0_MAP_W_VALUE_reg;
  assign BG0_MAP_W_wack = BG0_MAP_W_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_MAP_W_VALUE_reg <= 16'b0000000000000000;
    else
      if (BG0_MAP_W_wreq == 1'b1)
        BG0_MAP_W_VALUE_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_MAP_H
  assign BG0_MAP_H_VALUE_o = BG0_MAP_H_VALUE_reg;
  assign BG0_MAP_H_wack = BG0_MAP_H_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_MAP_H_VALUE_reg <= 16'b0000000000000000;
    else
      if (BG0_MAP_H_wreq == 1'b1)
        BG0_MAP_H_VALUE_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_STRIDE
  assign BG0_STRIDE_VALUE_o = BG0_STRIDE_VALUE_reg;
  assign BG0_STRIDE_wack = BG0_STRIDE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG0_STRIDE_VALUE_reg <= 16'b0000000000000000;
    else
      if (BG0_STRIDE_wreq == 1'b1)
        BG0_STRIDE_VALUE_reg <= wr_dat_d0[15:0];
  end

  // Register BG0_ALPHA
  assign BG0_ALPHA_ALPHA_o = BG0_ALPHA_ALPHA_reg;
  assign BG0_ALPHA_PAL_BANK_o = BG0_ALPHA_PAL_BANK_reg;
  assign BG0_ALPHA_wack = BG0_ALPHA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n) begin
      BG0_ALPHA_ALPHA_reg <= 8'b00000000;
      BG0_ALPHA_PAL_BANK_reg <= 2'b00;
    end else if (BG0_ALPHA_wreq == 1'b1) begin
      BG0_ALPHA_ALPHA_reg <= wr_dat_d0[7:0];
      BG0_ALPHA_PAL_BANK_reg <= wr_dat_d0[9:8];
    end
  end

  // Register BG1_MAP_BASE
  assign BG1_MAP_BASE_INDEX_o = BG1_MAP_BASE_INDEX_reg;
  assign BG1_MAP_BASE_wack = BG1_MAP_BASE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_MAP_BASE_INDEX_reg <= 16'b0000000000000000;
    else
      if (BG1_MAP_BASE_wreq == 1'b1)
        BG1_MAP_BASE_INDEX_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_PAT_BASE
  assign BG1_PAT_BASE_OFFSET_o = BG1_PAT_BASE_OFFSET_reg;
  assign BG1_PAT_BASE_wack = BG1_PAT_BASE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_PAT_BASE_OFFSET_reg <= 16'b0000000000000000;
    else
      if (BG1_PAT_BASE_wreq == 1'b1)
        BG1_PAT_BASE_OFFSET_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_SCROLL_X
  assign BG1_SCROLL_X_SCROLL_o = BG1_SCROLL_X_SCROLL_reg;
  assign BG1_SCROLL_X_wack = BG1_SCROLL_X_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_SCROLL_X_SCROLL_reg <= 16'b0000000000000000;
    else
      if (BG1_SCROLL_X_wreq == 1'b1)
        BG1_SCROLL_X_SCROLL_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_SCROLL_Y
  assign BG1_SCROLL_Y_SCROLL_o = BG1_SCROLL_Y_SCROLL_reg;
  assign BG1_SCROLL_Y_wack = BG1_SCROLL_Y_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_SCROLL_Y_SCROLL_reg <= 16'b0000000000000000;
    else
      if (BG1_SCROLL_Y_wreq == 1'b1)
        BG1_SCROLL_Y_SCROLL_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_MAP_W
  assign BG1_MAP_W_VALUE_o = BG1_MAP_W_VALUE_reg;
  assign BG1_MAP_W_wack = BG1_MAP_W_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_MAP_W_VALUE_reg <= 16'b0000000000000000;
    else
      if (BG1_MAP_W_wreq == 1'b1)
        BG1_MAP_W_VALUE_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_MAP_H
  assign BG1_MAP_H_VALUE_o = BG1_MAP_H_VALUE_reg;
  assign BG1_MAP_H_wack = BG1_MAP_H_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_MAP_H_VALUE_reg <= 16'b0000000000000000;
    else
      if (BG1_MAP_H_wreq == 1'b1)
        BG1_MAP_H_VALUE_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_STRIDE
  assign BG1_STRIDE_VALUE_o = BG1_STRIDE_VALUE_reg;
  assign BG1_STRIDE_wack = BG1_STRIDE_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      BG1_STRIDE_VALUE_reg <= 16'b0000000000000000;
    else
      if (BG1_STRIDE_wreq == 1'b1)
        BG1_STRIDE_VALUE_reg <= wr_dat_d0[15:0];
  end

  // Register BG1_ALPHA
  assign BG1_ALPHA_ALPHA_o = BG1_ALPHA_ALPHA_reg;
  assign BG1_ALPHA_PAL_BANK_o = BG1_ALPHA_PAL_BANK_reg;
  assign BG1_ALPHA_wack = BG1_ALPHA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n) begin
      BG1_ALPHA_ALPHA_reg <= 8'b00000000;
      BG1_ALPHA_PAL_BANK_reg <= 2'b00;
    end else if (BG1_ALPHA_wreq == 1'b1) begin
      BG1_ALPHA_ALPHA_reg <= wr_dat_d0[7:0];
      BG1_ALPHA_PAL_BANK_reg <= wr_dat_d0[9:8];
    end
  end

  // Register CLUT_WR
  assign CLUT_WR_o = CLUT_WR_reg;
  assign CLUT_WR_wack = CLUT_WR_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        CLUT_WR_reg <= 32'b00000000000000000000000000000000;
        CLUT_WR_wstrb <= 1'b0;
      end
    else
      begin
        if (CLUT_WR_wreq == 1'b1)
          CLUT_WR_reg <= wr_dat_d0;
        CLUT_WR_wstrb <= CLUT_WR_wreq;
      end
  end
  assign CLUT_WR_wr_o = CLUT_WR_wstrb;

  // Register CLUT_DATA
  assign CLUT_DATA_o = CLUT_DATA_reg;
  assign CLUT_DATA_wack = CLUT_DATA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        CLUT_DATA_reg <= 32'b00000000000000000000000000000000;
        CLUT_DATA_wstrb <= 1'b0;
      end
    else
      begin
        if (CLUT_DATA_wreq == 1'b1)
          CLUT_DATA_reg <= wr_dat_d0;
        CLUT_DATA_wstrb <= CLUT_DATA_wreq;
      end
  end
  assign CLUT_DATA_wr_o = CLUT_DATA_wstrb;

  // Register MAP_WR
  assign MAP_WR_o = MAP_WR_reg;
  assign MAP_WR_wack = MAP_WR_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        MAP_WR_reg <= 32'b00000000000000000000000000000000;
        MAP_WR_wstrb <= 1'b0;
      end
    else
      begin
        if (MAP_WR_wreq == 1'b1)
          MAP_WR_reg <= wr_dat_d0;
        MAP_WR_wstrb <= MAP_WR_wreq;
      end
  end
  assign MAP_WR_wr_o = MAP_WR_wstrb;

  // Register MAP_DATA
  assign MAP_DATA_o = MAP_DATA_reg;
  assign MAP_DATA_wack = MAP_DATA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        MAP_DATA_reg <= 32'b00000000000000000000000000000000;
        MAP_DATA_wstrb <= 1'b0;
      end
    else
      begin
        if (MAP_DATA_wreq == 1'b1)
          MAP_DATA_reg <= wr_dat_d0;
        MAP_DATA_wstrb <= MAP_DATA_wreq;
      end
  end
  assign MAP_DATA_wr_o = MAP_DATA_wstrb;

  // Register PAT_WR
  assign PAT_WR_o = PAT_WR_reg;
  assign PAT_WR_wack = PAT_WR_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        PAT_WR_reg <= 32'b00000000000000000000000000000000;
        PAT_WR_wstrb <= 1'b0;
      end
    else
      begin
        if (PAT_WR_wreq == 1'b1)
          PAT_WR_reg <= wr_dat_d0;
        PAT_WR_wstrb <= PAT_WR_wreq;
      end
  end
  assign PAT_WR_wr_o = PAT_WR_wstrb;

  // Register PAT_DATA
  assign PAT_DATA_o = PAT_DATA_reg;
  assign PAT_DATA_wack = PAT_DATA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        PAT_DATA_reg <= 32'b00000000000000000000000000000000;
        PAT_DATA_wstrb <= 1'b0;
      end
    else
      begin
        if (PAT_DATA_wreq == 1'b1)
          PAT_DATA_reg <= wr_dat_d0;
        PAT_DATA_wstrb <= PAT_DATA_wreq;
      end
  end
  assign PAT_DATA_wr_o = PAT_DATA_wstrb;

  // Register OAM_WR
  assign OAM_WR_o = OAM_WR_reg;
  assign OAM_WR_wack = OAM_WR_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        OAM_WR_reg <= 32'b00000000000000000000000000000000;
        OAM_WR_wstrb <= 1'b0;
      end
    else
      begin
        if (OAM_WR_wreq == 1'b1)
          OAM_WR_reg <= wr_dat_d0;
        OAM_WR_wstrb <= OAM_WR_wreq;
      end
  end
  assign OAM_WR_wr_o = OAM_WR_wstrb;

  // Register OAM_DATA
  assign OAM_DATA_o = OAM_DATA_reg;
  assign OAM_DATA_wack = OAM_DATA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        OAM_DATA_reg <= 32'b00000000000000000000000000000000;
        OAM_DATA_wstrb <= 1'b0;
      end
    else
      begin
        if (OAM_DATA_wreq == 1'b1)
          OAM_DATA_reg <= wr_dat_d0;
        OAM_DATA_wstrb <= OAM_DATA_wreq;
      end
  end
  assign OAM_DATA_wr_o = OAM_DATA_wstrb;

  // Register OAM_ATTR_WR
  assign OAM_ATTR_WR_o = OAM_ATTR_WR_reg;
  assign OAM_ATTR_WR_wack = OAM_ATTR_WR_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        OAM_ATTR_WR_reg <= 32'b00000000000000000000000000000000;
        OAM_ATTR_WR_wstrb <= 1'b0;
      end
    else
      begin
        if (OAM_ATTR_WR_wreq == 1'b1)
          OAM_ATTR_WR_reg <= wr_dat_d0;
        OAM_ATTR_WR_wstrb <= OAM_ATTR_WR_wreq;
      end
  end
  assign OAM_ATTR_WR_wr_o = OAM_ATTR_WR_wstrb;

  // Register OAM_ATTR_DATA
  assign OAM_ATTR_DATA_o = OAM_ATTR_DATA_reg;
  assign OAM_ATTR_DATA_wack = OAM_ATTR_DATA_wreq;
  always @(posedge(aclk))
  begin
    if (!areset_n)
      begin
        OAM_ATTR_DATA_reg <= 32'b00000000000000000000000000000000;
        OAM_ATTR_DATA_wstrb <= 1'b0;
      end
    else
      begin
        if (OAM_ATTR_DATA_wreq == 1'b1)
          OAM_ATTR_DATA_reg <= wr_dat_d0;
        OAM_ATTR_DATA_wstrb <= OAM_ATTR_DATA_wreq;
      end
  end
  assign OAM_ATTR_DATA_wr_o = OAM_ATTR_DATA_wstrb;

  // Process for write requests.
  always @(wr_adr_d0, wr_req_d0, CTRL_wack, GEOM_W_wack, GEOM_H_wack, BG_ENABLE_wack, SPRITE_CTRL_wack, SPR_PAT_BASE_wack, BG0_MAP_BASE_wack, BG0_PAT_BASE_wack, BG0_SCROLL_X_wack, BG0_SCROLL_Y_wack, BG0_MAP_W_wack, BG0_MAP_H_wack, BG0_STRIDE_wack, BG0_ALPHA_wack, BG1_MAP_BASE_wack, BG1_PAT_BASE_wack, BG1_SCROLL_X_wack, BG1_SCROLL_Y_wack, BG1_MAP_W_wack, BG1_MAP_H_wack, BG1_STRIDE_wack, BG1_ALPHA_wack, CLUT_WR_wack, CLUT_DATA_wack, MAP_WR_wack, MAP_DATA_wack, PAT_WR_wack, PAT_DATA_wack, OAM_WR_wack, OAM_DATA_wack, OAM_ATTR_WR_wack, OAM_ATTR_DATA_wack)
  begin
    CTRL_wreq = 1'b0;
    GEOM_W_wreq = 1'b0;
    GEOM_H_wreq = 1'b0;
    BG_ENABLE_wreq = 1'b0;
    SPRITE_CTRL_wreq = 1'b0;
    SPR_PAT_BASE_wreq = 1'b0;
    BG0_MAP_BASE_wreq = 1'b0;
    BG0_PAT_BASE_wreq = 1'b0;
    BG0_SCROLL_X_wreq = 1'b0;
    BG0_SCROLL_Y_wreq = 1'b0;
    BG0_MAP_W_wreq = 1'b0;
    BG0_MAP_H_wreq = 1'b0;
    BG0_STRIDE_wreq = 1'b0;
    BG0_ALPHA_wreq = 1'b0;
    BG1_MAP_BASE_wreq = 1'b0;
    BG1_PAT_BASE_wreq = 1'b0;
    BG1_SCROLL_X_wreq = 1'b0;
    BG1_SCROLL_Y_wreq = 1'b0;
    BG1_MAP_W_wreq = 1'b0;
    BG1_MAP_H_wreq = 1'b0;
    BG1_STRIDE_wreq = 1'b0;
    BG1_ALPHA_wreq = 1'b0;
    CLUT_WR_wreq = 1'b0;
    CLUT_DATA_wreq = 1'b0;
    MAP_WR_wreq = 1'b0;
    MAP_DATA_wreq = 1'b0;
    PAT_WR_wreq = 1'b0;
    PAT_DATA_wreq = 1'b0;
    OAM_WR_wreq = 1'b0;
    OAM_DATA_wreq = 1'b0;
    OAM_ATTR_WR_wreq = 1'b0;
    OAM_ATTR_DATA_wreq = 1'b0;
    case (wr_adr_d0[11:2])
    10'b0000000000:
      // Reg ID
      wr_ack = wr_req_d0;
    10'b0000000001:
      begin
        // Reg CTRL
        CTRL_wreq = wr_req_d0;
        wr_ack = CTRL_wack;
      end
    10'b0000000010:
      // Reg STATUS
      wr_ack = wr_req_d0;
    10'b0000000011:
      begin
        // Reg GEOM_W
        GEOM_W_wreq = wr_req_d0;
        wr_ack = GEOM_W_wack;
      end
    10'b0000000100:
      begin
        // Reg GEOM_H
        GEOM_H_wreq = wr_req_d0;
        wr_ack = GEOM_H_wack;
      end
    10'b0000000101:
      begin
        // Reg BG_ENABLE
        BG_ENABLE_wreq = wr_req_d0;
        wr_ack = BG_ENABLE_wack;
      end
    10'b0000000110:
      begin
        // Reg SPRITE_CTRL
        SPRITE_CTRL_wreq = wr_req_d0;
        wr_ack = SPRITE_CTRL_wack;
      end
    10'b0000000111:
      begin
        // Reg SPR_PAT_BASE
        SPR_PAT_BASE_wreq = wr_req_d0;
        wr_ack = SPR_PAT_BASE_wack;
      end
    10'b0000001000:
      begin
        // Reg BG0_MAP_BASE
        BG0_MAP_BASE_wreq = wr_req_d0;
        wr_ack = BG0_MAP_BASE_wack;
      end
    10'b0000001001:
      begin
        // Reg BG0_PAT_BASE
        BG0_PAT_BASE_wreq = wr_req_d0;
        wr_ack = BG0_PAT_BASE_wack;
      end
    10'b0000001010:
      begin
        // Reg BG0_SCROLL_X
        BG0_SCROLL_X_wreq = wr_req_d0;
        wr_ack = BG0_SCROLL_X_wack;
      end
    10'b0000001011:
      begin
        // Reg BG0_SCROLL_Y
        BG0_SCROLL_Y_wreq = wr_req_d0;
        wr_ack = BG0_SCROLL_Y_wack;
      end
    10'b0000001100:
      begin
        // Reg BG0_MAP_W
        BG0_MAP_W_wreq = wr_req_d0;
        wr_ack = BG0_MAP_W_wack;
      end
    10'b0000001101:
      begin
        // Reg BG0_MAP_H
        BG0_MAP_H_wreq = wr_req_d0;
        wr_ack = BG0_MAP_H_wack;
      end
    10'b0000001110:
      begin
        // Reg BG0_STRIDE
        BG0_STRIDE_wreq = wr_req_d0;
        wr_ack = BG0_STRIDE_wack;
      end
    10'b0000001111:
      begin
        // Reg BG0_ALPHA
        BG0_ALPHA_wreq = wr_req_d0;
        wr_ack = BG0_ALPHA_wack;
      end
    10'b0000010000:
      begin
        // Reg BG1_MAP_BASE
        BG1_MAP_BASE_wreq = wr_req_d0;
        wr_ack = BG1_MAP_BASE_wack;
      end
    10'b0000010001:
      begin
        // Reg BG1_PAT_BASE
        BG1_PAT_BASE_wreq = wr_req_d0;
        wr_ack = BG1_PAT_BASE_wack;
      end
    10'b0000010010:
      begin
        // Reg BG1_SCROLL_X
        BG1_SCROLL_X_wreq = wr_req_d0;
        wr_ack = BG1_SCROLL_X_wack;
      end
    10'b0000010011:
      begin
        // Reg BG1_SCROLL_Y
        BG1_SCROLL_Y_wreq = wr_req_d0;
        wr_ack = BG1_SCROLL_Y_wack;
      end
    10'b0000010100:
      begin
        // Reg BG1_MAP_W
        BG1_MAP_W_wreq = wr_req_d0;
        wr_ack = BG1_MAP_W_wack;
      end
    10'b0000010101:
      begin
        // Reg BG1_MAP_H
        BG1_MAP_H_wreq = wr_req_d0;
        wr_ack = BG1_MAP_H_wack;
      end
    10'b0000010110:
      begin
        // Reg BG1_STRIDE
        BG1_STRIDE_wreq = wr_req_d0;
        wr_ack = BG1_STRIDE_wack;
      end
    10'b0000010111:
      begin
        // Reg BG1_ALPHA
        BG1_ALPHA_wreq = wr_req_d0;
        wr_ack = BG1_ALPHA_wack;
      end
    10'b0001000000:
      begin
        // Reg CLUT_WR
        CLUT_WR_wreq = wr_req_d0;
        wr_ack = CLUT_WR_wack;
      end
    10'b0001000001:
      begin
        // Reg CLUT_DATA
        CLUT_DATA_wreq = wr_req_d0;
        wr_ack = CLUT_DATA_wack;
      end
    10'b0010000000:
      begin
        // Reg MAP_WR
        MAP_WR_wreq = wr_req_d0;
        wr_ack = MAP_WR_wack;
      end
    10'b0010000001:
      begin
        // Reg MAP_DATA
        MAP_DATA_wreq = wr_req_d0;
        wr_ack = MAP_DATA_wack;
      end
    10'b0011000000:
      begin
        // Reg PAT_WR
        PAT_WR_wreq = wr_req_d0;
        wr_ack = PAT_WR_wack;
      end
    10'b0011000001:
      begin
        // Reg PAT_DATA
        PAT_DATA_wreq = wr_req_d0;
        wr_ack = PAT_DATA_wack;
      end
    10'b0100000000:
      begin
        // Reg OAM_WR
        OAM_WR_wreq = wr_req_d0;
        wr_ack = OAM_WR_wack;
      end
    10'b0100000001:
      begin
        // Reg OAM_DATA
        OAM_DATA_wreq = wr_req_d0;
        wr_ack = OAM_DATA_wack;
      end
    10'b0100000010:
      begin
        // Reg OAM_ATTR_WR
        OAM_ATTR_WR_wreq = wr_req_d0;
        wr_ack = OAM_ATTR_WR_wack;
      end
    10'b0100000011:
      begin
        // Reg OAM_ATTR_DATA
        OAM_ATTR_DATA_wreq = wr_req_d0;
        wr_ack = OAM_ATTR_DATA_wack;
      end
    default:
      wr_ack = wr_req_d0;
    endcase
  end

  // Process for read requests.
  always @(rd_addr, rd_req, CTRL_ENABLE_reg, CTRL_MODE_reg, CTRL_BYPASS_reg, CTRL_MODE_SEL_reg, STATUS_i, GEOM_W_reg, GEOM_H_reg, BG_ENABLE_BG0_reg, BG_ENABLE_BG1_reg, BG_ENABLE_BG0_TILE16_reg, BG_ENABLE_BG1_TILE16_reg, SPRITE_CTRL_ENABLE_reg, SPRITE_CTRL_PAL_BANK_reg, SPR_PAT_BASE_reg, BG0_MAP_BASE_INDEX_reg, BG0_PAT_BASE_OFFSET_reg, BG0_SCROLL_X_SCROLL_reg, BG0_SCROLL_Y_SCROLL_reg, BG0_MAP_W_VALUE_reg, BG0_MAP_H_VALUE_reg, BG0_STRIDE_VALUE_reg, BG0_ALPHA_ALPHA_reg, BG0_ALPHA_PAL_BANK_reg, BG1_MAP_BASE_INDEX_reg, BG1_PAT_BASE_OFFSET_reg, BG1_SCROLL_X_SCROLL_reg, BG1_SCROLL_Y_SCROLL_reg, BG1_MAP_W_VALUE_reg, BG1_MAP_H_VALUE_reg, BG1_STRIDE_VALUE_reg, BG1_ALPHA_ALPHA_reg, BG1_ALPHA_PAL_BANK_reg)
  begin
    // By default ack read requests
    rd_dat_d0 = {32{1'bx}};
    case (rd_addr[11:2])
    10'b0000000000:
      begin
        // Reg ID
        rd_ack_d0 = rd_req;
        rd_dat_d0 = 32'b01010100010010010100110001000101;
      end
    10'b0000000001:
      begin
        // Reg CTRL
        rd_ack_d0 = rd_req;
        rd_dat_d0[0] = CTRL_ENABLE_reg;
        rd_dat_d0[1] = CTRL_MODE_reg;
        rd_dat_d0[2] = CTRL_BYPASS_reg;
        rd_dat_d0[3] = 1'b0;
        rd_dat_d0[5:4] = CTRL_MODE_SEL_reg;
        rd_dat_d0[31:6] = 26'b0;
      end
    10'b0000000010:
      begin
        // Reg STATUS
        rd_ack_d0 = rd_req;
        rd_dat_d0 = STATUS_i;
      end
    10'b0000000011:
      begin
        // Reg GEOM_W
        rd_ack_d0 = rd_req;
        rd_dat_d0 = GEOM_W_reg;
      end
    10'b0000000100:
      begin
        // Reg GEOM_H
        rd_ack_d0 = rd_req;
        rd_dat_d0 = GEOM_H_reg;
      end
    10'b0000000101:
      begin
        // Reg BG_ENABLE
        rd_ack_d0 = rd_req;
        rd_dat_d0[0] = BG_ENABLE_BG0_reg;
        rd_dat_d0[1] = BG_ENABLE_BG1_reg;
        rd_dat_d0[3:2] = 2'b0;
        rd_dat_d0[4] = BG_ENABLE_BG0_TILE16_reg;
        rd_dat_d0[5] = BG_ENABLE_BG1_TILE16_reg;
        rd_dat_d0[31:6] = 26'b0;
      end
    10'b0000000110:
      begin
        // Reg SPRITE_CTRL
        rd_ack_d0 = rd_req;
        rd_dat_d0[0] = SPRITE_CTRL_ENABLE_reg;
        rd_dat_d0[1] = SPRITE_CTRL_PAL_BANK_reg;
        rd_dat_d0[31:2] = 30'b0;
      end
    10'b0000000111:
      begin
        // Reg SPR_PAT_BASE
        rd_ack_d0 = rd_req;
        rd_dat_d0 = SPR_PAT_BASE_reg;
      end
    10'b0000001000:
      begin
        // Reg BG0_MAP_BASE
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_MAP_BASE_INDEX_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001001:
      begin
        // Reg BG0_PAT_BASE
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_PAT_BASE_OFFSET_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001010:
      begin
        // Reg BG0_SCROLL_X
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_SCROLL_X_SCROLL_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001011:
      begin
        // Reg BG0_SCROLL_Y
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_SCROLL_Y_SCROLL_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001100:
      begin
        // Reg BG0_MAP_W
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_MAP_W_VALUE_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001101:
      begin
        // Reg BG0_MAP_H
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_MAP_H_VALUE_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001110:
      begin
        // Reg BG0_STRIDE
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG0_STRIDE_VALUE_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000001111:
      begin
        // Reg BG0_ALPHA
        rd_ack_d0 = rd_req;
        rd_dat_d0[7:0] = BG0_ALPHA_ALPHA_reg;
        rd_dat_d0[9:8] = BG0_ALPHA_PAL_BANK_reg;
        rd_dat_d0[31:10] = 22'b0;
      end
    10'b0000010000:
      begin
        // Reg BG1_MAP_BASE
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_MAP_BASE_INDEX_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010001:
      begin
        // Reg BG1_PAT_BASE
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_PAT_BASE_OFFSET_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010010:
      begin
        // Reg BG1_SCROLL_X
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_SCROLL_X_SCROLL_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010011:
      begin
        // Reg BG1_SCROLL_Y
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_SCROLL_Y_SCROLL_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010100:
      begin
        // Reg BG1_MAP_W
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_MAP_W_VALUE_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010101:
      begin
        // Reg BG1_MAP_H
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_MAP_H_VALUE_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010110:
      begin
        // Reg BG1_STRIDE
        rd_ack_d0 = rd_req;
        rd_dat_d0[15:0] = BG1_STRIDE_VALUE_reg;
        rd_dat_d0[31:16] = 16'b0;
      end
    10'b0000010111:
      begin
        // Reg BG1_ALPHA
        rd_ack_d0 = rd_req;
        rd_dat_d0[7:0] = BG1_ALPHA_ALPHA_reg;
        rd_dat_d0[9:8] = BG1_ALPHA_PAL_BANK_reg;
        rd_dat_d0[31:10] = 22'b0;
      end
    10'b0001000000:
      // Reg CLUT_WR
      rd_ack_d0 = rd_req;
    10'b0001000001:
      // Reg CLUT_DATA
      rd_ack_d0 = rd_req;
    10'b0010000000:
      // Reg MAP_WR
      rd_ack_d0 = rd_req;
    10'b0010000001:
      // Reg MAP_DATA
      rd_ack_d0 = rd_req;
    10'b0011000000:
      // Reg PAT_WR
      rd_ack_d0 = rd_req;
    10'b0011000001:
      // Reg PAT_DATA
      rd_ack_d0 = rd_req;
    10'b0100000000:
      // Reg OAM_WR
      rd_ack_d0 = rd_req;
    10'b0100000001:
      // Reg OAM_DATA
      rd_ack_d0 = rd_req;
    10'b0100000010:
      // Reg OAM_ATTR_WR
      rd_ack_d0 = rd_req;
    10'b0100000011:
      // Reg OAM_ATTR_DATA
      rd_ack_d0 = rd_req;
    default:
      rd_ack_d0 = rd_req;
    endcase
  end
endmodule
