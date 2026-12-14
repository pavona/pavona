// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

// Exercise the interrupt registers from reset without enabling block-specific source traffic.
// The standalone test completes one workload; it does not add random-reset stimulus.
class cip_rst_safe_intr_test_seq_parameters extends dv_test_seq_parameters;
  `uvm_object_utils(cip_rst_safe_intr_test_seq_parameters)

  constraint reset_enable_c {
    reset_testing == DISABLE;
  }

  constraint reset_loops_c {
    num_reset_loops == 1;
  }

  constraint num_trans_c {
    num_trans == 1;
  }

  function new(string name = "");
    super.new(name);
    do_dut_init = 1'b0;
  endfunction : new
endclass : cip_rst_safe_intr_test_seq_parameters

// All write-data choices belong to the parameter object. The settling interval is measured
// in primary-clock cycles and applies to level checks, not to interrupt latency verification.
class cip_rst_safe_intr_config_parameters extends dv_config_parameters;
  rand bit [BUS_DW-1:0] data;
  uint pin_settle_clks = 2;

  `uvm_object_utils(cip_rst_safe_intr_config_parameters)
  `uvm_object_new
endclass : cip_rst_safe_intr_config_parameters

// Verify software interrupt injection, enable masking, register access, and the resulting pins.
// Random register order and values preserve the standard interrupt-test workload. When no block
// register checker is enabled, this sequence predicts successful writes and checks readback, as
// the common CSR tests do. RAL defines access policies and predicts INTR_STATE from INTR_TEST.
// The sequence does not generate or predict block-specific sources. Read-only status fields
// retain the standard test's read exemption; their observed state is used to check pin masking.
//
// Pin checks use a dedicated monitor subscription, never a virtual interface or scoreboard FIFO.
// At each settled checkpoint, use the latest observed level. Do not wait for a matching level:
// a missing pin transition must fail the check, not postpone it. Intermediate transitions are
// not checked by this test, just as direct pin sampling checked only the checkpoint level.
// All register accesses, delays, and cleanup stay in the reset-owned main_thread() hierarchy.
class cip_rst_safe_intr_test_vseq #(
  type RAL_T               = dv_base_reg_block,
  type CFG_T               = cip_base_env_cfg,
  type COV_T               = cip_base_env_cov,
  type VIRTUAL_SEQUENCER_T = cip_base_virtual_sequencer
) extends cip_rand_rst_safe_base_vseq #(
    .RAL_T(RAL_T),
    .CFG_T(CFG_T),
    .COV_T(COV_T),
    .VIRTUAL_SEQUENCER_T(VIRTUAL_SEQUENCER_T),
    .TEST_PARAMS_T(cip_rst_safe_intr_test_seq_parameters),
    .CONFIG_PARAMS_T(cip_rst_safe_intr_config_parameters)
  );
  `uvm_object_param_utils(cip_rst_safe_intr_test_vseq #(RAL_T, CFG_T, COV_T, VIRTUAL_SEQUENCER_T))

  `uvm_object_new

  extern virtual task body();
  extern virtual task main_thread();
  extern virtual task post_start();
  extern protected task write_intr_csr(dv_base_reg csr, uvm_reg_data_t data);
  extern protected task settle_pins();
  extern protected task check_pins(interrupt_t expected, interrupt_t mask,
                                  ref cip_intr_item observed);
endclass : cip_rst_safe_intr_test_vseq

task cip_rst_safe_intr_test_vseq::body();
  if (test_params == null) begin
    test_params = cip_rst_safe_intr_test_seq_parameters::type_id::create("test_params");
  end
  if (config_params == null) begin
    config_params = cip_rst_safe_intr_config_parameters::type_id::create("config_params");
  end
  super.body();
endtask : body

task cip_rst_safe_intr_test_vseq::main_thread();
  dv_base_reg intr_csrs[$];
  dv_base_reg intr_test_csrs[$];
  cip_intr_item observed;
  interrupt_t pin_mask;
  interrupt_t clearable_mask;
  uint iterations;
  uint pin_checks = 0;

  disable_coverage_sample_for_csr_test();
  foreach (all_csrs[i]) begin
    string csr_name = all_csrs[i].get_name();
    if (!uvm_re_match("intr_test*", csr_name) ||
        !uvm_re_match("intr_enable*", csr_name) ||
        !uvm_re_match("intr_state*", csr_name)) begin
      intr_csrs.push_back(all_csrs[i]);
    end
    if (!uvm_re_match("intr_test*", csr_name)) intr_test_csrs.push_back(all_csrs[i]);
  end
  `DV_CHECK_GT_FATAL(intr_test_csrs.size(), 0, "No INTR_TEST register is present")
  `DV_CHECK_GT_FATAL(intr_state_csrs.size(), 0, "No INTR_STATE register is present")
  `DV_CHECK_GT_FATAL(cfg.num_interrupts, 0)
  `DV_CHECK_LE_FATAL(cfg.num_interrupts, NUM_MAX_INTERRUPTS)
  pin_mask = interrupt_t'('1) >> (NUM_MAX_INTERRUPTS - cfg.num_interrupts);
  clearable_mask = pin_mask;

  // Start CSR stimulus without waiting for a pin observation. The first pin check receives an
  // item with a bounded wait. This local handle is not retained across main_thread() invocations.
  // Reset flushes the subscription and terminates the checks with the other stimulus.
  iterations = test_params.num_trans * intr_csrs.size();
  for (uint iteration = 0; iteration < iterations; iteration++) begin
    `uvm_info(`gfn, $sformatf("Interrupt test iteration %0d/%0d", iteration + 1, iterations),
              UVM_LOW)

    intr_csrs.shuffle();
    foreach (intr_csrs[i]) begin
      `DV_CHECK_RANDOMIZE_FATAL(config_params)
      `uvm_info(`gfn, $sformatf("Write %s: 0x%0h", intr_csrs[i].get_full_name(),
                               config_params.data), UVM_MEDIUM)
      write_intr_csr(intr_csrs[i], config_params.data);
    end
    settle_pins();

    intr_csrs.shuffle();
    foreach (intr_csrs[i]) begin
      uvm_reg_data_t expected = intr_csrs[i].get_mirrored_value();
      uvm_reg_data_t actual;
      uvm_reg_data_t ro_mask = '0;
      bit is_intr_state = !uvm_re_match("intr_state*", intr_csrs[i].get_name());

      // A status source can remain active independently of INTR_TEST. Keep its read exemption;
      // the common test verifies software control and pin masking, not the source condition.
      if (is_intr_state) ro_mask = intr_csrs[i].get_ro_mask();
      csr_rd(.ptr(intr_csrs[i]), .value(actual), .blocking(1));
      `uvm_info(`gfn, $sformatf("Read %s: 0x%0h", intr_csrs[i].get_full_name(), actual),
                UVM_MEDIUM)
      // Only delegate a check when an external register checker is actually enabled.
      if (cfg.en_scb && intr_csrs[i].get_predicted_mask() != 0) continue;
      `DV_CHECK_EQ(expected & ~ro_mask, actual & ~ro_mask, intr_csrs[i].get_full_name())
      if (is_intr_state) begin
        // Software cannot predict the live status source. Refresh only the exempt RO fields
        // from the read response before checking STATE & ENABLE against the observed pins.
        // Event fields retain their independently predicted and compared values.
        if (!cfg.en_scb) begin
          uvm_reg_field fields[$];
          intr_csrs[i].get_fields(fields);
          foreach (fields[j]) begin
            if (fields[j].get_access() == "RO") begin
              void'(fields[j].predict(.value(get_field_val(fields[j], actual)),
                                      .kind(UVM_PREDICT_READ)));
            end
          end
        end
        check_pins(interrupt_t'(intr_csrs[i].get_intr_pins_exp_value()), pin_mask, observed);
        if (cfg.en_cov && !cfg.en_scb) begin
          uvm_reg enable_csr = intr_csrs[i].get_parent().get_reg_by_name(
              str_utils_pkg::str_replace(intr_csrs[i].get_name(), "state", "enable"));
          uvm_reg_data_t enables = (enable_csr == null) ? '1 : enable_csr.get_mirrored_value();
          for (uint intr = 0; intr < cfg.num_interrupts && intr < BUS_DW; intr++) begin
            cov.intr_cg.sample(intr, enables[intr], actual[intr]);
          end
        end
        pin_checks++;
      end
    end
  end

  // Remove software-injected status conditions before clearing event latches. A W1C write
  // cannot clear a read-only status condition. Leave those source-dependent pins unchecked
  // during final cleanup, as in the standard test.
  foreach (intr_test_csrs[i]) write_intr_csr(intr_test_csrs[i], 0);
  foreach (intr_state_csrs[i]) begin
    uvm_reg_data_t data;
    uvm_reg_data_t ro_mask = intr_state_csrs[i].get_ro_mask();

    clearable_mask &= ~interrupt_t'(ro_mask);
    csr_rd(.ptr(intr_state_csrs[i]), .value(data), .blocking(1));
    if ((data & ~ro_mask) == 0) continue;
    write_intr_csr(intr_state_csrs[i], data & ~ro_mask);
    csr_rd(.ptr(intr_state_csrs[i]), .value(data), .blocking(1));
    `DV_CHECK_EQ(data & ~ro_mask, 0, intr_state_csrs[i].get_full_name())
  end
  settle_pins();
  check_pins('0, clearable_mask, observed);
  `uvm_info(`gfn, $sformatf(
      "Interrupt test completed: iterations=%0d registers=%0d pin_checks=%0d cleanup_checked=1",
      iterations, intr_csrs.size(), pin_checks), UVM_LOW)
endtask : main_thread

task cip_rst_safe_intr_test_vseq::write_intr_csr(dv_base_reg csr, uvm_reg_data_t data);
  // The helper predicts only a successfully completed write. Use the same ownership switch
  // as the CSR leaves so an enabled block checker does not also receive sequence prediction.
  csr_wr(.ptr(csr), .value(data), .blocking(1), .predict(!cfg.en_scb));

  // Record software injection after RAL has applied the write policy. INTR_TEST is write-only,
  // so its mirror is not the written stimulus. State and enable come from their related CSRs.
  // When a block checker is enabled, it retains ownership of these coverage samples.
  if (cfg.en_cov && !cfg.en_scb && !uvm_re_match("intr_test*", csr.get_name())) begin
    uvm_reg state_csr = csr.get_parent().get_reg_by_name(
        str_utils_pkg::str_replace(csr.get_name(), "test", "state"));
    uvm_reg enable_csr = csr.get_parent().get_reg_by_name(
        str_utils_pkg::str_replace(csr.get_name(), "test", "enable"));
    uvm_reg_data_t state = state_csr.get_mirrored_value();
    uvm_reg_data_t enables = (enable_csr == null) ? '1 : enable_csr.get_mirrored_value();

    for (uint intr = 0; intr < cfg.num_interrupts && intr < BUS_DW; intr++) begin
      cov.intr_test_cg.sample(intr, data[intr], enables[intr], state[intr]);
    end
  end
endtask : write_intr_csr

task cip_rst_safe_intr_test_vseq::settle_pins();
  delay_seq settle_seq;

  // Allow registered pin updates to settle after the writes. This is a fixed checkpoint delay,
  // not a wait for the expected result. The delay agent owns all clock-interface access.
  settle_seq = delay_seq::type_id::create("settle_seq");
  settle_seq.delay_time_steps = config_params.pin_settle_clks;
  settle_seq.start(p_sequencer.delay_sequencer_h, this);
endtask : settle_pins

task cip_rst_safe_intr_test_vseq::check_pins(interrupt_t expected, interrupt_t mask,
                                          ref cip_intr_item observed);
  cip_intr_item item;
  uint new_observations = 0;

  // The monitor publishes the actual pin level after each reset release, even if no pin changes.
  // Wait for an observation only if this workload has not received one. A missing observation
  // must time out, not be treated as zero. This bounds monitor delivery, not interrupt latency.
  // Receive into a local handle because the spinwait fork cannot access a ref task argument.
  if (observed == null) begin
    `DV_SPINWAIT(p_sequencer.intr_observation_fifo.get(item);,
                 "Timed out waiting for the first interrupt pin observation")
    observed = item;
    new_observations++;
  end

  // Keep the last observed level if no change was published. Consume all queued changes so an
  // older matching value cannot hide a newer mismatch. Never wait for the expected pin value.
  while (p_sequencer.intr_observation_fifo.try_get(item)) begin
    observed = item;
    new_observations++;
  end
  `uvm_info(`gfn, $sformatf(
      {"Interrupt pin check: expected=0x%0h observed=0x%0h mask=0x%0h ",
       "observation_edge=%0d new_observations=%0d"},
      expected, observed.pins, mask, observed.observed_ref_edge, new_observations), UVM_HIGH)
  `DV_CHECK_CASE_EQ(expected & mask, observed.pins & mask)
  if (cfg.en_cov && !cfg.en_scb) begin
    for (uint intr = 0; intr < cfg.num_interrupts; intr++) begin
      if (mask[intr]) cov.intr_pins_cg.sample(intr, observed.pins[intr]);
    end
  end
endtask : check_pins

task cip_rst_safe_intr_test_vseq::post_start();
  // Cleanup is part of main_thread(). Do not start signal-level interrupt or alert waits after
  // the reset-owned workload has finished. Independent common scoreboard checks stay active.
endtask : post_start
