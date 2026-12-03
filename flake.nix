# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0
{
  description = "Pavona is the open-source silicon distribution for composable secure silicon.";

  inputs = {
    nixpkgs = {
      url = "github:nixos/nixpkgs/nixos-26.11";
    };
    pyproject-nix = {
      url = "github:pyproject-nix/pyproject.nix";
      inputs.nixpkgs.follows = "nixpkgs";
    };
    pyproject-build-systems = {
      url = "github:pyproject-nix/build-system-pkgs";
      inputs.nixpkgs.follows = "nixpkgs";
      inputs.pyproject-nix.follows = "pyproject-nix";
    };
    uv2nix = {
      url = "github:pyproject-nix/uv2nix";
      inputs.nixpkgs.follows = "nixpkgs";
    };
    # Haumea is a nix library that maps a directory of nix files into an atrribute set.
    # We use it to make the structure of the nix code easier to understand and trace.
    haumea = {
      url = "github:nix-community/haumea/v0.2.2";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs = {
    self,
    nixpkgs,
    pyproject-nix,
    pyproject-build-systems,
    uv2nix,
    haumea,
    ...
  }: let
    systems = [
      "x86_64-linux"
      "aarch64-linux"
      # "aarch64-darwin"
    ];

    forAllSystems = nixpkgs.lib.genAttrs systems;

    mkTree = system: let
      pkgs = nixpkgs.legacyPackages.${system};
    in
      haumea.lib.load {
        src = ./.;
        inputs = {
          inherit pkgs;
          repoRoot = ./.;
          flakeInputs = {
            inherit pyproject-build-systems pyproject-nix uv2nix self;
          };
        };
        # Everything but this file, which is the tree's own definition.
        loader = [
          {
            matches = file: file != "flake.nix" && nixpkgs.lib.hasSuffix ".nix" file;
            loader = haumea.lib.loaders.default;
          }
        ];
      };

    trees = forAllSystems mkTree;
  in {
    lib = forAllSystems (system: trees.${system}.nix.lib);
    legacyPackages = forAllSystems (system: trees.${system}.nix.packages);
    devShells = forAllSystems (system: trees.${system}.nix.devShells);
    checks = forAllSystems (system: trees.${system}.nix.checks);
    formatter = forAllSystems (system: nixpkgs.legacyPackages.${system}.alejandra);
  };
}
