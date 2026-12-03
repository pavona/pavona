{
  description = "A very basic flake";

  inputs = {
    nixpkgs = {
      url = "github:nixos/nixpkgs?ref=nixos-unstable";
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
      # "x86_64-darwin"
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
