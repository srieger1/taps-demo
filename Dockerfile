# Toolchain-Image für die TAPS-Demo (ACN Lab L5).
# Das Repo selbst wird zur Laufzeit gemountet, damit Studierende im Container
# bauen und Code (Aufgabe 4) ändern können:
#   docker build -t acn-l5-taps:2026.10 .
#   Hängt der Build bei apt (DNS/MTU-Probleme, v. a. in WSL2/VPN), hilft:
#   docker build --network=host -t acn-l5-taps:2026.10 .
#   Alternativ das vorgebaute Image pullen (CI-Build):
#   docker pull ghcr.io/srieger1/acn-l5-taps:2026.10
#   docker run -it --rm -v "$PWD":/taps-demo acn-l5-taps:2026.10
FROM ubuntu:24.04

RUN apt-get -o Acquire::Retries=3 -o Acquire::http::Timeout=20 \
      -o Acquire::https::Timeout=20 update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        ninja-build \
        pkg-config \
        libglib2.0-dev \
        libssl-dev \
        git \
        ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /taps-demo
ENTRYPOINT ["/bin/bash"]
