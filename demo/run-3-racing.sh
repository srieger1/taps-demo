#!/usr/bin/env bash
# TAPS Demo — Station 3: Racing mit Fallback.
# Der Server bietet NUR TCP an; der Client racet QUIC gegen TCP.
# Erwartung: CTaps-Log zeigt QUIC-Kandidaten scheitern, TCP gewinnt,
# Echo "ping" kommt zurück, "selected: TCP" — exit 0.
set -euo pipefail

cd "$(dirname "$0")/.."

BIN=build/demo
PORT=1234

if [[ ! -x $BIN/echo_server ]]; then
  echo "echo_server not built — run: devenv tasks run build" >&2
  exit 1
fi

cleanup() {
  [[ -n ${SERVER_PID:-} ]] && kill "$SERVER_PID" 2>/dev/null || true
}
trap cleanup EXIT

$BIN/echo_server --transports=tcp --port="$PORT" &
SERVER_PID=$!

for _ in $(seq 1 50); do
  if ss -tln 2>/dev/null | grep -q ":$PORT "; then
    break
  fi
  sleep 0.1
done

$BIN/echo_client --transport=race --port="$PORT"
