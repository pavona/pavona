// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

// Observe interrupt-pin changes without knowing their functional causes or register settings.
// The reset-safe base owns collection lifetime. No driver, per-clock publication, prediction,
// or coverage object is needed here. Subscribers interpret the immutable observations.
class cip_intr_monitor extends dv_rst_safe_base_monitor #(
  .ITEM_T(cip_intr_item),
  .CFG_T(cip_intr_monitor_cfg),
  .COV_T(dv_base_agent_cov)
);
  `uvm_component_utils(cip_intr_monitor)

  protected interrupt_t valid_pins_mask;
  protected interrupt_t previous_pins;

  `uvm_component_new

  virtual function void build_phase(uvm_phase phase);
    super.build_phase(phase);
    if (!uvm_config_db#(cip_intr_monitor_cfg)::get(this, "", "cfg", cfg)) begin
      `uvm_fatal(`gfn, "Failed to get cip_intr_monitor_cfg from uvm_config_db")
    end
    `DV_CHECK_FATAL(cfg.vif != null, "Interrupt pin interface is not configured")
    `DV_CHECK_GT_FATAL(cfg.num_interrupts, 0)
    `DV_CHECK_LE_FATAL(cfg.num_interrupts, NUM_MAX_INTERRUPTS)
    valid_pins_mask = interrupt_t'('1) >> (NUM_MAX_INTERRUPTS - cfg.num_interrupts);
  endfunction : build_phase

  virtual function void reset_monitor();
    previous_pins = '0;
  endfunction : reset_monitor

  virtual task collect_trans();
    cip_intr_item initial_item;

    // Publish the actual baseline after reset release. A subscriber must be able to check a pin
    // that never changes; silence must not be interpreted as an observed zero. This snapshot
    // does not represent a rising or falling edge and does not assert an expected reset value.
    // Publish it without waiting for CSR traffic or a pin change, so a subscriber can receive
    // its first observation before starting stimulus.
    previous_pins = cfg.vif.pins & valid_pins_mask;
    initial_item = cip_intr_item::type_id::create("initial_item");
    initial_item.pins = previous_pins;
    initial_item.rising = '0;
    initial_item.falling = '0;
    initial_item.observed_ref_edge = cfg.reset_domain.clk_rst_vif.posedge_count;
    analysis_port.write(initial_item);

    forever begin
      cip_intr_item item;
      interrupt_t pins;

      @(cfg.vif.pins);
      // Reset can wake this wait before the base terminates collection. The reset transaction
      // owns that state change; do not publish it as a functional interrupt-pin transition.
      if (cfg.reset_domain.clk_rst_vif.rst_n !== 1'b1) continue;
      pins = cfg.vif.pins & valid_pins_mask;
      if (pins === previous_pins) continue;

      item = cip_intr_item::type_id::create("item");
      item.pins = pins;
      item.rising = pins & ~previous_pins;
      item.falling = ~pins & previous_pins;
      item.observed_ref_edge = cfg.reset_domain.clk_rst_vif.posedge_count;
      previous_pins = pins;
      analysis_port.write(item);
    end
  endtask : collect_trans
endclass : cip_intr_monitor
