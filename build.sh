#!/usr/bin/env bash
# devenv-unabhängiger Build der TAPS-Demo.
# Läuft im Toolchain-Container (siehe Dockerfile) oder nativ auf einem
# Linux-System mit build-essential, cmake, ninja, pkg-config,
# libglib2.0-dev, libssl-dev (Ubuntu: apt install ...).
#
# Nix/devenv-Nutzer nutzen stattdessen: devenv tasks run build:ctaps && ...
set -euo pipefail
cd "$(dirname "$0")"

if [[ ! -f third_party/ctaps/include/ctaps.h ]]; then
  echo "CTaps-Submodule fehlt. Klonen mit --recurse-submodules oder:" >&2
  echo "  git submodule update --init --recursive" >&2
  exit 1
fi

# 1) CTaps-Bibliothek (idempotent: übersprungen, wenn schon gebaut)
if [[ ! -f third_party/ctaps/build/libCTaps.a ]]; then
  echo "=== CTaps bauen (Erst-Build braucht Netz: libuv + picoquic via FetchContent) ==="
  cmake -B third_party/ctaps/build -S third_party/ctaps -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DCTAPS_BUILD_SHARED=OFF
  cmake --build third_party/ctaps/build -j
else
  echo "=== CTaps bereits gebaut — überspringe ==="
fi

# 2) Demo-Binaries
cmake -B build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DCTAPS_BUILD_SHARED=OFF
cmake --build build --target echo_server echo_client

# 3) Zertifikate für QUIC (idempotent)
bash demo/certs/gen-certs.sh

echo
echo "Fertig. Stationen starten mit: ./demo/run-1-tcp.sh"
