#!/usr/bin/env bash
# TAPS Demo: Self-Signed-Zertifikate für QUIC auf Loopback.
#
# NUR FÜR DIE DEMO GEDACHT — keine Produktiv-Nutzung!
# Erzeugt ein Paar cert.pem/key.pem (SAN: localhost + 127.0.0.1), das von
# Server (add_server_certificate) und Client (add_client_certificate)
# verwendet wird — exakt die Konvention der CTaps-Test-Suite, die in den
# QUIC-Integrationstests grün läuft.
set -euo pipefail

cd "$(dirname "$0")"

if [[ -f cert.pem && -f key.pem ]]; then
  echo "cert.pem/key.pem already exist in $PWD — nothing to do"
  exit 0
fi

openssl req -x509 -newkey rsa:2048 -nodes -days 365 \
  -keyout key.pem -out cert.pem \
  -subj "/CN=localhost" \
  -addext "subjectAltName=DNS:localhost,IP:127.0.0.1" \
  -addext "extendedKeyUsage=serverAuth,clientAuth" 2>/dev/null

echo "generated: cert.pem key.pem (verwendet von Server und Client)"
