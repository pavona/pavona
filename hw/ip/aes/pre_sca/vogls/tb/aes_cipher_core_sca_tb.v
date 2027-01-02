// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

// Single-shot testbench around the AES cipher core for SCA analysis with Vogls.

`timescale 1ns/1ps

module aes_cipher_core_sca_tb;

  // Sparse encodings from aes_pkg. These are sparse on purpose, so they cannot
  // be written as 1'b1/1'b0.
  localparam [2:0] SP2V_HIGH = 3'b011;
  localparam [2:0] SP2V_LOW  = 3'b100;
  localparam [1:0] CIPH_FWD  = 2'b01;

  localparam [2:0] AES_128   = 3'b001;

  // The Bivium primitive is seeded 32 bits at a time and its state is 177 bits
  // wide, so a full reseed consumes ceil(177/32) = 6 words.
  localparam integer NumSeedWords = 6;

  localparam integer TimeoutCycles = 10000;

  localparam [2:0] IDLE    = 3'd0;
  localparam [2:0] RESEED  = 3'd1;
  localparam [2:0] ENCRYPT = 3'd2;
  localparam [2:0] DONE    = 3'd3;

  // Inputs, written by sim.py.
  reg  [127:0] PlainTextShare0;
  reg  [127:0] PlainTextShare1;
  reg  [255:0] KeyShare0;
  reg  [255:0] KeyShare1;
  reg  [191:0] entropy_seed = 192'h0; // Reseeds the masking PRNG, 6 words of 32 bit
  reg  [127:0] prd_clearing = 128'h0; // Register clearing randomness, 64 bit per share

  // Output, read by sim.py.
  reg  [127:0] CipherText = 128'h0;

  reg          clk = 1'b0;
  reg          rst_n = 1'b0;
  reg          start = 1'b0;
  reg          done = 1'b0;
  wire         alert;

  reg    [2:0] state_q;
  integer      ct_i, ct_j;

  // Cipher core handshake.
  reg    [2:0] in_valid, crypt;
  reg          prng_reseed;
  wire   [2:0] in_ready, out_valid;

  // Entropy feeding. One word is handed over per request, cycling through the
  // seed register so that a longer reseed cannot stall.
  reg    [2:0] seed_idx_q;
  wire         entropy_req;
  wire  [31:0] entropy_word;

  assign entropy_word = entropy_seed[32 * seed_idx_q+:32];

  // Transposition between AES byte order and the column-major byte matrix used
  // inside the cipher core: out[4*i+j] = in[4*j+i]. The operation is its own
  // inverse, so the same code serves the input and the output side.
  wire [255:0] state_init;
  wire [511:0] key_init;
  wire [255:0] state_done;

  reg  [127:0] state_init_share0, state_init_share1;
  integer      s0_i, s0_j, s1_i, s1_j;

  always @(*) begin
    for (s0_i = 0; s0_i < 4; s0_i = s0_i + 1) begin
      for (s0_j = 0; s0_j < 4; s0_j = s0_j + 1) begin
        state_init_share0[8 * (4 * s0_i + s0_j)+:8] =
            PlainTextShare0[8 * (4 * s0_j + s0_i)+:8];
      end
    end
  end

  always @(*) begin
    for (s1_i = 0; s1_i < 4; s1_i = s1_i + 1) begin
      for (s1_j = 0; s1_j < 4; s1_j = s1_j + 1) begin
        state_init_share1[8 * (4 * s1_i + s1_j)+:8] =
            PlainTextShare1[8 * (4 * s1_j + s1_i)+:8];
      end
    end
  end

  assign state_init[255:128] = state_init_share0;
  assign state_init[127:0]   = state_init_share1;
  assign key_init[511:256]   = KeyShare0;
  assign key_init[255:0]     = KeyShare1;

  // The clearing PRNG provides 64 bits per share, which the consumers expect
  // replicated across the full width. Same as hw/ip/aes/pre_dv.
  wire [255:0] prd_clearing_state;
  wire [511:0] prd_clearing_key;

  assign prd_clearing_state[255:128] = {2{prd_clearing[127:64]}};
  assign prd_clearing_state[127:0]   = {2{prd_clearing[63:0]}};
  assign prd_clearing_key[511:256]   = {4{prd_clearing[127:64]}};
  assign prd_clearing_key[255:0]     = {4{prd_clearing[63:0]}};

  aes_cipher_core u_aes_cipher_core (
    .clk_i                ( clk                ),
    .rst_ni               ( rst_n              ),

    .in_valid_i           ( in_valid           ),
    .in_ready_o           ( in_ready           ),
    .out_valid_o          ( out_valid          ),
    .out_ready_i          ( SP2V_HIGH          ), // We're always ready.

    .cfg_valid_i          ( 1'b1               ), // Gates assertions only.
    .op_i                 ( CIPH_FWD           ),
    .key_len_i            ( AES_128            ),
    .crypt_i              ( crypt              ),
    .crypt_o              (                    ), // Unused.
    .dec_key_gen_i        ( SP2V_LOW           ),
    .dec_key_gen_o        (                    ), // Unused.
    .prng_reseed_i        ( prng_reseed        ),
    .prng_reseed_o        (                    ), // Unused.
    .key_clear_i          ( 1'b0               ),
    .key_clear_o          (                    ), // Unused.
    .data_out_clear_i     ( 1'b0               ),
    .data_out_clear_o     (                    ), // Unused.
    .alert_fatal_i        ( 1'b0               ),
    .alert_o              ( alert              ),

    .prd_clearing_state_i ( prd_clearing_state ),
    .prd_clearing_key_i   ( prd_clearing_key   ),

    .force_masks_i        ( 1'b0               ),
    .data_in_mask_o       (                    ), // We supply our own mask.
    .entropy_req_o        ( entropy_req        ),
    .entropy_ack_i        ( entropy_req        ), // Entropy is always available.
    .entropy_i            ( entropy_word       ),

    .state_init_i         ( state_init         ),
    .key_init_i           ( key_init           ),
    .state_o              ( state_done         )
  );

  // Handshake FSM. The reseed and the encryption are two separate transactions,
  // so that the PRNG is in a known state before the plaintext is applied.
  always @(*) begin
    in_valid    = SP2V_LOW;
    crypt       = SP2V_LOW;
    prng_reseed = 1'b0;

    case (state_q)
      RESEED: begin
        in_valid    = SP2V_HIGH;
        prng_reseed = 1'b1;
      end

      ENCRYPT: begin
        in_valid = SP2V_HIGH;
        crypt    = SP2V_HIGH;
      end

      default: ;
    endcase
  end

  always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
      state_q    <= IDLE;
      CipherText <= 128'h0;
      done       <= 1'b0;
      seed_idx_q <= 3'd0;
    end else begin
      done <= 1'b0;

      if (entropy_req) begin
        seed_idx_q <= (seed_idx_q == NumSeedWords - 1) ? 3'd0 : seed_idx_q + 3'd1;
      end

      case (state_q)
        IDLE: begin
          if (start && (in_ready == SP2V_HIGH)) begin
            seed_idx_q <= 3'd0;
            state_q    <= RESEED;
          end
        end

        RESEED: begin
          if (out_valid == SP2V_HIGH) begin
            state_q <= ENCRYPT;
          end
        end

        ENCRYPT: begin
          if (out_valid == SP2V_HIGH) begin
            for (ct_i = 0; ct_i < 4; ct_i = ct_i + 1) begin
              for (ct_j = 0; ct_j < 4; ct_j = ct_j + 1) begin
                CipherText[8 * (4 * ct_i + ct_j)+:8] <=
                    state_done[128 + 8 * (4 * ct_j + ct_i)+:8] ^
                    state_done[      8 * (4 * ct_j + ct_i)+:8];
              end
            end
            done    <= 1'b1;
            state_q <= DONE;
          end
        end

        DONE: begin
          state_q <= IDLE;
        end

        default: state_q <= IDLE;
      endcase
    end
  end

  always #5 clk = ~clk;

  initial begin
    repeat (10) @(posedge clk);
    rst_n = 1'b1;
    repeat (2) @(posedge clk);

    @(negedge clk);
    start = 1'b1;
    @(negedge clk);
    start = 1'b0;

    repeat (TimeoutCycles) begin
      if (rst_n && alert) $display("ERROR: fatal alert condition detected");
      if (done) $finish;
      @(posedge clk);
    end

    $display("ERROR: timed out after %0d cycles", TimeoutCycles);
    $finish;
  end

endmodule
