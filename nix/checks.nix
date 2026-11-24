{pkgs, ...}
: let
  # Only the Nix sources, so these checks do not get invalidated by unrelated
  # changes elsewhere in the repository. Paths are relative to this file, so
  # the repository root is one level up.
  nixSources = pkgs.lib.fileset.toSource {
    root = ../.;
    fileset = pkgs.lib.fileset.unions [
      ../flake.nix
      ./.
    ];
  };
in {
  # Formatting, matching `nix fmt`.
  nix-format =
    pkgs.runCommand "check-nix-format" {
      nativeBuildInputs = [pkgs.alejandra];
    } ''
      alejandra --check ${nixSources}
      touch $out
    '';

  # Anti-patterns (statix) and dead code (deadnix). An argument a
  # fixed-signature callback cannot drop should be prefixed with an
  # underscore to exempt it from the dead code check.
  nix-lint =
    pkgs.runCommand "check-nix-lint" {
      nativeBuildInputs = [pkgs.statix pkgs.deadnix];
    } ''
      statix check ${nixSources}
      deadnix --fail ${nixSources}
      touch $out
    '';
}
