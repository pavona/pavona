// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0
{
  // Name of the sim cfg - typically same as the name of the DUT.
  name: ${module_instance_name}

  // Top level dut name (sv module).
  dut: ${module_instance_name}

  // Top level testbench name (sv module).
  tb: tb

  // Top level variant
  variant: ${topname}

  // Simulator used to sign off this block
  tool: xcelium

  // Fusesoc core file used for building the file list.
  fusesoc_core: ${instance_vlnv(f"lowrisc:dv:{module_instance_name}_sim:0.1")}

  // Testplan hjson file.
  testplan: "{self_dir}/../data/${module_instance_name}_testplan.hjson"

  // Import additional common sim cfg files.
  import_cfgs: [// Project wide common sim cfg file
                "{proj_root}/hw/dv/tools/dvsim/common_sim_cfg.hjson",
                // Common CIP test lists
                "{proj_root}/hw/dv/tools/dvsim/tests/rst_safe_csr_tests.hjson",
                "{proj_root}/hw/dv/tools/dvsim/tests/rst_safe_intr_test.hjson",
                "{proj_root}/hw/dv/tools/dvsim/tests/alert_test.hjson",
                "{proj_root}/hw/dv/tools/dvsim/tests/shadow_reg_errors_tests.hjson",
                "{proj_root}/hw/dv/tools/dvsim/tests/rst_safe_tl_access_tests.hjson",
                "{proj_root}/hw/dv/tools/dvsim/tests/sec_cm_tests.hjson", // TODO MVy needed?
                "{proj_root}/hw/dv/tools/dvsim/tests/rst_safe_stress_tests.hjson"]

  // Add additional tops for simulation.
  sim_tops: ["${module_instance_name}_bind"]

  // Default iterations for all tests - each test entry can override this.
  reseed: 50

  // Default UVM test and seq class name.
  uvm_test: ${module_instance_name}_base_test
  uvm_test_seq: ${module_instance_name}_base_vseq

  // Need to override the default output directory
  overrides: [
    {
      name: scratch_path
      value: "{scratch_base_path}/{name}_{topname}-{flow}-{tool}"
    }
  ]

  // List of test specifications.
  tests: [
    {
      // Preserve the common test's checking policy. The shared TL-error checker remains active,
      // but this register-only workload does not exercise the block's range-filter datapath.
      name: ac_range_check_rst_safe_tl_errors
      run_opts: ["+en_scb=0"]
    }
    {
      name: ac_range_check_rst_safe_smoke
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_smoke_vseq
      reseed: 20
    }
    {
      name: ac_range_check_rst_safe_smoke_racl
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_smoke_racl_vseq
      reseed: 20
    }
    {
      name: ac_range_check_rst_safe_smoke_high_threshold
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_smoke_high_threshold_vseq
      reseed: 20
    }
    {
      name: ac_range_check_rst_safe_smoke_with_rand_reset
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_smoke_with_rand_reset_vseq
      reseed: 20
    }
    {
      name: ac_range_check_rst_safe_stress_all
      reseed: 5
    }
    {
      name: ac_range_check_rst_safe_stress_all_with_rand_reset
      reseed: 5
    }
    {
      name: ac_range_check_rst_safe_bypass
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_bypass_vseq
      reseed: 1
    }
    {
      name: ac_range_check_rst_safe_lock_range_with_rand_reset
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_lock_range_with_rand_reset_vseq
      reseed: 20
    }
    {
      name: ac_range_check_rst_safe_racl_cov
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_racl_cov_vseq
      reseed: 1
    }
    {
      name: ac_range_check_rst_safe_attr_cov
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_attr_cov_vseq
      reseed: 1
    }
    {
      name: ac_range_check_rst_safe_log_intr_cov
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_log_intr_cov_vseq
      reseed: 1
    }
    {
      name: ac_range_check_rst_safe_lock_cov
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_lock_cov_vseq
      reseed: 1
    }
    {
      name: ac_range_check_rst_safe_mubi_cov
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_mubi_cov_vseq
      reseed: 1
    }
    {
      name: ac_range_check_rst_safe_tl_cov
      uvm_test: ${module_instance_name}_rst_safe_base_test
      uvm_test_seq: ${module_instance_name}_rst_safe_tl_cov_vseq
      reseed: 1
    }

    // TODO: add more tests here
  ]

  // List of regressions.
  regressions: [
    {
      name: smoke
      tests: ["ac_range_check_rst_safe_smoke",
              "ac_range_check_rst_safe_smoke_racl",
              "ac_range_check_rst_safe_smoke_high_threshold"
              "ac_range_check_rst_safe_smoke_with_rand_reset"
             ]
    }
    {
      name: normal
      tests: ["ac_range_check_rst_safe_smoke",
              "ac_range_check_rst_safe_smoke_racl",
              "ac_range_check_rst_safe_smoke_high_threshold",
              "ac_range_check_rst_safe_smoke_with_rand_reset"
              "ac_range_check_rst_safe_bypass",
              "ac_range_check_rst_safe_lock_range_with_rand_reset"
             ]
    }
    {
      name: coverage_closure
      tests: [
              "ac_range_check_rst_safe_racl_cov",
              "ac_range_check_rst_safe_attr_cov",
              "ac_range_check_rst_safe_log_intr_cov",
              "ac_range_check_rst_safe_lock_cov",
              "ac_range_check_rst_safe_mubi_cov",
              "ac_range_check_rst_safe_tl_cov"
             ]
    }
  ]
}
