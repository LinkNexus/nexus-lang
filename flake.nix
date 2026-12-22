{
  description = "nexus: a small statically typed language that compiles to C";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";

  outputs = {
    self,
    nixpkgs,
  }: let
    forEachSystem =
      nixpkgs.lib.genAttrs
      ["aarch64-darwin" "x86_64-darwin" "x86_64-linux" "aarch64-linux"];
  in {
    devShells = forEachSystem (system: let
      pkgs = nixpkgs.legacyPackages.${system};
      # Clang on every platform, not just Darwin: the compiler shells out to
      # clang to build the C it emits, so the C++ toolchain and the backend C
      # compiler being the same LLVM keeps "works for me" honest. LLVM 22 for
      # the same reason as super_game: the 20/21 ASan runtimes deadlock before
      # main() on macOS 26.
      llvm = pkgs.llvmPackages_22;
      # tcc is the fast dev-build backend. nixpkgs does not build it for every
      # platform (aarch64-darwin in particular), so it is optional: the driver
      # falls back to clang when it is missing.
      tcc = pkgs.lib.optional (pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.tinycc) pkgs.tinycc;
    in {
      default = (pkgs.mkShell.override {stdenv = llvm.stdenv;}) {
        # The cc-wrapper's fortify hardening adds -D_FORTIFY_SOURCE, which
        # glibc turns into a #warning at -O0; with -Werror that breaks every
        # Debug build on Linux. Sanitizers cover what fortify would catch.
        hardeningDisable = ["fortify" "fortify3"];
        nativeBuildInputs =
          [
            pkgs.cmake
            pkgs.ninja
            pkgs.python3
            llvm.clang-tools # clangd, clang-format
          ]
          ++ tcc;
      };
    });
  };
}
