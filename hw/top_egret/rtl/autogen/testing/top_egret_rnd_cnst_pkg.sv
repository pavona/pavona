// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0
//
// ------------------- W A R N I N G: A U T O - G E N E R A T E D   C O D E !! -------------------//
// PLEASE DO NOT HAND-EDIT THIS FILE. IT HAS BEEN AUTO-GENERATED WITH THE FOLLOWING COMMAND:
//
// util/gen_top_sv.py --completecfg hw/top_egret/data/autogen/top_egret.gen.hjson
//                    --seedcfg hw/top_egret/data/autogen/top_egret.secrets.testing.gen.hjson
//
// File is generated based on the following seed configuration:
//   hw/top_egret/data/autogen/top_egret.secrets.testing.gen.hjson


package top_egret_rnd_cnst_pkg;

  ////////////////////////////////////////////
  // otp_ctrl
  ////////////////////////////////////////////
  // Compile-time random bits for initial LFSR seed
  parameter otp_ctrl_top_specific_pkg::lfsr_seed_t RndCnstOtpCtrlLfsrSeed = {
    40'hF6_037B9DAC
  };

  // Compile-time random permutation for LFSR output
  parameter otp_ctrl_top_specific_pkg::lfsr_perm_t RndCnstOtpCtrlLfsrPerm = {
    240'h10B0_5D9626E4_29098369_F31820E9_DC54D657_19E4A114_20163C95_13447823
  };

  // Compile-time random permutation for scrambling key/nonce register reset value
  parameter otp_ctrl_top_specific_pkg::scrmbl_key_init_t RndCnstOtpCtrlScrmblKeyInit = {
    256'h7EDA8614_0651AC88_EB62E834_AA3425C6_20C68CE2_0120A0D9_5CE4EE55_B032C07A
  };

  // Compile-time scrambling key
  parameter otp_ctrl_top_specific_pkg::key_t RndCnstOtpCtrlScrmblKey0 = {
    128'h008E023B_1E052DAC_1E0FCEBE_AC537EDC
  };

  // Compile-time scrambling key
  parameter otp_ctrl_top_specific_pkg::key_t RndCnstOtpCtrlScrmblKey1 = {
    128'h7848DA13_345040C2_95FCBD76_684E7170
  };

  // Compile-time scrambling key
  parameter otp_ctrl_top_specific_pkg::key_t RndCnstOtpCtrlScrmblKey2 = {
    128'h57AF0328_8E6C3C38_3A73E698_950BFAB6
  };

  // Compile-time digest const
  parameter otp_ctrl_top_specific_pkg::digest_const_t RndCnstOtpCtrlDigestConst0 = {
    128'hEA1EA059_DC5C584C_99E3E946_397824F3
  };

  // Compile-time digest const
  parameter otp_ctrl_top_specific_pkg::digest_const_t RndCnstOtpCtrlDigestConst1 = {
    128'hC0A5A56F_968FD7E9_8071EF1B_FF0C99F0
  };

  // Compile-time digest const
  parameter otp_ctrl_top_specific_pkg::digest_const_t RndCnstOtpCtrlDigestConst2 = {
    128'hC02ABD64_5FC814BC_BC1CFCFF_9F3E4CD4
  };

  // Compile-time digest const
  parameter otp_ctrl_top_specific_pkg::digest_const_t RndCnstOtpCtrlDigestConst3 = {
    128'h2214D762_08E9943A_43242540_D2120889
  };

  // Compile-time digest initial vector
  parameter otp_ctrl_top_specific_pkg::digest_iv_t RndCnstOtpCtrlDigestIV0 = {
    64'h9ACF416A_D5455D1D
  };

  // Compile-time digest initial vector
  parameter otp_ctrl_top_specific_pkg::digest_iv_t RndCnstOtpCtrlDigestIV1 = {
    64'h74E7B5C1_5957663A
  };

  // Compile-time digest initial vector
  parameter otp_ctrl_top_specific_pkg::digest_iv_t RndCnstOtpCtrlDigestIV2 = {
    64'h7A827E95_A7385B32
  };

  // Compile-time digest initial vector
  parameter otp_ctrl_top_specific_pkg::digest_iv_t RndCnstOtpCtrlDigestIV3 = {
    64'hFE6728D0_D0879EC6
  };

  // OTP invalid partition default for buffered partitions
  parameter logic [16383:0] RndCnstOtpCtrlPartInvDefault = {
    704'({
      320'h67BAA00A00025E7FC9BD14102DC30C29978A4C70C8DA26CB202F5F59A412A3392B9403C190120BB3,
      384'h6619E1BBA8167005EE5B59B17EF420135EB6A7B2688A16B1C05693E7E037958183C9545358D14AAED1FCF0E1EDCB0316
    }),
    704'({
      64'h6FD5443C2CB8B75A,
      256'h85CE6F2736649780ACF49BFADF4C4CEF4A487A070E2D41C244CB7240CEE69DF7,
      256'h628838F651B4B5E1188FD88EB8AEB542CC2B9D5A79CA02E338758DD6DE796804,
      128'hFBC75FA47FD1EE356B0EE77C01530CB2
    }),
    704'({
      64'h495CA878EB297504,
      128'h66316FA6C7A2CFE54B57B94CCDB5B701,
      256'h5E895532DB9EF56A3F39ACCE8428CD2F10A9BD8A9D3ADE48339BAB0E6739719D,
      256'hFC60FDA3EC7167EDF9CE31192D35CFE634069D6201333F656283E5A7BD289D1E
    }),
    320'({
      64'h8A8E59E8CC6315D2,
      128'hAD9874386DBD4C92E0F24A7DB2A9D1F7,
      128'hAF22D4755CDDD7CB28EF0FF7219351C5
    }),
    128'({
      64'h2CB21F6ABCDC9A60,
      40'h0, // unallocated space
      8'h69,
      8'h69,
      8'h69
    }),
    576'({
      64'h12107E5F93709238,
      256'hA302E95EC6D2AADEA8B6A9D4477ECD98A528E88DD62172CAFE980B4C39261457,
      256'hE17E956C21B003D0BCB1CBCD1EB02317A6BC237A3081D9BCDD43BA90DE4CF7E1
    }),
    320'({
      64'h44E91725013B44B5,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0
    }),
    3776'({
      64'h171184A5B1C2CBB2,
      256'h0,
      32'h0,
      256'h0,
      32'h0,
      32'h0,
      256'h0,
      32'h0,
      32'h0,
      256'h0,
      32'h0,
      32'h0,
      256'h0,
      32'h0,
      512'h0,
      32'h0,
      512'h0,
      32'h0,
      512'h0,
      32'h0,
      512'h0,
      32'h0
    }),
    5696'({
      64'hA1832965B9E9EB47,
      96'h0, // unallocated space
      1024'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      96'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      512'h0,
      128'h0,
      128'h0,
      512'h0,
      2560'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0
    }),
    2944'({
      64'hE7DAA2EA63EA3209,
      96'h0, // unallocated space
      256'h0,
      256'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      32'h0,
      1248'h0
    }),
    512'({
      64'h18A937E66A6DF253,
      448'h0
    })
  };

  ////////////////////////////////////////////
  // lc_ctrl
  ////////////////////////////////////////////
  // Diversification value used for all invalid life cycle states.
  parameter lc_ctrl_pkg::lc_keymgr_div_t RndCnstLcCtrlLcKeymgrDivInvalid = {
    128'h29B920B7_953E485F_23AD102C_6A0EFCE9
  };

  // Diversification value used for the TEST_UNLOCKED* life cycle states.
  parameter lc_ctrl_pkg::lc_keymgr_div_t RndCnstLcCtrlLcKeymgrDivTestUnlocked = {
    128'hF0EC4C71_2146A4AB_60DA8B65_6EABB0B3
  };

  // Diversification value used for the DEV life cycle state.
  parameter lc_ctrl_pkg::lc_keymgr_div_t RndCnstLcCtrlLcKeymgrDivDev = {
    128'hEF6E9B19_7CE582FC_9B5965D6_97C23BEA
  };

  // Diversification value used for the PROD/PROD_END life cycle states.
  parameter lc_ctrl_pkg::lc_keymgr_div_t RndCnstLcCtrlLcKeymgrDivProduction = {
    128'hFE8389E9_F8AC17B7_FEBD3C5A_12FD51BF
  };

  // Diversification value used for the RMA life cycle state.
  parameter lc_ctrl_pkg::lc_keymgr_div_t RndCnstLcCtrlLcKeymgrDivRma = {
    128'h1196B12E_5259BDED_90261100_C8CCC2B1
  };

  // Compile-time random bits used for invalid tokens in the token mux
  parameter lc_ctrl_pkg::lc_token_mux_t RndCnstLcCtrlInvalidTokens = {
    256'hBE459977_5614975D_3D2B32E9_33D88E2E_1CF65460_F23FB780_499E6FCC_E64CEAFD,
    256'h282C0E33_FD2C0798_6C2A5117_55F072EE_7A8E2FC4_5E111DF0_7FA067F6_4056D9BF,
    256'h30D48543_BEC2E9A0_75D7D536_D6F82505_255EA064_5554DD5F_9355F5A8_9085A95A,
    256'h12AB13E0_EC9CCD04_512F5C01_D8958EF4_21D22BB7_7013624B_5A4BFF0B_DD4DD6B3
  };

  ////////////////////////////////////////////
  // alert_handler
  ////////////////////////////////////////////
  // Compile-time random bits for initial LFSR seed
  parameter alert_handler_pkg::lfsr_seed_t RndCnstAlertHandlerLfsrSeed = {
    32'h0B717AA8
  };

  // Compile-time random permutation for LFSR output
  parameter alert_handler_pkg::lfsr_perm_t RndCnstAlertHandlerLfsrPerm = {
    160'hB0B40AB7_0B675257_CAE331F7_FE4C9944_60AA3BC1
  };

  ////////////////////////////////////////////
  // sram_ctrl_ret_aon
  ////////////////////////////////////////////
  // Compile-time random reset value for SRAM scrambling key.
  parameter otp_ctrl_pkg::sram_key_t RndCnstSramCtrlRetAonSramKey = {
    128'h2306AF30_6A1F3616_5EE14A00_EE9FF938
  };

  // Compile-time random reset value for SRAM scrambling nonce.
  parameter otp_ctrl_pkg::sram_nonce_t RndCnstSramCtrlRetAonSramNonce = {
    128'h2AF33B47_9718558E_67597646_45AAD1FB
  };

  // Compile-time random bits for initial LFSR seed
  parameter sram_ctrl_pkg::lfsr_seed_t RndCnstSramCtrlRetAonLfsrSeed = {
    64'h21C18124_635E3D50
  };

  // Compile-time random permutation for LFSR output
  parameter sram_ctrl_pkg::lfsr_perm_t RndCnstSramCtrlRetAonLfsrPerm = {
    128'h3A1FF9B9_3933C039_ECD0B3E0_512E9B7D,
    256'h6E28D40F_2279021C_998476C4_467D3075_C5BCAFAD_372969DF_B746AC95_4109A8EA
  };

  ////////////////////////////////////////////
  // flash_ctrl
  ////////////////////////////////////////////
  // Compile-time random bits for default address key
  parameter flash_ctrl_pkg::flash_key_t RndCnstFlashCtrlAddrKey = {
    128'hCDB46877_3EBACEC1_4DA34C50_5AEDC70E
  };

  // Compile-time random bits for default data key
  parameter flash_ctrl_pkg::flash_key_t RndCnstFlashCtrlDataKey = {
    128'hA184C7A3_4193D59C_735B5B4E_2CBEE5AB
  };

  // Compile-time random bits for default seeds
  parameter flash_ctrl_top_specific_pkg::all_seeds_t RndCnstFlashCtrlAllSeeds = {
    256'h93CB024D_6F8C0C70_0110CBF0_1425DAF5_141DF19A_882A71D6_6B5953DB_C603379D,
    256'hA9EFB206_9BD79815_B2F8D99A_40E7FDC4_FB13143D_7753CE1C_F9E20292_07396945
  };

  // Compile-time random bits for initial LFSR seed
  parameter flash_ctrl_top_specific_pkg::lfsr_seed_t RndCnstFlashCtrlLfsrSeed = {
    32'hC95C9B54
  };

  // Compile-time random permutation for LFSR output
  parameter flash_ctrl_top_specific_pkg::lfsr_perm_t RndCnstFlashCtrlLfsrPerm = {
    160'h7FC5ECE3_56912635_2CA83019_13D3AD4E_DD00D797
  };

  ////////////////////////////////////////////
  // acc
  ////////////////////////////////////////////
  // Default seed of the PRNG used for URND.
  parameter acc_pkg::urnd_prng_seed_t RndCnstAccUrndPrngSeed = {
    256'hD0B040FC_629EA7F8_B17FA88F_EE02E3F0_864223A2_E23A8CC3_1E2DE5E5_78D43D2D
  };

  // Compile-time random reset value for IMem/DMem scrambling key.
  parameter otp_ctrl_pkg::acc_key_t RndCnstAccAccKey = {
    128'hCE49E360_CFB594AC_DDF17068_4F6EAD2B
  };

  // Compile-time random reset value for IMem/DMem scrambling nonce.
  parameter otp_ctrl_pkg::acc_nonce_t RndCnstAccAccNonce = {
    64'h7FEBFE89_5523D7BC
  };

  ////////////////////////////////////////////
  // aes
  ////////////////////////////////////////////
  // Default seed of the PRNG used for register clearing.
  parameter aes_pkg::clearing_lfsr_seed_t RndCnstAesClearingLfsrSeed = {
    64'h4846A485_956C7F90
  };

  // Permutation applied to the LFSR of the PRNG used for clearing.
  parameter aes_pkg::clearing_lfsr_perm_t RndCnstAesClearingLfsrPerm = {
    128'h04D64812_314AD724_C07FE416_2DCF7377,
    256'hBE836979_6BF0F530_46DDA8C4_EE601829_21BEA7AE_1EC258FD_BE0C5698_A6D379D2
  };

  // Permutation applied to the clearing PRNG output for clearing the second share of registers.
  parameter aes_pkg::clearing_lfsr_perm_t RndCnstAesClearingSharePerm = {
    128'hDCA43F73_D75FD14E_E44AFB49_66244D3C,
    256'h8BAACFA1_F94F65B8_9C4D4C8F_C56685E1_B00C1F9B_B1AA685F_19458323_9808B02B
  };

  // Default seed of the PRNG used for masking.
  parameter aes_pkg::masking_lfsr_seed_t RndCnstAesMaskingLfsrSeed = {
    32'h5877BC52,
    256'h42E6EE63_ECDF458A_E6596E87_F9F973DB_98AAA293_568FD1F3_1A016593_9D819D15
  };

  // Permutation applied to the output of the PRNG used for masking.
  parameter aes_pkg::masking_lfsr_perm_t RndCnstAesMaskingLfsrPerm = {
    256'h8D1E5A05_52259971_767A668B_397F5D4D_685E3840_032A486B_4A265906_6A1C1651,
    256'h3D3A3F49_67876E86_538F8C6F_19019408_140F845C_1A2D2977_27358022_0B304E81,
    256'h009B4641_12321578_111D8243_923C4224_2B6D962C_7C95132F_886C7D34_85722831,
    256'h7B62839C_025B793B_07202337_90702E55_97585F61_218E7574_653E0C44_4C0A339A,
    256'h5689540D_4B369D1B_179E4F8A_0960049F_1F7E9845_10575063_91934773_640E6918
  };

  ////////////////////////////////////////////
  // kmac
  ////////////////////////////////////////////
  // Compile-time random data for PRNG default seed
  parameter kmac_pkg::lfsr_seed_t RndCnstKmacLfsrSeed = {
    32'h0D58DC65,
    256'h508E869A_F565C1B8_7D687EE8_37FC119F_5BBE7395_CAC38919_C27006C2_3E142591
  };

  // Compile-time random permutation for PRNG output
  parameter kmac_pkg::lfsr_perm_t RndCnstKmacLfsrPerm = {
    64'h2CE4EAAC_1A749EB1,
    256'hD2957727_E54DE646_19B3DA63_B6C4B409_4EB3AB68_3473966C_560EE9BD_8991C6D8,
    256'hA283C3CD_8C4CCD25_A8A922AB_7A8DB5C4_CB792464_84E407A6_7985D19C_74F58B71,
    256'h85166723_5298F1E0_B123A0D0_6DC6DB75_722E3381_50C69DA5_EFC12A5F_712B0222,
    256'h771957D4_29DB01DA_625C0E7F_19680D07_68E319FE_354CA9BC_15A5AB2B_427977A4,
    256'h05550314_3CADD706_F38558F0_6E456FDC_A2628D7E_08BC2CEC_AFDBBC38_879513A6,
    256'h820B9711_09826A77_81D0DEC9_09E9A306_A2918E5B_3632BB65_6132D374_EA870D23,
    256'h1B269C64_B2059A1B_7A749451_50B4303B_D6EA091B_1E6F97FA_BE2315F5_F90D5CD8,
    256'hB0A9CE7B_F0276832_4723F52C_AB4AD00A_1187B446_81E80C53_6265099D_A0D26596,
    256'hBDB28CD8_7019259E_C0951F75_05990AA7_459AC569_F39F0612_906344C5_D9B8B93E,
    256'hDBD124D3_38616822_380A2475_48E86A16_C8455463_512315BC_8AEF52B2_DAA45E89,
    256'h89113FC6_EB1D059C_8BFA4CD0_4125E65D_417A8333_E5EE814E_44B0B19E_26B1FE52,
    256'h6BEE0734_2F1F6D7C_5DD6321E_341AA192_E224F066_146B24BD_56424BE5_D6ECBBE1,
    256'h496C4F27_54A4F4DA_B51E1886_334D43D5_C4C6A181_41D8AF2F_57F936E2_C5939438,
    256'h24C54A06_E6C8C34C_FAEC8E31_F1AB082C_0F931119_253C6485_40B86918_296006B9,
    256'h404C0491_B581E555_67BBA997_951A2B46_A7D6DF8C_15B9F454_360A27FE_4A55E1A3,
    256'hE04EA26C_F3DE6820_5222693E_8062715F_0C6412E1_CA506785_A4DD5937_08038A1F,
    256'h0892864C_FE082078_3040B0CA_7325369B_4895D084_775647C1_76610B52_8EFA4EDD,
    256'h8C205B04_E2A0FDC7_0AD892B9_6248595A_C4D46B84_1B9D2A04_8D137492_27288287,
    256'h1C1F8459_BEA54C05_FA1E0035_DC873E81_C104458C_11A72809_869F8D0E_E5EA0AA5,
    256'hA3D8A5F2_5EEAE72C_67A91C21_58837C64_F8A07048_1B086CD9_B851D602_4C764017,
    256'h88A62180_D0631F79_E3751972_1E1171F1_4321675C_49A23305_C64A0264_685B4008,
    256'h841BAAF1_036619AA_617C5ADA_B6F8D575_6BA11CDF_A3D604D1_B43D151A_99ED8786,
    256'h93B50B9E_CDB1DDD0_A7A57309_B6904B4B_2DC90D9D_FC281C00_8C00015E_AA94F4B5,
    256'hC5810605_E2FE30EC_083AAD32_C4D6B6B8_8DAF8896_19606EBC_1E3B026F_2B999C99,
    256'h5A92EA09_8BE39B31_FBC783A5_BDD1C3CC_4562D517_8E932969_C40D69B0_4814A641,
    256'h0968381B_28914C43_0E37D949_A383849D_F97180F2_6C5320A5_D7D2D973_1615211E,
    256'h9E89F10E_D2861AAB_70A84509_50285039_C26BD300_ACCB6ABD_0F6202E8_F947AD5F,
    256'hDBC6E89C_4BB0D62C_1AD24A81_942AA1D2_3E44A52A_91D40B88_E5396AC1_90D3F6C6,
    256'hB95C1C08_3DA7BEE5_5A32922C_0FC9CD01_57711818_589D894C_0D99188F_03EA7099,
    256'h83B24CBC_A2C3963B_0607DF70_A6F7B91F_A62985BA_8A5880E6_B8D86BC1_796CC230,
    256'h5CDE848E_B7907B01_566B1890_1BC033F5_6D42144B_F4EA6E2F_F67D38C2_5D704021
  };

  // Compile-time random data for PRNG buffer default seed
  parameter kmac_pkg::buffer_lfsr_seed_t RndCnstKmacBufferLfsrSeed = {
    32'hF397C4E4,
    256'hC7E22B75_81848A90_A1254B22_76BEC9FC_1A7A5722_A9AACA4D_B84A32E5_C6985A1A,
    256'h6435118B_5F5F3FD3_B9313116_B67192D8_56DD742D_40E072E4_17AD9A5F_261204CB,
    256'hCC69A214_7819B290_A4BB0264_347C0F91_B0CEC93C_0129D85B_95801DBE_03F17E69
  };

  // Compile-time random permutation for LFSR Message output
  parameter kmac_pkg::msg_perm_t RndCnstKmacMsgPerm = {
    128'h2F5B4A48_F6DF216C_41BC7851_02C34CD1,
    256'h369D40EC_AAF15FFA_C3EA140E_5918CE71_2BA46E05_DB9EEE8A_067D7178_E6782277
  };

  ////////////////////////////////////////////
  // keymgr_dpe
  ////////////////////////////////////////////
  // Compile-time random bits for initial LFSR seed
  parameter keymgr_pkg::lfsr_seed_t RndCnstKeymgrDpeLfsrSeed = {
    64'hE90FFAFF_9760F5E8
  };

  // Compile-time random permutation for LFSR output
  parameter keymgr_pkg::lfsr_perm_t RndCnstKeymgrDpeLfsrPerm = {
    128'hC578A452_0E78E93F_0032C2DE_1EB61023,
    256'h5BA8F5D9_C219CD12_F8DCE159_1B5F0FF1_703D9CB6_295066DE_96FB6A5A_84263BCE
  };

  // Compile-time random permutation for entropy used in share overriding
  parameter keymgr_pkg::rand_perm_t RndCnstKeymgrDpeRandPerm = {
    160'hECEB102F_686A5838_49D915DF_EA58E50F_F8436958
  };

  // Compile-time random bits for revision seed
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeRevisionSeed = {
    256'h6C4A2901_0A99EAED_073BCBD6_E3EAFA23_F48EEE34_D31387B4_5B91CE49_E4E6B587
  };

  // Compile-time random bits for software generation seed
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeSoftOutputSeed = {
    256'h941D1EEC_356888AE_5343DD78_4CBA5BEB_BE2A6EAD_062D9516_FDD8B110_861A797C
  };

  // Compile-time random bits for hardware generation seed
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeHardOutputSeed = {
    256'hB684A303_2DDAC2DA_88D91CB1_857DADCD_FC5C5F76_D4A8E259_D88DFE9B_670AA0DD
  };

  // Compile-time random bits for generation seed when aes destination selected
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeAesSeed = {
    256'h992BFE5D_2E12489D_22504AA7_AC1C67F5_9CBA5482_C1E35E6E_3335C20C_C778FC30
  };

  // Compile-time random bits for generation seed when kmac destination selected
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeKmacSeed = {
    256'h9917B9C8_70ABE089_5D76F862_EF81F419_E3C6CDC8_662C71EA_C141666E_443C6492
  };

  // Compile-time random bits for generation seed when acc destination selected
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeAccSeed = {
    256'hD9BCF7A8_2420750E_5DFC5E3E_D4F29075_32E179EB_EC7ED7D3_A5EF4982_F73ED91C
  };

  // Compile-time random bits for generation seed when no destination selected
  parameter keymgr_pkg::seed_t RndCnstKeymgrDpeNoneSeed = {
    256'h4B1CD0C8_5EC5E548_B40184A6_9EB1E543_96460E36_C55C459E_FE9E4383_6FE878E4
  };

  ////////////////////////////////////////////
  // csrng
  ////////////////////////////////////////////
  // Compile-time random bits for csrng state group diversification value
  parameter csrng_pkg::cs_keymgr_div_t RndCnstCsrngCsKeymgrDivNonProduction = {
    128'h64337EBC_AE3238DC_DF7DE88B_56B405E0,
    256'h2BBFD738_49C511F7_F0B79F91_DCD1D589_B4CAC437_2C385F89_D902019D_ABB6DD57
  };

  // Compile-time random bits for csrng state group diversification value
  parameter csrng_pkg::cs_keymgr_div_t RndCnstCsrngCsKeymgrDivProduction = {
    128'h022C77ED_E8609C40_9D905B3C_7819B26A,
    256'h67432881_9928C5D7_9BF1DB63_D11E1C31_BBC9A8C7_3FC4CC3D_14CA6BC0_B96812DE
  };

  ////////////////////////////////////////////
  // sram_ctrl_main
  ////////////////////////////////////////////
  // Compile-time random reset value for SRAM scrambling key.
  parameter otp_ctrl_pkg::sram_key_t RndCnstSramCtrlMainSramKey = {
    128'h7C775A54_FF19343C_B32040B3_49076888
  };

  // Compile-time random reset value for SRAM scrambling nonce.
  parameter otp_ctrl_pkg::sram_nonce_t RndCnstSramCtrlMainSramNonce = {
    128'h9D27E0BA_8588D34C_05BCF127_DAE58B65
  };

  // Compile-time random bits for initial LFSR seed
  parameter sram_ctrl_pkg::lfsr_seed_t RndCnstSramCtrlMainLfsrSeed = {
    64'hD6A25108_8099B371
  };

  // Compile-time random permutation for LFSR output
  parameter sram_ctrl_pkg::lfsr_perm_t RndCnstSramCtrlMainLfsrPerm = {
    128'hA93A18C9_C1C968B0_8FE05A76_66634421,
    256'hDFCAD71D_10AD6E83_8E27CE57_96CC93EC_2E7BC494_9ED82F46_1EF70179_46F73B01
  };

  ////////////////////////////////////////////
  // rom_ctrl
  ////////////////////////////////////////////
  // Fixed nonce used for address / data scrambling
  parameter bit [63:0] RndCnstRomCtrlScrNonce = {
    64'hFD1BBEBE_AC2205B1
  };

  // Randomised constant used as a scrambling key for ROM data
  parameter bit [127:0] RndCnstRomCtrlScrKey = {
    128'hFA5E94E7_2EB7EB1A_713AD15D_2565D9AB
  };

  ////////////////////////////////////////////
  // rv_core_ibex
  ////////////////////////////////////////////
  // Default seed of the PRNG used for random instructions.
  parameter ibex_pkg::lfsr_seed_t RndCnstRvCoreIbexLfsrSeed = {
    32'h4FBCD2E1
  };

  // Permutation applied to the LFSR of the PRNG used for random instructions.
  parameter ibex_pkg::lfsr_perm_t RndCnstRvCoreIbexLfsrPerm = {
    160'hCF3663C8_4B862750_11CC0FED_4B955D88_FDA4B50F
  };

  // Default icache scrambling key
  parameter logic [ibex_pkg::SCRAMBLE_KEY_W-1:0] RndCnstRvCoreIbexIbexKeyDefault = {
    128'hE604A92A_303760EB_8D7785A7_BBDCE1D6
  };

  // Default icache scrambling nonce
  parameter logic [ibex_pkg::SCRAMBLE_NONCE_W-1:0] RndCnstRvCoreIbexIbexNonceDefault = {
    64'hA02B6F0F_24F5DB8E
  };

endpackage : top_egret_rnd_cnst_pkg
