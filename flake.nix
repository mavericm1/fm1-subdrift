# SPDX-License-Identifier: MPL-2.0
{
  description = "Subdrift, a linear song recorder for the M-VAVE FM-1";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  inputs.self.submodules = true;

  outputs = { nixpkgs, ... }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      inherit (pkgs) lib;
      tools = import ./nix/toolchain.nix { inherit pkgs; };
      python = pkgs.python3.withPackages (p: [ p.pillow ]);
      node = pkgs.nodejs-slim_24;
      env = tools.device // {
        ZIG = "${tools.zig}/bin/zig";
        FM1_READER = "${tools.reader}/web";
      };
      src = lib.cleanSourceWith {
        src = lib.cleanSource ./.;
        filter = path: _:
          !lib.hasSuffix "/subdrift/web/words" path &&
          !(builtins.elem (baseNameOf path) [ ".git" ".toolchain" ".venv" "__pycache__" "build" ]);
      };
      bundle = pkgs.stdenv.mkDerivation {
        name = "subdrift";
        inherit src env;
        nativeBuildInputs = [ python node ];
        buildPhase = ''
          python3 subdrift/build.py
        '';
        installPhase = ''
          mkdir -p "$out"
          cp subdrift/build/release/* "$out/"
        '';
        dontFixup = true;
      };
    in {
      packages.${system}.default = bundle;
      checks.${system} = {
        inherit bundle;
        stress = pkgs.stdenv.mkDerivation {
          name = "subdrift-stress";
          inherit src;
          nativeBuildInputs = [ python ];
          env.NIX_CFLAGS_COMPILE = "-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer";
          buildPhase = ''
            python3 tools/build.py subdrift --host
            python3 subdrift/tests/stress.py subdrift/build/host/subdrift_host
          '';
          installPhase = ''touch "$out"'';
        };
      };
      devShells.${system}.default = pkgs.mkShell {
        inherit env;
        packages = [
          (pkgs.python3.withPackages (p: [ p.pillow p.mido p.python-rtmidi ]))
          tools.zig
          node
        ];
      };
    };
}
