// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

// One immutable observation of the interrupt pins. The monitor creates a new item for each
// reset-release snapshot and each later change. Subscribers must not modify a published item.
// The first snapshot has no rising or falling bits; it reports a level, not a transition.
// Four-state values preserve unknown pins for the checker. Bits outside the configured width
// are zero. The edge identifies observation time in the primary reference-clock domain.
class cip_intr_item extends uvm_sequence_item;
  interrupt_t pins;
  interrupt_t rising;
  interrupt_t falling;
  longint unsigned observed_ref_edge;

  `uvm_object_utils_begin(cip_intr_item)
    `uvm_field_int(pins, UVM_DEFAULT)
    `uvm_field_int(rising, UVM_DEFAULT)
    `uvm_field_int(falling, UVM_DEFAULT)
    `uvm_field_int(observed_ref_edge, UVM_DEFAULT)
  `uvm_object_utils_end

  `uvm_object_new
endclass : cip_intr_item
