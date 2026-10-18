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

  tasks = {
    # Zertifikate für QUIC (idempotent: bricht ab, wenn schon vorhanden)
    "build:certs" = {
      exec = "bash demo/certs/gen-certs.sh";
    };

    # CTaps-Bibliothek bauen (Erst-Build braucht Netz: libuv + picoquic via FetchContent)
    "build:ctaps" = {
      exec = ''
        if [ -f third_party/ctaps/build/libCTaps.a ]; then
          echo "CTaps already built — skipping (delete third_party/ctaps/build to rebuild)"
        else
          cmake -B third_party/ctaps/build -S third_party/ctaps -G Ninja -DCMAKE_BUILD_TYPE=Release -DCTAPS_BUILD_SHARED=OFF
          cmake --build third_party/ctaps/build -j
        fi
      '';
    };

    # Demo-Binaries bauen (setzt build:ctaps voraus)
    "build:demo" = {
      after = [ "build:ctaps" ];
      exec = ''
        cmake -B build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DCTAPS_BUILD_SHARED=OFF
        cmake --build build --target echo_server echo_client
      '';
    };

    # Demo-Stationen
    "demo:tcp" = {
      after = [ "build:demo" ];
      exec = "./demo/run-1-tcp.sh";
    };
    "demo:quic" = {
      after = [ "build:demo" "build:certs" ];
      exec = "./demo/run-2-quic.sh";
    };
    "demo:race" = {
      after = [ "build:demo" "build:certs" ];
      exec = "./demo/run-3-racing.sh";
    };
  };
}
