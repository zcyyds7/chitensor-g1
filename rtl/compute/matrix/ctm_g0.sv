// SPDX-License-Identifier: Apache-2.0
// G0, one outstanding CT-M instruction. One row of 64 signed MACs per compute cycle.
// The scratchpad adapter completes a pair of line reads together at rd_valid && rd_ready.
module ctm_g0 (
    input  logic         clk,
    input  logic         rst_n,
    input  logic         cmd_valid,
    output logic         cmd_ready,
    input  logic [63:0]  cmd_word,

    output logic         rd_valid,
    input  logic         rd_ready,
    output logic [14:0]  rd_x,
    output logic [14:0]  rd_y,
    input  logic [511:0] rd_a,
    input  logic [511:0] rd_b,

    output logic         wr_valid,
    input  logic         wr_ready,
    output logic [14:0]  wr_line,
    output logic [511:0] wr_data,

    output logic         rsp_valid,
    input  logic         rsp_ready,
    output logic [1:0]   rsp_status
);
    localparam logic [7:0] MMA_INIT = 8'h40, MMA_ADD = 8'h41, STORE = 8'h42;
    localparam logic [1:0] OK = 0, ILLEGAL = 1, BOUNDS = 2, UNINITIALIZED = 3;
    typedef enum logic [2:0] {IDLE, FETCH, COMPUTE, DRAIN, RESPONSE} phase_t;
    phase_t phase;
    logic initialized, clear_tile;
    logic [14:0] base_x, base_y;
    logic [3:0] k;
    logic [5:0] row;
    logic [1:0] quarter;
    logic [511:0] a, b;
    logic [2047:0] tile [0:63];
    wire [7:0] op = cmd_word[7:0];
    wire [14:0] x = cmd_word[30:16];
    wire [14:0] y = cmd_word[46:32];
    wire [2047:0] current_row = tile[row];
    wire [2047:0] next_row;
    wire signed [7:0] a_elem = a[row * 8 +: 8];

    for (genvar j = 0; j < 64; j++) begin : lanes
        wire signed [7:0] b_elem = b[j * 8 +: 8];
        wire signed [15:0] product = a_elem * b_elem;
        wire [31:0] prev = clear_tile && k == 0 ? 32'd0 : current_row[j * 32 +: 32];
        assign next_row[j * 32 +: 32] = prev + {{16{product[15]}}, product};
    end

    assign cmd_ready = rst_n && phase == IDLE;
    assign rd_valid = rst_n && phase == FETCH;
    assign rd_x = base_x + {11'd0, k};
    assign rd_y = base_y + {11'd0, k};
    assign wr_valid = rst_n && phase == DRAIN;
    assign wr_line = base_x + {7'd0, row, quarter};
    assign wr_data = wr_valid ? current_row[quarter * 512 +: 512] : '0;
    assign rsp_valid = rst_n && phase == RESPONSE;

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            phase <= IDLE;
            initialized <= 0;
            rsp_status <= OK;
        end else begin
            case (phase)
                IDLE: if (cmd_valid) begin
                    base_x <= x;
                    base_y <= y;
                    clear_tile <= op == MMA_INIT;
                    k <= 0;
                    row <= 0;
                    quarter <= 0;
                    phase <= RESPONSE;
                    if (|cmd_word[63:47] || cmd_word[31] || |cmd_word[15:8] ||
                        (op != MMA_INIT && op != MMA_ADD && op != STORE) ||
                        (op == STORE && y != 0)) begin
                        rsp_status <= ILLEGAL;
                    end else if (op == STORE ? x > 32512 : (x > 32752 || y > 32752)) begin
                        rsp_status <= BOUNDS;
                    end else if (op != MMA_INIT && !initialized) begin
                        rsp_status <= UNINITIALIZED;
                    end else begin
                        rsp_status <= OK;
                        if (op == STORE)
                            phase <= DRAIN;
                        else
                            phase <= FETCH;
                    end
                end
                FETCH: if (rd_ready) begin
                    a <= rd_a;
                    b <= rd_b;
                    phase <= COMPUTE;
                end
                COMPUTE: begin
                    tile[row] <= next_row;
                    row <= row + 1'b1;
                    if (row == 63) begin
                        k <= k + 1'b1;
                        if (k == 15) begin
                            initialized <= 1;
                            phase <= RESPONSE;
                        end else begin
                            phase <= FETCH;
                        end
                    end
                end
                DRAIN: if (wr_ready) begin
                    quarter <= quarter + 1'b1;
                    if (quarter == 3) begin
                        row <= row + 1'b1;
                        if (row == 63)
                            phase <= RESPONSE;
                    end
                end
                RESPONSE: if (rsp_ready)
                    phase <= IDLE;
                default: begin
                    initialized <= 0;
                    phase <= IDLE;
                end
            endcase
        end
    end
endmodule
