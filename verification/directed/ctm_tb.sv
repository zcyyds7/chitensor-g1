// SPDX-License-Identifier: Apache-2.0
module ctm_tb;
    logic clk = 0, rst_n = 0, cmd_valid = 0;
    logic [63:0] cmd_word;
    wire cmd_ready, rd_valid, wr_valid, rsp_valid;
    wire [1:0] rsp_status;
    wire [14:0] rd_x, rd_y, wr_line;
    wire [511:0] wr_data;
    logic [511:0] spm [0:32767];
    wire [511:0] rd_a = spm[rd_x];
    wire [511:0] rd_b = spm[rd_y];
    logic [15:0] random_bits = 16'hac35;
    wire rd_ready = random_bits[0];
    wire wr_ready = random_bits[1];
    wire rsp_ready = random_bits[2];
    ctm_g0 dut (.*);

    integer fd, code, nreads, nwrites, reads, writes, cases = 0;
    integer cycles = 0, stalls = 0;
    logic [511:0] expected_data;
    logic [526:0] held_write;
    logic holding = 0;
    always #5 clk = !clk;
    always @(posedge clk) begin
        cycles <= cycles + 1;
        if (cycles > 50000) $fatal(1, "Timeout");
        random_bits <= {random_bits[14:0], random_bits[15] ^ random_bits[13] ^
                                          random_bits[12] ^ random_bits[10]};
    end

    initial begin
        $readmemh("spm.hex", spm);
        fd = $fopen("vectors.txt", "r");
        if (fd == 0) $fatal(1, "Missing vectors");
        repeat (3) @(negedge clk);
        rst_n = 1;
        @(negedge clk);
        while ($fscanf(fd, "%h %d %d %d", cmd_word, code, nreads, nwrites) == 4) begin
            if (cmd_ready !== 1) $fatal(1, "Command port busy");
            cmd_valid = 1;
            @(negedge clk);
            cmd_valid = 0;
            reads = 0;
            writes = 0;
            cases = cases + 1;
            if (code == 4) begin
                repeat (100) @(negedge clk);
                if (cmd_ready || rsp_valid) $fatal(1, "Expected in-flight operation");
                rst_n = 0;
                @(negedge clk);
                rst_n = 1;
                @(negedge clk);
                if (rd_valid || wr_valid || rsp_valid) $fatal(1, "Stale response after reset");
            end else begin
                while (rsp_valid !== 1) begin
                    if (holding && (!wr_valid || {wr_line, wr_data} !== held_write))
                        $fatal(1, "Write changed under backpressure");
                    holding = wr_valid && !wr_ready;
                    held_write = {wr_line, wr_data};
                    if (holding) stalls = stalls + 1;
                    if (rd_valid) begin
                        if (reads >= nreads || rd_x !== cmd_word[30:16] + reads ||
                            rd_y !== cmd_word[46:32] + reads) $fatal(1, "Incorrect read");
                        if (rd_ready) reads = reads + 1;
                    end
                    if (wr_valid && wr_ready) begin
                        if (writes >= nwrites || $fscanf(fd, "%h", expected_data) != 1)
                            $fatal(1, "Unexpected write");
                        if (wr_data !== expected_data || wr_line !== cmd_word[30:16] + writes)
                            $fatal(1, "Case %0d write %0d mismatch", cases, writes);
                        spm[wr_line] = wr_data;
                        writes = writes + 1;
                    end
                    @(negedge clk);
                end
                if (reads != nreads || writes != nwrites || holding)
                    $fatal(1, "Incorrect transaction count");
                while (!rsp_ready) begin
                    if (rsp_valid !== 1 || rsp_status !== code || rd_valid || wr_valid)
                        $fatal(1, "Response changed under backpressure");
                    @(negedge clk);
                end
                if (rsp_status !== code || rsp_valid !== 1 || rd_valid || wr_valid)
                    $fatal(1, "Case %0d status mismatch", cases);
                @(negedge clk);
            end
        end
        if (!$feof(fd) || stalls == 0 || cases == 0) $fatal(1, "Incomplete replay");
        $display("RTL PASS: %0d cases, %0d write stalls, %0d cycles", cases, stalls, cycles);
        $finish;
    end
endmodule
