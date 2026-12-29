# SPDX-License-Identifier: MPL-2.0
{ pkgs }:
let
  inherit (pkgs) lib;
  # Use the same pins as tools/setup_toolchain.sh, including Linux-specific entries.
  lines = lib.splitString "\n" (builtins.readFile ../tools/toolchain.lock);
  pin =
    name:
    let
      rows = map (builtins.match "${name}[ \t]+(linux-x64|any|git)[ \t]+([^ \t]+)[ \t]+([^ \t]+)[ \t]+([^ \t]+)") lines;
      row = lib.findFirst (r: r != null) (throw "No Linux pin for ${name}") rows;
    in
    {
      version = builtins.elemAt row 1;
      hash = builtins.elemAt row 2;
      url = builtins.elemAt row 3;
    };
  archive =
    name:
    let
      p = pin name;
    in
    pkgs.fetchurl {
      inherit (p) url;
      sha256 = p.hash;
    };
  sdk = pin "ac79-sdk";
  # The only SDK files the package needs. Hashes from tools/build.py SDK_SHA256.
  sdkFiles = {
    "uboot.boot" = "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4";
    "cfg_tool.bin" = "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b";
    "cfg/eq_cfg_hw.bin" = "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d";
  };
  fetchSdk =
    path: sha256:
    pkgs.fetchurl {
      inherit sha256;
      url = "${lib.removeSuffix ".git" sdk.url}/raw/${sdk.hash}/cpu/wl82/tools/${path}";
    };
in
{
  device = {
    # Keep the compiler's relative include and library paths. Patch the Linux
    # executables for NixOS, never the target libraries or the finished .fwsc.
    JIELI_TOOLCHAIN = pkgs.stdenvNoCC.mkDerivation {
      pname = "jieli-pi32v2";
      inherit (pin "jieli") version;
      src = archive "jieli";
      nativeBuildInputs = [ pkgs.autoPatchelfHook ];
      buildInputs = [ pkgs.stdenv.cc.cc.lib ];
      dontStrip = true;
      installPhase = ''
        mkdir -p "$out"
        cp -a common pi32v2 "$out/"
      '';
    };
    AC79_SDK = pkgs.runCommand "ac79-sdk-${sdk.version}" { } (
      lib.concatStrings (
        lib.mapAttrsToList (
          path: sha: "install -Dm444 ${fetchSdk path sha} \"$out/cpu/wl82/tools/${path}\"\n"
        ) sdkFiles
      )
    );
  };

  zig = pkgs.stdenvNoCC.mkDerivation {
    pname = "zig";
    inherit (pin "zig") version;
    src = archive "zig";
    dontFixup = true; # static Linux binary with a matching WASI sysroot
    installPhase = ''
      mkdir -p "$out/bin"
      cp -a lib zig LICENSE "$out/"
      ln -s ../zig "$out/bin/zig"
    '';
  };
  reader = pkgs.fetchFromGitHub {
    owner = "charlesvestal";
    repo = "fm1-reader";
    rev = (pin "fm1-reader").hash;
    hash = "sha256-rsswJ1tO9XwNOV5uSYVcjH7A1QEGwRfgmf0Fr5cFL2I=";
  };
}
