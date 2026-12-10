# Copyright lowRISC contributors (OpenTitan project).
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

REPO_TOP    := ../../../../..
CORE        := lowrisc:dv_verilator:aes_cipher_core_tb
TOP         := aes_cipher_core

BUILD_DIR   := build
FUSESOC_DIR := $(BUILD_DIR)/fusesoc
SETUP_STAMP := $(FUSESOC_DIR)/.setup
SLANG_V     := $(BUILD_DIR)/$(TOP)_slang.v

YOSYS       ?= yosys
FUSESOC     ?= fusesoc

SBOX        ?= 4

# SecSBoxImpl is an enum (aes_pkg::sbox_impl_e).
SBOX_ENUM_0 := SBoxImplLut
SBOX_ENUM_1 := SBoxImplCanright
SBOX_ENUM_2 := SBoxImplCanrightMasked
SBOX_ENUM_3 := SBoxImplCanrightMaskedNoreuse
SBOX_ENUM_4 := SBoxImplDom
SBOX_ENUM   := $(SBOX_ENUM_$(SBOX))

.PHONY: slang clean

# Let FuseSoC resolve and stage all source files.
FIND_VC      = find $(abspath $(FUSESOC_DIR)) -name '*.vc' -print -quit

$(SETUP_STAMP):
	@if ! $(FIND_VC) 2>/dev/null | grep -q .; then \
	  $(FUSESOC) --cores-root=$(REPO_TOP) run --setup \
	    --build-root=$(abspath $(FUSESOC_DIR)) $(CORE); \
	fi
	@mkdir -p $(dir $@) && touch $@

# The netlist actually used for leakage measurement is elaborated by yosys-slang
# so that it flattens.
.PHONY: $(SLANG_V)
slang: $(SLANG_V)

$(SLANG_V): $(SETUP_STAMP)
	@test -n "$(SBOX_ENUM)" || { echo "SBOX=$(SBOX) is not 0..4"; exit 1; }
	@vc=$$($(FIND_VC)); \
	  test -n "$$vc" || { echo "no .vc file under $(FUSESOC_DIR)"; exit 1; }; \
	  echo "  using $$vc"; \
	  cd $$(dirname $$vc) && $(YOSYS) -m slang -p \
	  "read_slang --std 1800-2017                \
	   --top $(TOP)                              \
	   -G SecSBoxImpl=$(SBOX_ENUM)               \
	   -G AES192Enable=1                         \
	   -G SecMasking=1                           \
	   $$(grep -E '^\+incdir\+' $$(basename $$vc) | sed 's/^+incdir+/-I/' | tr '\n' ' ') \
	   $$(grep '\.sv$$' $$(basename $$vc) | tr '\n' ' '); \
	   pmuxtree; bwmuxmap; bmuxmap; demuxmap; \
	   write_verilog -noattr $(abspath $(SLANG_V))"

clean:
	rm -rf $(BUILD_DIR)
