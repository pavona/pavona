// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/crypto/drivers/aes.h"

#include "hw/top/dt/aes.h"
#include "sw/device/lib/base/abs_mmio.h"
#include "sw/device/lib/base/bitfield.h"
#include "sw/device/lib/base/hardened.h"
#include "sw/device/lib/base/hardened_memory.h"
#include "sw/device/lib/base/macros.h"
#include "sw/device/lib/base/memory.h"
#include "sw/device/lib/crypto/drivers/entropy.h"
#include "sw/device/lib/crypto/drivers/rv_core_ibex.h"
#include "sw/device/lib/crypto/impl/status.h"

#include "hw/top/aes_regs.h"  // Generated.

// Module ID for status codes.
#define MODULE_ID MAKE_MODULE_ID('d', 'a', 'e')

static const dt_aes_t kAesDt = kDtAes;

static inline uint32_t aes_base(void) {
  return dt_aes_primary_reg_block(kAesDt);
}

enum {
  kAesKeyWordLen128 = 128 / (sizeof(uint32_t) * 8),
  kAesKeyWordLen192 = 192 / (sizeof(uint32_t) * 8),
  kAesKeyWordLen256 = 256 / (sizeof(uint32_t) * 8),
  kAesKeyWordLenMax = kAesKeyWordLen256,
};

/**
 * Reset `AES_CTRL_SHADOWED` to its safe manual-operation state.
 * Before calling this function, ensure AES is idle. Also wait for idle
 * after calling this function before using the AES block.
 */
static void aes_ctrl_reset(void) {
  // Read `AES_CTRL_SHADOWED` first to clear the shadow register write phase.
  (void)abs_mmio_read32(aes_base() + AES_CTRL_SHADOWED_REG_OFFSET);
  uint32_t ctrl_reg =
      bitfield_bit32_write(AES_CTRL_SHADOWED_REG_RESVAL,
                           AES_CTRL_SHADOWED_MANUAL_OPERATION_BIT, true);
  abs_mmio_write32_shadowed(aes_base() + AES_CTRL_SHADOWED_REG_OFFSET,
                            ctrl_reg);
}

/**
 * Drain any stalled output and wait for the AES control FSM to become idle.
 */
OT_WARN_UNUSED_RESULT
static status_t aes_ensure_idle(void) {
  uint32_t reg = abs_mmio_read32(aes_base() + AES_STATUS_REG_OFFSET);
  while (!bitfield_bit32_read(reg, AES_STATUS_IDLE_BIT)) {
    if (bitfield_bit32_read(reg, AES_STATUS_ALERT_FATAL_FAULT_BIT)) {
      return OTCRYPTO_FATAL_ERR;
    }
    if (bitfield_bit32_read(reg, AES_STATUS_STALL_BIT)) {
      for (size_t i = 0; i < AES_PARAM_NUM_REGS_DATA; ++i) {
        (void)abs_mmio_read32(aes_base() + AES_DATA_OUT_0_REG_OFFSET +
                              (uint32_t)(i * sizeof(uint32_t)));
      }
    }
    reg = abs_mmio_read32(aes_base() + AES_STATUS_REG_OFFSET);
  }
  return OTCRYPTO_OK;
}

/**
 * Spins until the AES hardware reports a specific status bit.
 */
OT_WARN_UNUSED_RESULT
static status_t spin_until(uint32_t bit) {
  while (true) {
    uint32_t reg = abs_mmio_read32(aes_base() + AES_STATUS_REG_OFFSET);
    if (bitfield_bit32_read(reg, AES_STATUS_ALERT_FATAL_FAULT_BIT)) {
      return OTCRYPTO_FATAL_ERR;
    }
    if (bitfield_bit32_read(reg, AES_STATUS_ALERT_RECOV_CTRL_UPDATE_ERR_BIT)) {
      HARDENED_TRY(aes_ensure_idle());
      aes_ctrl_reset();
      return OTCRYPTO_RECOV_ERR;
    }
    if (bitfield_bit32_read(reg, bit)) {
      return OTCRYPTO_OK;
    }
  }
}

/**
 * Write the key to the AES hardware block.
 *
 * If the key is sideloaded, this is a no-op.
 *
 * Consumes randomness; the caller must ensure the entropy complex is up.
 *
 * @param key AES key.
 * @return result, OK or error.
 */
OT_WARN_UNUSED_RESULT
static status_t aes_write_key(aes_key_t key) {
  if (launder32(key.sideload) != kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key.sideload, kHardenedBoolTrue);
    // Nothing to be done; key must be separately loaded from keymgr.
    return OTCRYPTO_OK;
  }
  HARDENED_CHECK_EQ(key.sideload, kHardenedBoolFalse);

  uint32_t share0 = aes_base() + AES_KEY_SHARE0_0_REG_OFFSET;
  uint32_t share1 = aes_base() + AES_KEY_SHARE1_0_REG_OFFSET;

  hardened_mmio_write(share0, key.key_shares[0], key.key_len);
  hardened_mmio_write(share1, key.key_shares[1], key.key_len);

  // Write random words to remaining key registers.
  size_t i = key.key_len;
  for (; i < kAesKeyWordLenMax; i++) {
    abs_mmio_write32(share0 + (uint32_t)(i * sizeof(uint32_t)),
                     ibex_rnd32_read());
    abs_mmio_write32(share1 + (uint32_t)(i * sizeof(uint32_t)),
                     ibex_rnd32_read());
  }
  HARDENED_CHECK_EQ(i, kAesKeyWordLenMax);

  return spin_until(AES_STATUS_IDLE_BIT);
}

/**
 * Compute the ctrl register value for the given parameters.
 *
 * @param key AES key.
 * @param encrypt True for encryption, false for decryption.
 * @param[out] ctrl_reg Computed control register value.
 * @return result, OK or error.
 */
OT_WARN_UNUSED_RESULT
static status_t compute_ctrl_reg(aes_key_t key, hardened_bool_t encrypt,
                                 uint32_t *ctrl_reg) {
  *ctrl_reg = AES_CTRL_SHADOWED_REG_RESVAL;

  // Set the operation (encrypt or decrypt).
  switch (launder32(encrypt)) {
    case kHardenedBoolTrue:
      HARDENED_CHECK_EQ(encrypt, kHardenedBoolTrue);
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_OPERATION_FIELD,
                                 AES_CTRL_SHADOWED_OPERATION_VALUE_AES_ENC);
      break;
    case kHardenedBoolFalse:
      HARDENED_CHECK_EQ(encrypt, kHardenedBoolFalse);
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_OPERATION_FIELD,
                                 AES_CTRL_SHADOWED_OPERATION_VALUE_AES_DEC);
      break;
    default:
      // Invalid value.
      return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(bitfield_field32_read(launder32(*ctrl_reg),
                                          AES_CTRL_SHADOWED_OPERATION_FIELD),
                    launder32(encrypt) == kHardenedBoolTrue
                        ? AES_CTRL_SHADOWED_OPERATION_VALUE_AES_ENC
                        : AES_CTRL_SHADOWED_OPERATION_VALUE_AES_DEC);

  // Indicate whether the key will be sideloaded.
  switch (launder32(key.sideload)) {
    case kHardenedBoolTrue:
      HARDENED_CHECK_EQ(key.sideload, kHardenedBoolTrue);
      *ctrl_reg =
          bitfield_bit32_write(*ctrl_reg, AES_CTRL_SHADOWED_SIDELOAD_BIT, true);
      break;
    case kHardenedBoolFalse:
      HARDENED_CHECK_EQ(key.sideload, kHardenedBoolFalse);
      *ctrl_reg = bitfield_bit32_write(*ctrl_reg,
                                       AES_CTRL_SHADOWED_SIDELOAD_BIT, false);
      break;
    default:
      // Invalid value.
      return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(
      bitfield_bit32_read(launder32(*ctrl_reg), AES_CTRL_SHADOWED_SIDELOAD_BIT),
      launder32(key.sideload) == kHardenedBoolTrue);

  // Translate the cipher mode to the hardware-encoding value and write the
  // control reg field.
  aes_cipher_mode_t mode_written;
  uint32_t mode_value_written;
  switch (launder32(key.mode)) {
    case kAesCipherModeEcb:
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_MODE_FIELD,
                                 AES_CTRL_SHADOWED_MODE_VALUE_AES_ECB);
      mode_written = launder32(kAesCipherModeEcb);
      mode_value_written = launder32(AES_CTRL_SHADOWED_MODE_VALUE_AES_ECB);
      break;
    case kAesCipherModeCbc:
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_MODE_FIELD,
                                 AES_CTRL_SHADOWED_MODE_VALUE_AES_CBC);
      mode_written = launder32(kAesCipherModeCbc);
      mode_value_written = launder32(AES_CTRL_SHADOWED_MODE_VALUE_AES_CBC);
      break;
    case kAesCipherModeCfb:
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_MODE_FIELD,
                                 AES_CTRL_SHADOWED_MODE_VALUE_AES_CFB);
      mode_written = launder32(kAesCipherModeCfb);
      mode_value_written = launder32(AES_CTRL_SHADOWED_MODE_VALUE_AES_CFB);
      break;
    case kAesCipherModeOfb:
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_MODE_FIELD,
                                 AES_CTRL_SHADOWED_MODE_VALUE_AES_OFB);
      mode_written = launder32(kAesCipherModeOfb);
      mode_value_written = launder32(AES_CTRL_SHADOWED_MODE_VALUE_AES_OFB);
      break;
    case kAesCipherModeCtr:
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_MODE_FIELD,
                                 AES_CTRL_SHADOWED_MODE_VALUE_AES_CTR);
      mode_written = launder32(kAesCipherModeCtr);
      mode_value_written = launder32(AES_CTRL_SHADOWED_MODE_VALUE_AES_CTR);
      break;
    default:
      // Invalid value.
      return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(mode_written, key.mode);
  HARDENED_CHECK_EQ(
      bitfield_field32_read(launder32(*ctrl_reg), AES_CTRL_SHADOWED_MODE_FIELD),
      mode_value_written);

  // Translate the key length to the hardware-encoding value and write the
  // control reg field.
  uint32_t len_written;
  uint32_t len_value_written;
  switch (launderw(key.key_len)) {
    case kAesKeyWordLen128:
      HARDENED_CHECK_EQ(key.key_len, kAesKeyWordLen128);
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_KEY_LEN_FIELD,
                                 AES_CTRL_SHADOWED_KEY_LEN_VALUE_AES_128);
      len_written = launder32(kAesKeyWordLen128);
      len_value_written = launder32(AES_CTRL_SHADOWED_KEY_LEN_VALUE_AES_128);
      break;
    case kAesKeyWordLen192:
      HARDENED_CHECK_EQ(key.key_len, kAesKeyWordLen192);
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_KEY_LEN_FIELD,
                                 AES_CTRL_SHADOWED_KEY_LEN_VALUE_AES_192);
      len_written = launder32(kAesKeyWordLen192);
      len_value_written = launder32(AES_CTRL_SHADOWED_KEY_LEN_VALUE_AES_192);
      break;
    case kAesKeyWordLen256:
      HARDENED_CHECK_EQ(key.key_len, kAesKeyWordLen256);
      *ctrl_reg =
          bitfield_field32_write(*ctrl_reg, AES_CTRL_SHADOWED_KEY_LEN_FIELD,
                                 AES_CTRL_SHADOWED_KEY_LEN_VALUE_AES_256);
      len_written = launder32(kAesKeyWordLen256);
      len_value_written = launder32(AES_CTRL_SHADOWED_KEY_LEN_VALUE_AES_256);
      break;
    default:
      // Invalid value.
      return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(len_written, key.key_len);
  HARDENED_CHECK_EQ(bitfield_field32_read(launder32(*ctrl_reg),
                                          AES_CTRL_SHADOWED_KEY_LEN_FIELD),
                    len_value_written);

  // Never enable manual operation.
  *ctrl_reg = bitfield_bit32_write(
      *ctrl_reg, AES_CTRL_SHADOWED_MANUAL_OPERATION_BIT, false);

  // Always set the PRNG reseed rate to once per 64 blocks.
  *ctrl_reg = bitfield_field32_write(
      *ctrl_reg, AES_CTRL_SHADOWED_PRNG_RESEED_RATE_FIELD,
      AES_CTRL_SHADOWED_PRNG_RESEED_RATE_VALUE_PER_64);

  return OTCRYPTO_OK;
}

status_t aes_verify_ctrl_reg(aes_key_t key, hardened_bool_t encrypt) {
  uint32_t ctrl_reg;

  HARDENED_TRY(compute_ctrl_reg(key, encrypt, &ctrl_reg));
  HARDENED_CHECK_EQ(abs_mmio_read32(aes_base() + AES_CTRL_SHADOWED_REG_OFFSET),
                    launder32(ctrl_reg));

  return OTCRYPTO_OK;
}

status_t aes_verify_ctrl_aux_reg(void) {
  // This has not been configured, so it is at its reset state.
  uint32_t ctrl_aux_reg = 0x1;

  HARDENED_CHECK_EQ(
      abs_mmio_read32(aes_base() + AES_CTRL_AUX_SHADOWED_REG_OFFSET),
      launder32(ctrl_aux_reg));

  return OTCRYPTO_OK;
}

/**
 * Configure the AES block and write the key and IV if applicable.
 *
 * @param key AES key.
 * @param iv IV to use (ignored if the mode does not require an IV).
 * @param encrypt True for encryption, false for decryption.
 * @return result, OK or error.
 */
OT_WARN_UNUSED_RESULT
static status_t aes_begin(aes_key_t key, const aes_block_t *iv,
                          hardened_bool_t encrypt) {
  // Ensure the entropy complex is in an appropriate state. The AES block seeds
  // its PRNG from EDN for masking every time a new key is provided.
  HARDENED_TRY(entropy_complex_check());

  // Wait for the AES block to be idle.
  HARDENED_TRY(spin_until(AES_STATUS_IDLE_BIT));

  uint32_t ctrl_reg;

  HARDENED_TRY(compute_ctrl_reg(key, encrypt, &ctrl_reg));

  abs_mmio_write32_shadowed(aes_base() + AES_CTRL_SHADOWED_REG_OFFSET,
                            launder32(ctrl_reg));
  HARDENED_TRY(spin_until(AES_STATUS_IDLE_BIT));

  // Write the key (if it is not sideloaded).
  HARDENED_TRY(aes_write_key(key));

  // All modes except ECB need to set an IV.
  if (key.mode != launder32(kAesCipherModeEcb)) {
    HARDENED_CHECK_NE(key.mode, kAesCipherModeEcb);
    uint32_t iv_offset = aes_base() + AES_IV_0_REG_OFFSET;
    for (size_t i = 0; i < ARRAYSIZE(iv->data); ++i) {
      abs_mmio_write32(iv_offset + (uint32_t)(i * sizeof(uint32_t)),
                       iv->data[i]);
    }
  }

  // Read back the AES configuration and compare to the expected configuration.
  HARDENED_CHECK_EQ(abs_mmio_read32(aes_base() + AES_CTRL_SHADOWED_REG_OFFSET),
                    launder32(ctrl_reg));

  // Check that AES is ready to receive input data.
  uint32_t status = abs_mmio_read32(aes_base() + AES_STATUS_REG_OFFSET);
  if (!bitfield_bit32_read(launder32(status), AES_STATUS_INPUT_READY_BIT)) {
    return OTCRYPTO_RECOV_ERR;
  }
  uint32_t status_check = abs_mmio_read32(aes_base() + AES_STATUS_REG_OFFSET);
  HARDENED_CHECK_EQ(
      bitfield_bit32_read(status_check, AES_STATUS_INPUT_READY_BIT), true);
  HARDENED_CHECK_EQ(
      bitfield_bit32_read(status_check,
                          AES_STATUS_ALERT_RECOV_CTRL_UPDATE_ERR_BIT),
      false);
  HARDENED_CHECK_EQ(
      bitfield_bit32_read(status_check, AES_STATUS_ALERT_FATAL_FAULT_BIT),
      false);

  return OTCRYPTO_OK;
}

status_t aes_encrypt_begin(const aes_key_t key, const aes_block_t *iv) {
  return aes_begin(key, iv, kHardenedBoolTrue);
}

status_t aes_decrypt_begin(const aes_key_t key, const aes_block_t *iv) {
  return aes_begin(key, iv, kHardenedBoolFalse);
}

status_t aes_update(aes_block_t *dest, const aes_block_t *src) {
  if (dest != NULL) {
    // Check that either the output is valid or AES is busy, to avoid spinning
    // forever if the user passes a non-null `dest` when there is no output
    // pending.
    uint32_t reg = abs_mmio_read32(aes_base() + AES_STATUS_REG_OFFSET);
    if (bitfield_bit32_read(reg, AES_STATUS_IDLE_BIT) &&
        !bitfield_bit32_read(reg, AES_STATUS_OUTPUT_VALID_BIT)) {
      return OTCRYPTO_RECOV_ERR;
    }

    HARDENED_TRY(spin_until(AES_STATUS_OUTPUT_VALID_BIT));

    uint32_t offset = aes_base() + AES_DATA_OUT_0_REG_OFFSET;
    hardened_mmio_read(dest->data, offset, ARRAYSIZE(dest->data));
  }

  if (src != NULL) {
    HARDENED_TRY(spin_until(AES_STATUS_INPUT_READY_BIT));

    uint32_t offset = aes_base() + AES_DATA_IN_0_REG_OFFSET;
    hardened_mmio_write(offset, src->data, ARRAYSIZE(src->data));
  }

  return OTCRYPTO_OK;
}

status_t aes_end(aes_block_t *iv) {
  // Wait for the AES block to be idle before reading the final IV and/or
  // updating the control register.
  HARDENED_TRY(spin_until(AES_STATUS_IDLE_BIT));

  if (iv != NULL) {
    // Read back the current IV from the hardware.
    uint32_t iv_offset = aes_base() + AES_IV_0_REG_OFFSET;
    for (size_t i = 0; i < ARRAYSIZE(iv->data); ++i) {
      iv->data[i] =
          abs_mmio_read32(iv_offset + (uint32_t)(i * sizeof(uint32_t)));
    }
  }

  // Update the control register. This may clear the key, IV and input data
  // registers.
  aes_ctrl_reset();

  return spin_until(AES_STATUS_IDLE_BIT);
}

status_t aes_clear(void) {
  // Drain any stalled output and wait for idle.
  // When idle, aes_ctrl_reset is allowed to write to the control register.
  // aes_ensure_idle only fails on a fatal fault, which locks AES until reset.
  HARDENED_TRY(aes_ensure_idle());

  // Reset the control register to its safe manual-operation state.
  aes_ctrl_reset();

  // After the control register write, wait for idle again. On a control update
  // error, spin_until writes the control register and returns an error without
  // waiting for idle again.
  status_t reset_result = spin_until(AES_STATUS_IDLE_BIT);

  // The clear trigger write below requires AES to be idle, so wait for idle.
  status_t idle_result = aes_ensure_idle();

  // Clear the key, IV and data registers.
  // Write the trigger even after a reset error.
  uint32_t trigger_reg = 0;
  trigger_reg = bitfield_bit32_write(
      trigger_reg, AES_TRIGGER_KEY_IV_DATA_IN_CLEAR_BIT, true);
  trigger_reg =
      bitfield_bit32_write(trigger_reg, AES_TRIGGER_DATA_OUT_CLEAR_BIT, true);
  abs_mmio_write32(aes_base() + AES_TRIGGER_REG_OFFSET, trigger_reg);

  // Wait for the clear to finish.
  status_t clear_result = spin_until(AES_STATUS_IDLE_BIT);

  // Return the first error.
  HARDENED_TRY(reset_result);
  HARDENED_TRY(idle_result);
  return clear_result;
}
