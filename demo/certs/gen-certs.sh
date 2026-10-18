#!/usr/bin/env bash
# TAPS Demo: Self-Signed-Zertifikate für QUIC auf Loopback.
#
# NUR FÜR DIE DEMO GEDACHT — keine Produktiv-Nutzung!
# Erzeugt eine Mini-CA sowie Server- und Client-Zertifikate mit
# Subject Alternative Names für localhost/127.0.0.1.
set -euo pipefail

cd "$(dirname "$0")"

if [[ -f ca.crt && -f server.crt && -f client.crt ]]; then
  echo "certs already exist in $PWD — nothing to do"
  exit 0
fi

DAYS=365

# 1) Mini-CA
openssl req -x509 -newkey rsa:2048 -nodes -days "$DAYS" \
  -keyout ca.key -out ca.crt \
  -subj "/CN=taps-demo-ca" 2>/dev/null

# 2) Server-Zertifikat (SAN: localhost + 127.0.0.1)
openssl req -newkey rsa:2048 -nodes \
  -keyout server.key -out server.csr \
  -subj "/CN=localhost" 2>/dev/null
cat > server-ext.cnf <<'EOF'
subjectAltName = DNS:localhost, IP:127.0.0.1
extendedKeyUsage = serverAuth
EOF
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial \
  -days "$DAYS" -out server.crt -extfile server-ext.cnf 2>/dev/null

# 3) Client-Zertifikat
openssl req -newkey rsa:2048 -nodes \
  -keyout client.key -out client.csr \
  -subj "/CN=taps-demo-client" 2>/dev/null
cat > client-ext.cnf <<'EOF'
extendedKeyUsage = clientAuth
EOF
openssl x509 -req -in client.csr -CA ca.crt -CAkey ca.key -CAcreateserial \
  -days "$DAYS" -out client.crt -extfile client-ext.cnf 2>/dev/null

rm -f server.csr client.csr server-ext.cnf client-ext.cnf ca.srl

echo "generated: ca.crt server.{crt,key} client.{crt,key}"
