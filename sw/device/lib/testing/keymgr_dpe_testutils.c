// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/testing/keymgr_dpe_testutils.h"

#include "hw/top/dt/keymgr_dpe.h"
#include "hw/top/dt/otp_ctrl.h"
#include "hw/top/dt/rstmgr.h"
#include "sw/device/lib/arch/boot_stage.h"
#include "sw/device/lib/dif/dif_keymgr_dpe.h"
#include "sw/device/lib/dif/dif_otp_ctrl.h"
#include "sw/device/lib/dif/dif_rstmgr.h"
#include "sw/device/lib/runtime/ibex.h"
#include "sw/device/lib/runtime/log.h"
#include "sw/device/lib/testing/otp_ctrl_testutils.h"
#include "sw/device/lib/testing/rstmgr_testutils.h"
#include "sw/device/lib/testing/test_framework/check.h"
#include "sw/device/silicon_creator/lib/base/chip.h"
#include "sw/device/silicon_creator/lib/base/sec_mmio.h"
#include "sw/device/silicon_creator/lib/drivers/kmac.h"

#ifdef OPENTITAN_IS_EGRET
#include "sw/device/lib/testing/flash_ctrl_testutils.h"
#endif

static bool check_lock_otp_partitions(const dif_otp_ctrl_t *otp,
                                      otp_partition_t partition) {
  bool is_computed;
  CHECK_DIF_OK(dif_otp_ctrl_is_digest_computed(otp, partition, &is_computed));
  if (is_computed) {
    uint64_t digest;
    CHECK_DIF_OK(dif_otp_ctrl_get_digest(otp, partition, &digest));
    LOG_INFO("OTP partition locked. Digest: %x-%x", ((uint32_t *)&digest)[0],
             ((uint32_t *)&digest)[1]);
    return false;
  }
  CHECK_STATUS_OK(otp_ctrl_testutils_lock_partition(otp, partition, 0));
  return true;
}

#ifdef OPENTITAN_IS_EGRET

enum {
  /** Flash Secret partition ID. */
  kFlashInfoPartitionId = 0,

  /** Secret partition flash bank ID. */
  kFlashInfoBankId = 0,

  /** Creator Secret flash info page ID. */
  kFlashInfoPageIdCreatorSecret = 1,

  /** Owner Secret flash info page ID. */
  kFlashInfoPageIdOwnerSecret = 2,
};

OT_WARN_UNUSED_RESULT
static status_t write_info_page(dif_flash_ctrl_state_t *flash, uint32_t page_id,
                                const keymgr_dpe_testutils_secret_t *data,
                                bool scramble) {
  uint32_t address = 0;
  if (scramble) {
    TRY(flash_ctrl_testutils_info_region_scrambled_setup(
        flash, page_id, kFlashInfoBankId, kFlashInfoPartitionId, &address));
  } else {
    TRY(flash_ctrl_testutils_info_region_setup(
        flash, page_id, kFlashInfoBankId, kFlashInfoPartitionId, &address));
  }

  TRY(flash_ctrl_testutils_erase_and_write_page(
      flash, address, kFlashInfoPartitionId, data->value,
      kDifFlashCtrlPartitionTypeInfo, ARRAYSIZE(data->value)));

  keymgr_dpe_testutils_secret_t readback_data;
  TRY(flash_ctrl_testutils_read(
      flash, address, kFlashInfoPartitionId, readback_data.value,
      kDifFlashCtrlPartitionTypeInfo, ARRAYSIZE(readback_data.value), 0));
  TRY_CHECK(memcmp(data->value, readback_data.value, sizeof(data->value)) == 0);
  return OK_STATUS();
}

status_t keymgr_dpe_testutils_flash_init(
    dif_flash_ctrl_state_t *flash,
    const keymgr_dpe_testutils_secret_t *creator_secret,
    const keymgr_dpe_testutils_secret_t *owner_secret) {
  // Initialize flash secrets.
  if (creator_secret) {
    TRY(write_info_page(flash, kFlashInfoPageIdCreatorSecret, creator_secret,
                        /*scramble=*/true));
  }
  TRY(write_info_page(flash, kFlashInfoPageIdOwnerSecret, owner_secret,
                      /*scramble=*/true));
  return OK_STATUS();
}
#endif

status_t keymgr_dpe_testutils_startup(dif_keymgr_dpe_t *keymgr_dpe,
                                      uint32_t slot_dst_sel) {
  dif_rstmgr_t rstmgr;
  TRY(dif_rstmgr_init_from_dt(kDtRstmgrAon, &rstmgr));

  dif_otp_ctrl_t otp;
  TRY(dif_otp_ctrl_init_from_dt(kDtOtpCtrl, &otp));
  bool needs_reset = check_lock_otp_partitions(&otp, kOtpPartitionSecret2);
  needs_reset =
      needs_reset | check_lock_otp_partitions(&otp, kOtpPartitionSecret3);
  if (needs_reset) {
    // Reboot device.
    rstmgr_testutils_reason_clear();
    LOG_INFO(
        "Locked SECRET2 and SECRET3 partitions. Triggering software reset");
    TRY(dif_rstmgr_software_device_reset(&rstmgr));

    // Wait here until device reset.
    wait_for_interrupt();

  } else {
    sec_mmio_init();
    kmac_keymgr_configure();

    LOG_INFO("Actuate keymgr_dpe and perform test.");

    // Initialize keymgr_dpe context.
    TRY(dif_keymgr_dpe_init_from_dt(kDtKeymgrDpe, keymgr_dpe));

    // Advance to Initialized state.
    TRY(keymgr_dpe_testutils_check_state(keymgr_dpe, kDifKeymgrDpeStateReset));
    TRY(dif_keymgr_dpe_initialize(keymgr_dpe, slot_dst_sel));
    TRY(keymgr_dpe_testutils_wait_for_operation_done(keymgr_dpe));
    TRY(keymgr_dpe_testutils_check_state(keymgr_dpe,
                                         kDifKeymgrDpeStateAvailable));
    LOG_INFO("OTP root secret is latched.");
  }
  return OK_STATUS();
}

status_t keymgr_dpe_testutils_initialize(dif_keymgr_dpe_t *keymgr_dpe) {
  // Initialize keymgr and advance to OTPRootKey state.
  TRY(keymgr_dpe_testutils_startup(keymgr_dpe, 0));
  LOG_INFO("Keymgr entered OTPRootKey State");
  // Advance to CreatorRootKey (UDS) state and check that the state is correct.
  // The sim_dv testbench expects this state.
  TRY(keymgr_dpe_testutils_advance_state(keymgr_dpe, &kCreatorParams));
  // Generate identity at CreatorRootKey (to follow same sequence and reuse
  // chip_sw_keymgr_dpe_key_derivation_vseq.sv).
  dif_keymgr_dpe_generate_params_t gen_params = {
      .key_dest = kDifKeymgrDpeKeyDestNone,
      .slot_src_sel = 0,
  };
  dif_keymgr_dpe_output_t output;
  TRY(keymgr_dpe_testutils_generate(keymgr_dpe, &gen_params, &output));
  LOG_INFO("Keymgr generated identity at CreatorRootKey State");

  // Advance to OwnerIntermediateKey state and check that the state is correct.
  // The sim_dv testbench expects this state.
  TRY(keymgr_dpe_testutils_advance_state(keymgr_dpe, &kOwnerIntParams));
  LOG_INFO("Keymgr entered OwnerIntKey State");
  if (kBootStage == kBootStageOwner) {
    // If this is a silicon owner stage test (i.e. not sim_dv testbench),
    // advance to OwnerRootKey state and check that the key manager is
    // available.
    TRY(keymgr_dpe_testutils_advance_state(keymgr_dpe, &kOwnerRootKeyParams));
  }
  TRY(keymgr_dpe_testutils_check_state(keymgr_dpe,
                                       kDifKeymgrDpeStateAvailable));
  return OK_STATUS();
}

status_t keymgr_dpe_testutils_advance_state(
    const dif_keymgr_dpe_t *keymgr_dpe,
    const dif_keymgr_dpe_advance_params_t *params) {
  TRY(dif_keymgr_dpe_advance_state(keymgr_dpe, params));
  return keymgr_dpe_testutils_wait_for_operation_done(keymgr_dpe);
}

status_t keymgr_dpe_testutils_erase_slot(
    const dif_keymgr_dpe_t *keymgr_dpe,
    const dif_keymgr_dpe_erase_params_t *params) {
  TRY(dif_keymgr_dpe_erase_slot(keymgr_dpe, params));
  return keymgr_dpe_testutils_wait_for_operation_done(keymgr_dpe);
}

status_t keymgr_dpe_testutils_generate(
    const dif_keymgr_dpe_t *keymgr_dpe,
    const dif_keymgr_dpe_generate_params_t *params,
    dif_keymgr_dpe_output_t *key) {
  TRY(dif_keymgr_dpe_generate(keymgr_dpe, params));
  TRY(keymgr_dpe_testutils_wait_for_operation_done(keymgr_dpe));
  TRY(dif_keymgr_dpe_read_output(keymgr_dpe, key));
  return OK_STATUS();
}

status_t keymgr_dpe_testutils_check_state(
    const dif_keymgr_dpe_t *keymgr_dpe,
    const dif_keymgr_dpe_state_t exp_state) {
  dif_keymgr_dpe_state_t act_state;
  TRY(dif_keymgr_dpe_get_state(keymgr_dpe, &act_state));
  TRY_CHECK(act_state == exp_state,
            "KeymgrDPE in unexpected state: %x, expected to be %x", act_state,
            exp_state);
  return OK_STATUS();
}

status_t keymgr_dpe_testutils_max_key_version_get(
    const dif_keymgr_dpe_t *keymgr_dpe, uint32_t *max_key_version) {
  TRY(dif_keymgr_dpe_read_max_key_version(keymgr_dpe, max_key_version));
  return OK_STATUS();
}

status_t keymgr_dpe_testutils_wait_for_operation_done(
    const dif_keymgr_dpe_t *keymgr_dpe) {
  dif_keymgr_dpe_status_codes_t status;
  do {
    TRY(dif_keymgr_dpe_get_status_codes(keymgr_dpe, &status));
  } while (status == 0);
  TRY_CHECK(status == kDifKeymgrDpeStatusCodeIdle, "Unexpected status: %x",
            status);
  return OK_STATUS();
}
