// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

use anyhow::Result;
use arrayvec::ArrayVec;
use clap::Parser;
use num_bigint_dig::BigUint;
use std::time::Duration;

use serde::Deserialize;
use serde_json::json;

use cryptotest_acvp::{
    AcvpIds, AcvpOpts, Fields, ResponseBuilder, hex, read_vectors, swap_byte_order,
};
use cryptotest_commands::commands::CryptotestCommand;
use cryptotest_commands::ecdh_commands::{
    CryptotestEcdhCoordinate, CryptotestEcdhCurve, CryptotestEcdhDeriveOutput,
    CryptotestEcdhKeygenDeriveOutput, CryptotestEcdhOperation, CryptotestEcdhPrivateKey,
};
use opentitanlib::app::TransportWrapper;
use opentitanlib::console::spi::SpiConsoleDevice;
use opentitanlib::execute_test;
use opentitanlib::test_utils::init::InitializeTest;
use opentitanlib::test_utils::rpc::{ConsoleRecv, ConsoleSend};
use opentitanlib::uart::console::UartConsole;
use p256::U256;
use p256::elliptic_curve::scalar::ScalarPrimitive as ScalarPrimitiveP256;
use p384::U384;
use p384::elliptic_curve::scalar::ScalarPrimitive as ScalarPrimitiveP384;

const ECDH_CMD_MAX_COORDINATE_BYTES_P256: usize = 32;
const ECDH_CMD_MAX_PRIVATE_KEY_BYTES_P256: usize = 32;
const ECDH_CMD_MAX_COORDINATE_BYTES_P384: usize = 48;
const ECDH_CMD_MAX_PRIVATE_KEY_BYTES_P384: usize = 48;

// These values were generated randomly for testing purposes.
// Each value must be less than the value n for its respective curve.
const RANDOM_MASK_P256: &str = "37c9e5b8e9e24402f2ec25a2eec87c1c531d67e38c18876d70aa50dd925265b1";
const RANDOM_MASK_P384: &str = "b80fee36252d2c38350ad1c00803e09c90f4c086e4cfeed78f164b20b100d5d45f16b678a40a64295438bbebc3e29b09";

// Curve orders for P-256 and P-384
const CURVE_ORDER_P256: &[u8] = b"ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551";
const CURVE_ORDER_P384: &[u8] = b"ffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf581a0db248b0a77aecec196accc52973";

#[derive(Debug, Parser)]
struct Opts {
    #[command(flatten)]
    init: InitializeTest,

    // Console receive timeout.
    #[arg(long, value_parser = humantime::parse_duration, default_value = "10s")]
    timeout: Duration,

    #[arg(long, num_args = 1..)]
    ecdh_json: Vec<String>,

    #[command(flatten)]
    acvp: AcvpOpts,
}

#[derive(Debug, Deserialize)]
struct EcdhTestCase {
    vendor: String,
    test_case_id: u64,
    #[serde(flatten)]
    acvp: AcvpIds,
    operation: String,
    curve: String,
    #[serde(default)]
    d: Vec<u8>,
    qx: Vec<u8>,
    qy: Vec<u8>,
    #[serde(default)]
    z: Vec<u8>,
    /// Absent where the outcome is the answer, as in ACVP AFT.
    #[serde(default)]
    result: Option<bool>,
}

/// Verifies a P-256 exchange from the device with the `p256::ecdh` crate.
fn p256_key_exchange_is_valid(
    px: &[u8],
    py: &[u8],
    qx: &[u8],
    qy: &[u8],
    d0: &[u8],
    d1: &[u8],
    z: &[u8],
) -> bool {
    let d = {
        let n = BigUint::parse_bytes(CURVE_ORDER_P256, 16).unwrap();
        let d = (BigUint::from_bytes_le(d0) + BigUint::from_bytes_le(d1)) % n;
        let mut d_bytes = d.to_bytes_le();
        d_bytes.resize(U256::BYTES, 0u8);
        p256::NonZeroScalar::new(p256::Scalar::from(
            ScalarPrimitiveP256::new(U256::from_le_slice(&d_bytes))
                .expect("Private key must be below field modulus"),
        ))
        .expect("Private key cannot be zero")
    };

    let p = p256::PublicKey::try_from(&p256::EncodedPoint::from_affine_coordinates(
        p256::FieldBytes::from_slice(&swap_byte_order(px)),
        p256::FieldBytes::from_slice(&swap_byte_order(py)),
        false,
    ))
    .expect("Invalid public key");

    let p_expected = p256::PublicKey::from_secret_scalar(&d);

    let q = p256::PublicKey::try_from(&p256::EncodedPoint::from_affine_coordinates(
        p256::FieldBytes::from_slice(&swap_byte_order(qx)),
        p256::FieldBytes::from_slice(&swap_byte_order(qy)),
        false,
    ))
    .expect("Invalid peer public key");

    let dh = p256::ecdh::diffie_hellman(d, p256::AffinePoint::from(q));
    let z_expected: Vec<u8> = dh.raw_secret_bytes().iter().cloned().rev().collect();

    p == p_expected && z == z_expected
}

/// Verifies a P-384 key exchange from the device with the `p384::ecdh` crate.
fn p384_key_exchange_is_valid(
    px: &[u8],
    py: &[u8],
    qx: &[u8],
    qy: &[u8],
    d0: &[u8],
    d1: &[u8],
    z: &[u8],
) -> bool {
    let d = {
        let n = BigUint::parse_bytes(CURVE_ORDER_P384, 16).unwrap();
        let d = (BigUint::from_bytes_le(d0) + BigUint::from_bytes_le(d1)) % n;
        let mut d_bytes = d.to_bytes_le();
        d_bytes.resize(U384::BYTES, 0u8);
        p384::NonZeroScalar::new(p384::Scalar::from(
            ScalarPrimitiveP384::new(U384::from_le_slice(&d_bytes))
                .expect("Private key must be below field modulus"),
        ))
        .expect("Private key cannot be zero")
    };

    let p = p384::PublicKey::try_from(&p384::EncodedPoint::from_affine_coordinates(
        p384::FieldBytes::from_slice(&swap_byte_order(px)),
        p384::FieldBytes::from_slice(&swap_byte_order(py)),
        false,
    ))
    .expect("Invalid public key");

    let p_expected = p384::PublicKey::from_secret_scalar(&d);

    let q = p384::PublicKey::try_from(&p384::EncodedPoint::from_affine_coordinates(
        p384::FieldBytes::from_slice(&swap_byte_order(qx)),
        p384::FieldBytes::from_slice(&swap_byte_order(qy)),
        false,
    ))
    .expect("Invalid peer public key");

    let dh = p384::ecdh::diffie_hellman(d, p384::AffinePoint::from(q));
    let z_expected: Vec<u8> = dh.raw_secret_bytes().iter().cloned().rev().collect();

    p == p_expected && z == z_expected
}

fn run_ecdh_testcase(
    test_case: &EcdhTestCase,
    opts: &Opts,
    spi_console: &SpiConsoleDevice,
    failures: &mut Vec<u64>,
    responses: &mut ResponseBuilder,
) -> Result<()> {
    log::info!(
        "vendor: {}, test case: {}",
        test_case.vendor,
        test_case.test_case_id
    );

    // Change byte slice parameters from big endian to little endian
    let mut d = BigUint::from_bytes_be(&test_case.d).to_bytes_le();
    let mut qx = BigUint::from_bytes_be(&test_case.qx).to_bytes_le();
    let mut qy = BigUint::from_bytes_be(&test_case.qy).to_bytes_le();

    CryptotestCommand::Ecdh.send(spi_console)?;

    let operation = match test_case.operation.as_str() {
        "derive" => CryptotestEcdhOperation::Derive,
        "keygen_derive" => CryptotestEcdhOperation::KeygenDerive,
        _ => panic!("Unsupported ECDH operation"),
    };
    operation.send(spi_console)?;

    let (curve, d0, d1) = match test_case.curve.as_str() {
        "p256" => {
            assert!(
                qx.len() <= ECDH_CMD_MAX_COORDINATE_BYTES_P256,
                "ECDH qx value was too long for curve p256 (got: {}, max: {})",
                qx.len(),
                ECDH_CMD_MAX_COORDINATE_BYTES_P256,
            );
            assert!(
                qy.len() <= ECDH_CMD_MAX_COORDINATE_BYTES_P256,
                "ECDH qy value was too long for curve p256 (got: {}, max: {})",
                qy.len(),
                ECDH_CMD_MAX_COORDINATE_BYTES_P256,
            );
            assert!(
                d.len() <= ECDH_CMD_MAX_PRIVATE_KEY_BYTES_P256,
                "ECDH private key was too long for curve p256 (got: {}, max: {})",
                d.len(),
                ECDH_CMD_MAX_PRIVATE_KEY_BYTES_P256,
            );
            // U256 is picky about having the full byte slice, so extend `qx`, `qy`, and `d` to be
            // the right size
            qx.resize(32, 0u8);
            qy.resize(32, 0u8);
            d.resize(32, 0u8);

            // Calculate masked private key
            let d = p256::Scalar::from(ScalarPrimitiveP256::new(U256::from_le_slice(&d)).unwrap());
            let d0 = p256::Scalar::from(
                ScalarPrimitiveP256::new(U256::from_be_hex(RANDOM_MASK_P256)).unwrap(),
            );
            // Automatically performs subtraction modulo the order (modulus) of P-256
            let d1 = d - d0;
            // Get big-endian encodings
            let mut d0_bytes = d0.to_bytes();
            let mut d1_bytes = d1.to_bytes();
            // Reverse to get little-endian encodings
            d0_bytes.reverse();
            d1_bytes.reverse();
            (
                CryptotestEcdhCurve::P256,
                d0_bytes.to_vec(),
                d1_bytes.to_vec(),
            )
        }
        "p384" => {
            assert!(
                qx.len() <= ECDH_CMD_MAX_COORDINATE_BYTES_P384,
                "ECDH qx value was too long for curve p384 (got: {}, max: {})",
                qx.len(),
                ECDH_CMD_MAX_COORDINATE_BYTES_P384,
            );
            assert!(
                qy.len() <= ECDH_CMD_MAX_COORDINATE_BYTES_P384,
                "ECDH qy value was too long for curve p384 (got: {}, max: {})",
                qy.len(),
                ECDH_CMD_MAX_COORDINATE_BYTES_P384,
            );
            assert!(
                d.len() <= ECDH_CMD_MAX_PRIVATE_KEY_BYTES_P384,
                "ECDH private key was too long for curve p384 (got: {}, max: {})",
                d.len(),
                ECDH_CMD_MAX_PRIVATE_KEY_BYTES_P384,
            );
            // U384 is picky about having the full byte slice, so extend `qx`, `qy`, and `d` to be
            // the right size
            qx.resize(48, 0u8);
            qy.resize(48, 0u8);
            d.resize(48, 0u8);

            // Calculate masked private key
            let d = p384::Scalar::from(ScalarPrimitiveP384::new(U384::from_le_slice(&d)).unwrap());
            let d0 = p384::Scalar::from(
                ScalarPrimitiveP384::new(U384::from_be_hex(RANDOM_MASK_P384)).unwrap(),
            );
            // Automatically performs subtraction modulo the order (modulus) of P-384
            let d1 = d - d0;
            // Get big-endian encodings
            let mut d0_bytes = d0.to_bytes();
            let mut d1_bytes = d1.to_bytes();
            // Reverse to get little-endian encodings
            d0_bytes.reverse();
            d1_bytes.reverse();
            (
                CryptotestEcdhCurve::P384,
                d0_bytes.to_vec(),
                d1_bytes.to_vec(),
            )
        }
        _ => panic!("Invalid ECDH curve name"),
    };

    curve.send(spi_console)?;

    // Sizes were checked already, so we can unwrap() transformations
    // to `ArrayVec`s.  We can inline the `ArrayVec` initialization
    // without providing a type hint because the sizes are enforced by
    // the ujson types.
    if operation == CryptotestEcdhOperation::Derive {
        CryptotestEcdhPrivateKey {
            d0: ArrayVec::try_from(d0.as_slice()).unwrap(),
            d0_len: d0.len(),
            d1: ArrayVec::try_from(d1.as_slice()).unwrap(),
            d1_len: d1.len(),
        }
        .send(spi_console)?;
    }

    CryptotestEcdhCoordinate {
        coordinate: ArrayVec::try_from(qx.as_slice()).unwrap(),
        coordinate_len: qx.len(),
    }
    .send(spi_console)?;

    CryptotestEcdhCoordinate {
        coordinate: ArrayVec::try_from(qy.as_slice()).unwrap(),
        coordinate_len: qy.len(),
    }
    .send(spi_console)?;

    let success = match operation {
        CryptotestEcdhOperation::Derive => {
            let ecdh_output =
                CryptotestEcdhDeriveOutput::recv(spi_console, opts.timeout, false, false)?;
            let z_len = ecdh_output.shared_secret_len;
            if z_len > ecdh_output.shared_secret.len() {
                panic!(
                    "ECDH returned shared secret was too long for device firmware configuration."
                );
            }
            let z = BigUint::from_bytes_le(&ecdh_output.shared_secret[..z_len]);
            let z_expected = BigUint::from_bytes_be(&test_case.z);
            let success = ecdh_output.ok != 0 && z == z_expected;
            if test_case.vendor == "acvp" {
                let mut fields = Fields::new();
                fields.insert("testPassed".to_string(), json!(success));
                responses.add(&test_case.acvp, test_case.test_case_id, fields);
            }
            success
        }
        CryptotestEcdhOperation::KeygenDerive => {
            let ecdh_output =
                CryptotestEcdhKeygenDeriveOutput::recv(spi_console, opts.timeout, false, false)?;
            let z_len = ecdh_output.shared_secret_len;
            if z_len > ecdh_output.shared_secret.len() {
                panic!(
                    "ECDH returned shared secret was too long for device firmware configuration."
                );
            }
            let z = &ecdh_output.shared_secret[..z_len];
            let px = &ecdh_output.px[..ecdh_output.px_len];
            let py = &ecdh_output.py[..ecdh_output.py_len];
            let d0 = &ecdh_output.d0[..ecdh_output.d0_len];
            let d1 = &ecdh_output.d1[..ecdh_output.d1_len];
            if test_case.vendor == "acvp" {
                let mut fields = Fields::new();
                fields.insert(
                    "ephemeralPublicIutX".to_string(),
                    json!(hex(&swap_byte_order(px))),
                );
                fields.insert(
                    "ephemeralPublicIutY".to_string(),
                    json!(hex(&swap_byte_order(py))),
                );
                fields.insert("z".to_string(), json!(hex(&swap_byte_order(z))));
                responses.add(&test_case.acvp, test_case.test_case_id, fields);
            }
            match curve {
                CryptotestEcdhCurve::P256 => {
                    p256_key_exchange_is_valid(px, py, &qx, &qy, d0, d1, z)
                }
                CryptotestEcdhCurve::P384 => {
                    p384_key_exchange_is_valid(px, py, &qx, &qy, d0, d1, z)
                }
                _ => unreachable!("Invalid value for ECDH curve"),
            }
        }
        _ => unreachable!("Invalid value for ECDH operation"),
    };

    if let Some(want) = test_case.result
        && want != success
    {
        log::info!(
            "FAILED test #{}: expected = {}, actual = {}",
            test_case.test_case_id,
            want,
            success
        );
        failures.push(test_case.test_case_id);
    }
    Ok(())
}

fn test_ecdh(opts: &Opts, transport: &TransportWrapper) -> Result<()> {
    let spi = transport.spi("BOOTSTRAP")?;
    let spi_console_device = SpiConsoleDevice::new(&*spi, None, /*ignore_frame_num=*/ false)?;
    let _ = UartConsole::wait_for(&spi_console_device, r"Running ", opts.timeout)?;

    let cases: Vec<EcdhTestCase> = read_vectors(opts.acvp.vectors(&opts.ecdh_json))?;

    let mut failures = vec![];
    let mut responses = ResponseBuilder::new();
    for (counter, case) in cases.iter().enumerate() {
        log::info!("Test counter: {}", counter + 1);
        run_ecdh_testcase(
            case,
            opts,
            &spi_console_device,
            &mut failures,
            &mut responses,
        )?;
    }
    assert_eq!(
        0,
        failures.len(),
        "Failed {} out of {} tests. Failed tests: {:?}",
        failures.len(),
        cases.len(),
        failures,
    );
    responses.finish(&opts.acvp)
}

fn main() -> Result<()> {
    let opts = Opts::parse();
    opts.init.init_logging();

    let transport = opts.init.init_target()?;
    execute_test!(test_ecdh, &opts, &transport);
    Ok(())
}
