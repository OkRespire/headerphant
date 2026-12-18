{
  pkgs ? import <nixpkgs> { },
}:

pkgs.mkShell {

  buildInputs = with pkgs; [
    gcc
    llvmPackages_latest.lldb
    llvmPackages_latest.libllvm
    llvmPackages_latest.libcxx
    llvmPackages_latest.clang
    valgrind
  ];
}
