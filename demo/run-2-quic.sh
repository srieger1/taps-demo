#!/usr/bin/env bash
# TAPS Demo — Station 2: derselbe Echo-Code über QUIC.
# Erwartung: "connected via QUIC" + Echo von "ping" + "selected: QUIC".
set -euo pipefail

cd "$(dirname "$0")/.."

BIN=build/demo
PORT=1234

if [[ ! -x $BIN/echo_server ]]; then
  echo "echo_server not built — run: devenv tasks run build" >&2
  exit 1
fi
if [[ ! -f demo/certs/cert.pem ]]; then
  echo "certificates missing — run: bash build.sh (or bash demo/certs/gen-certs.sh)" >&2
  exit 3
fi

cleanup() {
  [[ -n ${SERVER_PID:-} ]] && kill "$SERVER_PID" 2>/dev/null || true
}
trap cleanup EXIT

$BIN/echo_server --transports=quic --port="$PORT" &
SERVER_PID=$!

for _ in $(seq 1 50); do
  if ss -uln 2>/dev/null | grep -q ":$PORT "; then
    break
  fi
  sleep 0.1
done

$BIN/echo_client --transport=quic --port="$PORT"
