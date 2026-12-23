// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

// This test triggers a ram read uncorrectable error created from the SV side
// for a specific address. The alert handler is programmed to trigger a specific
// alert for the ibex. The injection address is randomly selected by the SV
// sequence and can either be in the main SRAM or in the retention SRAM. For the
// main SRAM the SV sequence also randomly selects whether it injects a data
// error, or an instruction error in a test function residing in the main SRAM.
//
// The test checks that the alert handler state indicates the correct alert
// prior to reset, which is checked in the alert triggered interrupt. The
// test also checks that the alert handler cleared that state after reset.  It
// also checks that the corresponding bit in the ibex fatal error CSR is set in
// the interrupt, and it is also cleared after reset.
//
// As a backup the aon timer is programmed to bark and bite, but these are
// expected not to happen since the escalation takes precedence. In particular,
// the timeouts are set so that bark and bite happen during the escalation phase
// where lc_escalate_en is asserted, which halts the watchdog timers.
//
// The alert_handler is programmed to escalate on the first alert event it
// registers. It is also programmed to do nothing in its first escalation phase
// so that the exception handlers and regular ISRs can execute before the NMI is
// triggered in the subsequent escalation phase.
//
// In summary, the test comprises the following steps:
//
// 0) SV sequence waits until test is running and the test function has been
// loaded to SRAM. It then randomly decides where to inject a fault, and
// communicates this to the program via symbol overwrites.
//
// 1) Test sets up peripherals. Randomly choose the alert class to use for the
// test.
//
// 2) Either read a corrupted memory location in main or retention SRAM, or
// jump to a corrupted test function in SRAM.
//
// 3) Alert handler escalates right away when seeing the first alert
// event. It enters phase 0 where it just waits for 200us without triggering any
// actions so that regular exception handlers can execute (these would
// otherwise be masked by the NMI).
//
// 4a) Regular ISR acknowledges alert handler has indeed escalated.
//
// 4b) Exception handler acknowledges either load integrity fault or instruction
// access fault.
//
// 5) Alert handler moves on to the next escalation phase and triggers an NMI.
//
// 6) NMI handler executes and checks that NMI is not due to Wdog, due to alert
// handler escalation. Since we do not clear the escalation, the NMI handler may
// execute several times, which will be reflected by a > 1 NMI count in the
// retention sram counters.
//
// 7) Alert handler moves on to the next escalation phase and asserts
// lc_escalate_en, which renders the chip inert. The Wdog should stop running,
// which is checked implicitly, since both bite and bark have been programmed to
// trigger within this escalation phase.
//
// 8) Alert handler moves on to the last excalation phase and resets the chip.
//
// 9) The chip reboots, and the test checks the alert handler state and the
// various interrupt counts maintained in retention sram.
//
// Throughout the entire test, we do not expect any Wdog bark or bite events.

#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>

#include "hw/top/dt/alert_handler.h"
#include "hw/top/dt/aon_timer.h"
#include "hw/top/dt/rv_core_ibex.h"
#include "hw/top/dt/sram_ctrl.h"
#include "sw/device/lib/dif/dif_alert_handler.h"
#include "sw/device/lib/dif/dif_aon_timer.h"
#include "sw/device/lib/dif/dif_rstmgr.h"
#include "sw/device/lib/dif/dif_rv_core_ibex.h"
#include "sw/device/lib/dif/dif_rv_plic.h"
#include "sw/device/lib/runtime/ibex.h"
#include "sw/device/lib/runtime/irq.h"
#include "sw/device/lib/runtime/log.h"
#include "sw/device/lib/testing/alert_handler_testutils.h"
#include "sw/device/lib/testing/aon_timer_testutils.h"
#include "sw/device/lib/testing/api_testutils.h"
#include "sw/device/lib/testing/rand_testutils.h"
#include "sw/device/lib/testing/ret_sram_testutils.h"
#include "sw/device/lib/testing/rstmgr_testutils.h"
#include "sw/device/lib/testing/rv_plic_testutils.h"
#include "sw/device/lib/testing/test_framework/FreeRTOSConfig.h"
#include "sw/device/lib/testing/test_framework/check.h"
#include "sw/device/lib/testing/test_framework/ottf_isrs.h"
#include "sw/device/lib/testing/test_framework/ottf_main.h"

// Configure OTTF to skip configuring alerts, since that will get in the way
// of the alert configuration needed for this test.
OTTF_DEFINE_TEST_CONFIG(.ignore_alerts = true);

// This location will be update from SV to contain the address which will
// trigger the fault on a read.
static volatile const uint32_t kErrorRamAddress = 0;

// This location will be update from SV to indicate the fault target for this
// test. The SV side randomly selects between data errors on main and retention
// SRAM, and instruction errors in a program that is loaded in the main SRAM.
static volatile const uint32_t kFaultTarget = 0;

// This location will be update from SV to indicate the expected alert to be
// triggered.
static volatile const uint32_t kExpectedAlertNumber = 0;

// Alert class to use for the test. Will be chosen randomly by the test SW.
static volatile dif_alert_handler_class_t alert_class_to_use;

enum {
  // Counter for resets.
  kCounterReset,
  // Counter for regular interrupts.
  kCounterInterrupt,
  // Counter for NMIs.
  kCounterNmi,
  // Counter for exceptions
  kCounterException
};

/**
 * Enums for identifying the fault injection target.
 */
enum {
  kFaultTargetMainSramData,
  kFaultTargetRetSramData,
  kFaultTargetMainSramInstr
};

/**
 * Program the alert handler to escalate on alerts upto phase 2 (i.e. reset).
 * Also program the aon timer with:
 * - bark after escalation starts, so the interrupt is suppressed by escalation,
 * - bite after escalation reset, so we should not get timer reset.
 */
enum {
  // This is the minimum number of aon cycles spanned by each escalation phase.
  kMinimumAonCycles = 17,
  // Note that kEscalationPhaseCycles below define the length of each phase,
  // not when they start. The phase length needs to be enough for any
  // activity done in that phase. The duration of phase 3 is almost arbitrary
  // since it just triggers reset.
  // The starting cycle is given by the aggregate of previous phase lengths.
  kEscalationPhaseCycles = 1000,
  kEscalationPhase3Cycles = 400,
  // We expect exactly one reset
  kMaxResets = 1,
};

/**
 * Objects to access the peripherals used in this test via dif API.
 */
static const uint32_t kPlicTarget = 0;
static dif_alert_handler_t alert_handler;
static dif_aon_timer_t aon_timer;
static dif_rstmgr_t rstmgr;
static dif_rv_core_ibex_t rv_core_ibex;
static dif_rv_plic_t plic;

/**
 * Program in main SRAM to jump to for testing corruption of instruction
 * integrity.
 *
 * Using this program is convenient, since the sram_program.ld script ensures
 * that the entry point will be mapped to the start of the main SRAM.
 */
OT_SECTION(".data.sram_function_test")
OT_NOINLINE
static void sram_function_test(void) {
  uint32_t pc = 0;
  const uint32_t sram_main_mem_start =
      dt_sram_ctrl_memory_base(kDtSramCtrlMain, kDtSramCtrlMemoryRam);
  const uint32_t sram_main_mem_end =
      sram_main_mem_start +
      dt_sram_ctrl_memory_size(kDtSramCtrlMain, kDtSramCtrlMemoryRam);
  asm("auipc %[pc], 0;" : [pc] "=r"(pc));
  LOG_INFO("PC: %p, SRAM: [%p, %p)", pc, sram_main_mem_start,
           sram_main_mem_end);
  CHECK(pc >= sram_main_mem_start && pc < sram_main_mem_end,
        "PC is outside the main SRAM");
}
// Make the address of this function available via a global constant that SV can
// read.
volatile static const uint32_t kSramFunctionTestAddress =
    (uint32_t)sram_function_test;

static void rv_core_ibex_fault_checker(bool enable) {
  dif_rv_core_ibex_error_status_t codes;
  CHECK_DIF_OK(dif_rv_core_ibex_get_error_status(&rv_core_ibex, &codes));

  CHECK(codes == (enable ? kDifRvCoreIbexErrorStatusFatalResponseIntegrity : 0),
        "Unexpected ibex error status");
}

/**
 * External ISR.
 *
 * Handles all peripheral interrupts on Ibex. PLIC asserts an external interrupt
 * line to the CPU, which results in a call to this OTTF ISR. This ISR
 * overrides the default OTTF implementation.
 */
void ottf_external_isr(uint32_t *exc_info) {
  dif_rv_plic_irq_id_t irq_id;

  // There may be multiple interrupts due to the alert firing, so this keeps an
  // interrupt counter and errors-out if there are too many interrupts.
  CHECK_STATUS_OK(ret_sram_testutils_counter_increment(kCounterInterrupt));

  CHECK_DIF_OK(dif_rv_plic_irq_claim(&plic, kPlicTarget, &irq_id));

  dt_instance_id_t peripheral_id = dt_plic_id_to_instance_id(irq_id);
  if (peripheral_id == dt_aon_timer_instance_id(kDtAonTimerAon)) {
    dt_aon_timer_irq_t irq =
        dt_aon_timer_irq_from_plic_id(kDtAonTimerAon, irq_id);

    // We should not get aon timer interrupts since escalation suppresses them.
    CHECK(false, "Unexpected aon timer interrupt %d", irq);
  } else if (peripheral_id == dt_alert_handler_instance_id(kDtAlertHandler)) {
    dt_alert_handler_irq_t alert_handler_irq =
        (dt_alert_handler_irq_t)alert_class_to_use;
    dif_rv_plic_irq_id_t expected_irq_id =
        dt_alert_handler_irq_to_plic_id(kDtAlertHandler, alert_handler_irq);
    CHECK(irq_id == expected_irq_id, "Unexpected irq_id, expected %d, got %d",
          expected_irq_id, irq_id);

    // Disable these interrupts from alert_handler so they don't keep happening
    // until NMI.
    CHECK_DIF_OK(dif_alert_handler_irq_set_enabled(
        &alert_handler, alert_handler_irq, kDifToggleDisabled));

    // Disable this interrupt to prevent it from continuously firing. This
    // should not prevent escalation from continuing.
    CHECK_DIF_OK(dif_rv_plic_irq_set_enabled(&plic, irq_id, kPlicTarget,
                                             kDifToggleDisabled));
  }

  // Complete the IRQ by writing the IRQ source to the Ibex specific CC
  // register.
  CHECK_DIF_OK(dif_rv_plic_irq_complete(&plic, kPlicTarget, irq_id));
}

/**
 * Load integrity error exception handler.
 *
 * Handles load integrity error exceptions on Ibex.
 */
void ottf_load_integrity_error_handler(uint32_t *exc_info) {
  CHECK(kFaultTarget != kFaultTargetMainSramInstr,
        "Expected fault target 0 or 1, got %d", kFaultTarget);

  uint32_t mtval = ibex_mtval_read();
  CHECK(mtval == kErrorRamAddress, "Unexpected mtval: expected 0x%x, got 0x%x",
        kErrorRamAddress, mtval);

  CHECK_STATUS_OK(ret_sram_testutils_counter_increment(kCounterException));

  rv_core_ibex_fault_checker(true);
}

/**
 * Instruction access exception handler.
 *
 * Handles instruction access faults on Ibex.
 */
void ottf_instr_access_fault_handler(uint32_t *exc_info) {
  CHECK(kFaultTargetMainSramInstr == 2, "Expected fault target 2, got %d",
        kFaultTarget);
  CHECK_STATUS_OK(ret_sram_testutils_counter_increment(kCounterException));

  rv_core_ibex_fault_checker(true);
}

/**
 * External NMI ISR.
 *
 * Handles NMI interrupts on Ibex for either escalation or watchdog.
 */
void ottf_external_nmi_handler(uint32_t *exc_info) {
  dif_rv_core_ibex_nmi_state_t nmi_state = (dif_rv_core_ibex_nmi_state_t){0};

  CHECK_STATUS_OK(ret_sram_testutils_counter_increment(kCounterNmi));

  // Check that this NMI was due to an alert handler escalation, and not due
  // to a watchdog bark, since escalation suppresses the watchdog.
  CHECK_DIF_OK(dif_rv_core_ibex_get_nmi_state(
      &rv_core_ibex, (dif_rv_core_ibex_nmi_state_t *)&nmi_state));
  CHECK(nmi_state.alert_enabled && nmi_state.alert_raised,
        "Alert handler NMI state not expected:\n\t"
        "alert_enable:%x\n\talert_raised:%x\n",
        nmi_state.alert_enabled, nmi_state.alert_raised);
  CHECK(nmi_state.wdog_enabled && !nmi_state.wdog_barked,
        "Watchdog NMI state not expected:\n\t"
        "wdog_enabled:%x\n\twdog_barked:%x\n",
        nmi_state.wdog_enabled, nmi_state.wdog_barked);

  // Check the class.
  dif_alert_handler_class_state_t state;
  CHECK_DIF_OK(dif_alert_handler_get_class_state(&alert_handler,
                                                 alert_class_to_use, &state));
  CHECK(state == kDifAlertHandlerClassStatePhase1, "Wrong phase %d", state);

  // Check this gets the expected alert.
  bool is_cause = false;
  CHECK_DIF_OK(dif_alert_handler_alert_is_cause(
      &alert_handler, kExpectedAlertNumber, &is_cause));
  CHECK(is_cause);

  // Acknowledge the cause, which doesn't affect escalation.
  CHECK_DIF_OK(dif_alert_handler_alert_acknowledge(&alert_handler,
                                                   kExpectedAlertNumber));
}

/**
 * Initialize the peripherals used in this test.
 */
static void init_peripherals(void) {
  CHECK_DIF_OK(dif_alert_handler_init_from_dt(kDtAlertHandler, &alert_handler));
  CHECK_DIF_OK(dif_aon_timer_init_from_dt(kDtAonTimerAon, &aon_timer));
  CHECK_DIF_OK(dif_rstmgr_init_from_dt(kDtRstmgrAon, &rstmgr));
  CHECK_DIF_OK(dif_rv_core_ibex_init_from_dt(kDtRvCoreIbex, &rv_core_ibex));
  CHECK_DIF_OK(dif_rv_plic_init_from_dt(kDtRvPlic, &plic));
}

/**
 * Program the alert handler to escalate on alerts and reset on phase 3,
 * and to start escalation after observing 1 alert event.
 */
static void alert_handler_config(uint32_t escalation_phase_cycles) {
  alert_class_to_use = (dif_alert_handler_class_t)rand_testutils_gen32_range(
      kDtAlertHandlerIrqClassa, kDtAlertHandlerIrqClassd);
  dif_alert_handler_alert_t alerts[] = {kExpectedAlertNumber};
  dif_alert_handler_class_t alert_classes[] = {alert_class_to_use};
  dif_alert_handler_escalation_phase_t esc_phases[] = {
      {.phase = kDifAlertHandlerClassStatePhase0,
       .signal = 0xFFFFFFFF,  // do not trigger any signal, just wait.
       .duration_cycles = escalation_phase_cycles},
      {.phase = kDifAlertHandlerClassStatePhase1,
       .signal = 0,  // NMI
       .duration_cycles = escalation_phase_cycles},
      {.phase = kDifAlertHandlerClassStatePhase2,
       .signal = 1,  // lc_escalate_en
       .duration_cycles = escalation_phase_cycles},
      {.phase = kDifAlertHandlerClassStatePhase3,
       .signal = 3,  // reset
       .duration_cycles = kEscalationPhase3Cycles}};

  // This test does not leverage the IRQ timeout feature of the alert
  // handler, hence deadline_cycles is set to zero. Rather, it triggers
  // escalation right away if an alert event is seen, hence threshold = 0;
  uint32_t deadline_cycles = 0;
  uint16_t threshold = 0;
  LOG_INFO("Configuring class %d with %d cycles and %d occurrences",
           alert_class_to_use, deadline_cycles, threshold);
  LOG_INFO("Configuring alert %d for class %d", alerts[0], alert_classes[0]);
  dif_alert_handler_class_config_t class_config[] = {{
      .auto_lock_accumulation_counter = kDifToggleDisabled,
      .accumulator_threshold = threshold,
      .irq_deadline_cycles = deadline_cycles,
      .escalation_phases = esc_phases,
      .escalation_phases_len = ARRAYSIZE(esc_phases),
      .crashdump_escalation_phase = kDifAlertHandlerClassStatePhase3,
  }};

  dif_alert_handler_class_t classes[] = {alert_class_to_use};
  dif_alert_handler_config_t config = {
      .alerts = alerts,
      .alert_classes = alert_classes,
      .alerts_len = ARRAYSIZE(alerts),
      .classes = classes,
      .class_configs = class_config,
      .classes_len = ARRAYSIZE(class_config),
      .ping_timeout = kAlertHandlerTestutilsDefaultPingTimeout,
  };

  CHECK_STATUS_OK(alert_handler_testutils_configure_all(&alert_handler, config,
                                                        kDifToggleEnabled));

  // Enables all alert handler irqs. This allows us to implicitly check that
  // we do not get spurious IRQs from the classes that are unused.
  CHECK_DIF_OK(dif_alert_handler_irq_set_enabled(
      &alert_handler, kDifAlertHandlerIrqClassa, kDifToggleEnabled));
  CHECK_DIF_OK(dif_alert_handler_irq_set_enabled(
      &alert_handler, kDifAlertHandlerIrqClassb, kDifToggleEnabled));
  CHECK_DIF_OK(dif_alert_handler_irq_set_enabled(
      &alert_handler, kDifAlertHandlerIrqClassc, kDifToggleEnabled));
  CHECK_DIF_OK(dif_alert_handler_irq_set_enabled(
      &alert_handler, kDifAlertHandlerIrqClassd, kDifToggleEnabled));
}

// The watchdog bark and bite times are computed based on the cycles consumed
// by the various phases. These cycles correspond to the alert handler's clock,
// so they need to be converted to the corresponding aon timer's clock that
// drives the watchdog, which is the aon clock.
// This configures the watchdog to bark and bite during the second phase.
static void set_aon_timers(uint32_t escalation_phase_cycles) {
  dt_clock_t dt_alert_handler_clk =
      dt_alert_handler_clock(kDtAlertHandler, kDtAlertHandlerClockClk);
  dt_clock_t dt_aon_timer_aon_clk =
      dt_aon_timer_clock(kDtAonTimerAon, kDtAonTimerClockAon);
  // The start of a phase is determined by the accumulated duration of all
  // previous phases.
  uint32_t esc2_start_alert_handler_cycles = 2 * escalation_phase_cycles;
  uint32_t esc3_start_alert_handler_cycles = 3 * escalation_phase_cycles;
  uint32_t esc2_start_aon_cycles;
  CHECK_STATUS_OK(api_testutils_convert_cycles(
      dt_alert_handler_clk, dt_aon_timer_aon_clk,
      esc2_start_alert_handler_cycles, &esc2_start_aon_cycles));
  uint32_t esc3_start_aon_cycles;
  CHECK_STATUS_OK(api_testutils_convert_cycles(
      dt_alert_handler_clk, dt_aon_timer_aon_clk,
      esc3_start_alert_handler_cycles, &esc3_start_aon_cycles));
  uint32_t esc2_phase_aon_span = esc3_start_aon_cycles - esc2_start_aon_cycles;
  CHECK(esc2_phase_aon_span >= kMinimumAonCycles,
        "The escalation phase 2 span is %d aon cycles, which is too short",
        esc2_phase_aon_span);
  // Set the bark and bite cycles past the start of the escalation phases to
  // prevent test flakiness when both the escalation phase start and the
  // interrupt or reset happen at the same time.
  uint32_t bark_cycles = esc2_start_aon_cycles + 1;
  uint32_t bite_cycles = esc3_start_aon_cycles + 1;
  LOG_INFO("Wdog will bark after %u cycles and bite after %u cycles",
           bark_cycles, bite_cycles);

  // Setup the wdog bark and bite timeouts.
  CHECK_STATUS_OK(
      aon_timer_testutils_watchdog_config(&aon_timer, bark_cycles, bite_cycles,
                                          /*pause_in_sleep=*/false));
}

/**
 * Setup aon timer interrupts and trigger fault.
 *
 * The aon timers should never trigger actions because escalation should take
 * precedence.
 */
static void execute_test(void) {
  // Constrain the escalation times to span at least kMinimumAonCycles.
  // Translate the aon cycles to microseconds.
  uint32_t micros_for_aon;
  CHECK_STATUS_OK(aon_timer_testutils_get_us_from_aon_cycles(kMinimumAonCycles,
                                                             &micros_for_aon));
  uint32_t escalation_phase_cycles;
  dt_clock_t dt_alert_handler_clk =
      dt_alert_handler_clock(kDtAlertHandler, kDtAlertHandlerClockClk);
  CHECK_STATUS_OK(api_testutils_cycles_spanning_micros(
      dt_alert_handler_clk, kEscalationPhaseCycles, (uint64_t)micros_for_aon,
      &escalation_phase_cycles));
  uint32_t escalation_micros;
  CHECK_STATUS_OK(api_testutils_get_us_from_cycles(
      dt_alert_handler_clk, (uint64_t)escalation_phase_cycles,
      &escalation_micros));
  LOG_INFO("Each escalation phase has %d cycles, about %d microseconds",
           escalation_phase_cycles, escalation_micros);
  alert_handler_config(escalation_phase_cycles);

  // Make sure we can receive both the watchdog and alert NMIs.
  CHECK_DIF_OK(
      dif_rv_core_ibex_enable_nmi(&rv_core_ibex, kDifRvCoreIbexNmiSourceAlert));
  CHECK_DIF_OK(
      dif_rv_core_ibex_enable_nmi(&rv_core_ibex, kDifRvCoreIbexNmiSourceWdog));

  set_aon_timers(escalation_phase_cycles);

  // 2 is an instruction fault on main SRAM.
  if (kFaultTarget == kFaultTargetMainSramInstr) {
    LOG_INFO("Jump to corrupted SRAM test function at %x",
             kSramFunctionTestAddress);
    sram_function_test();
    CHECK(false,
          "Since the SRAM test function is corrupted, this should not be "
          "reached");
    // 0/1 are data faults on ret/main SRAM.
  } else {
    // We run this to make sure the program is callable and working correctly
    // when no instruction faults are inserted.
    LOG_INFO("Jump to SRAM test function at %x", kSramFunctionTestAddress);
    sram_function_test();
    LOG_INFO("Returned from the SRAM test function");

    LOG_INFO("Reading corrupted address 0x%x, expecting alert %d",
             kErrorRamAddress, kExpectedAlertNumber);

    // The SV side injects error when test starts.
    uint32_t data = *((uint32_t *)kErrorRamAddress);

    // This normally should not run.
    LOG_INFO("Read from address 0x%0x with expected error gets 0x%x",
             kErrorRamAddress, data);
  }

  wait_for_interrupt();
  CHECK(false, "This should not be reached");
}

bool test_main(void) {
  // DO NOT REMOVE THIS LOG_INFO CALL
  // It is used by the SV side to determine when to corrupt data, since
  // befoe the test starts it is possible code could be touching any memory
  // location, including the corrupted data, and that could trigger the error
  // before it is expected.
  LOG_INFO("At test_main");

  // Enable global and external IRQ at Ibex.
  irq_global_ctrl(true);
  irq_external_ctrl(true);

  init_peripherals();

  ret_sram_testutils_init();

  // Enable all the interrupts used in this test.
  rv_plic_testutils_irq_range_enable(
      &plic, kPlicTarget,
      dt_aon_timer_irq_to_plic_id(kDtAonTimerAon,
                                  kDtAonTimerIrqWkupTimerExpired),
      dt_aon_timer_irq_to_plic_id(kDtAonTimerAon, kDtAonTimerIrqWdogTimerBark));
  rv_plic_testutils_irq_range_enable(
      &plic, kPlicTarget,
      dt_alert_handler_irq_to_plic_id(kDtAlertHandler,
                                      kDtAlertHandlerIrqClassa),
      dt_alert_handler_irq_to_plic_id(kDtAlertHandler,
                                      kDtAlertHandlerIrqClassd));
  // Check if there was a HW reset caused by the escalation.
  dif_rstmgr_reset_info_bitfield_t rst_info;
  rst_info = rstmgr_testutils_reason_get();
  rstmgr_testutils_reason_clear();

  CHECK(rst_info == kDifRstmgrResetInfoPor ||
            rst_info == kDifRstmgrResetInfoEscalation,
        "Wrong reset reason %02X", rst_info);

  if (rst_info == kDifRstmgrResetInfoPor) {
    LOG_INFO("Booting for the first time, starting test");
    CHECK_STATUS_OK(ret_sram_testutils_counter_clear(kCounterException));
    CHECK_STATUS_OK(ret_sram_testutils_counter_clear(kCounterInterrupt));
    CHECK_STATUS_OK(ret_sram_testutils_counter_clear(kCounterNmi));
    CHECK_STATUS_OK(ret_sram_testutils_counter_clear(kCounterReset));
    execute_test();
  } else if (rst_info == kDifRstmgrResetInfoEscalation) {
    uint32_t reset_count;
    LOG_INFO("Booting for the second time due to escalation reset");
    CHECK_STATUS_OK(ret_sram_testutils_counter_get(kCounterReset,
                                                   (uint32_t *)&reset_count));
    LOG_INFO("Reset counter value: %u", reset_count);
    if (reset_count > kMaxResets) {
      CHECK(false, "Got too many resets (%d)", reset_count);
    }

    // Increment reset counter to know where we are.
    CHECK_STATUS_OK(ret_sram_testutils_counter_increment(kCounterReset));

    // Get the counts from flash.
    uint32_t interrupt_count = 0;
    CHECK_STATUS_OK(
        ret_sram_testutils_counter_get(kCounterInterrupt, &interrupt_count));
    uint32_t nmi_count = 0;
    CHECK_STATUS_OK(ret_sram_testutils_counter_get(kCounterNmi, &nmi_count));
    uint32_t exception_count = 0;
    CHECK_STATUS_OK(
        ret_sram_testutils_counter_get(kCounterException, &exception_count));

    LOG_INFO("Interrupt count %d", interrupt_count);
    LOG_INFO("NMI count %d", nmi_count);
    LOG_INFO("Exception count %d", exception_count);

    CHECK(interrupt_count > 0, "Expected at least one regular interrupt");
    // The NMI handler may execute multiple times during the corresponding
    // escalation phase since we do not clear/stop the escalation.
    CHECK(nmi_count > 0, "Expected at least one nmi");
    CHECK(exception_count > 0, "Expected at least one exception");

    // Check the alert handler cause is cleared.
    bool is_cause = true;
    CHECK_DIF_OK(dif_alert_handler_alert_is_cause(
        &alert_handler, kExpectedAlertNumber, &is_cause));
    CHECK(!is_cause);

    // Check the fault register is clear.
    rv_core_ibex_fault_checker(false);
    return true;
  } else {
    LOG_ERROR("Unexpected rst_info=0x%x", rst_info);
    return false;
  }

  return false;
}
