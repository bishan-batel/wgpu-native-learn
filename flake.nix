{
  description = "WGPU";

  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";

    crab.url = "github:bishan-batel/crab/qol";
  };

  outputs =
    {
      self,
      nixpkgs,
      flake-utils,
      crab,
      ...
    }:
    flake-utils.lib.eachDefaultSystem (
      system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
        crabPkgs = crab.packages.${system};
        apple = pkgs.apple-sdk;
        libPath = with pkgs; [
          crabPkgs.default
          fmt
          wgpu-native
          glfw
          spdlog
        ] ++ (if (pkgs.stdenv.isDarwin) then [ apple ] else []);
      in
      {

        devShells = {
          default = pkgs.mkShell.override { stdenv = pkgs.llvmPackages.stdenv; } {
            packages = with pkgs; [
              ninja
              cmake
              unzip
              doxygen
              llvmPackages.clang-tools
            ];

            buildInputs = with pkgs; [
              sccache
              pkgs.pkg-config
            ] ++ libPath;
            nativeBuildInputs = [ ] ++ libPath;

            LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath libPath;
          };
        };
      }
    );
}
