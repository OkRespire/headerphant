{
  pkgs ? import <nixpkgs> { },
}:

pkgs.mkShell {
  packages = with pkgs; [
    gcc
    python3
    cmake
    clang
    llvmPackages_latest.lldb
    go
    gdb
    valgrind
  ];
}
