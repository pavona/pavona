# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0
{
  flakeInputs,
  pkgs,
}: {
  # Formatting, matching `nix fmt`.
  nix-format =
    pkgs.runCommand "check-nix-format" {
      src = flakeInputs.self;
      nativeBuildInputs = [pkgs.alejandra];
    } ''
      alejandra --check "$src"
      touch $out
    '';

  # Anti-patterns (statix) and dead code (deadnix). An argument a
  # fixed-signature callback cannot drop should be prefixed with an
  # underscore to exempt it from the dead code check.
  nix-lint =
    pkgs.runCommand "check-nix-lint" {
      src = flakeInputs.self;
      nativeBuildInputs = [pkgs.statix pkgs.deadnix];
    } ''
      statix check "$src"
      deadnix --fail "$src"
      touch $out
    '';
}
