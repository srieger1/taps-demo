{ pkgs, ... }:

{
  packages = with pkgs; [
    cmake
    ninja
    pkg-config
    glib
    openssl
    git
    gcc
  ];
}
