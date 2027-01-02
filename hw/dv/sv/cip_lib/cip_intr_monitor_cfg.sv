// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

// Build-time connections for passive interrupt observation. The environment supplies the pin
// interface, its implemented width, and the inherited reset domain before collection starts.
// Observed pin values and progress belong in transactions, not in this configuration object.
class cip_intr_monitor_cfg extends dv_base_agent_cfg;
  intr_vif vif;
  uint num_interrupts;

  `uvm_object_utils_begin(cip_intr_monitor_cfg)
    `uvm_field_int(num_interrupts, UVM_DEFAULT)
  `uvm_object_utils_end

  `uvm_object_new
endclass : cip_intr_monitor_cfg
