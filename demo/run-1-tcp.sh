#!/usr/bin/env bash
# TAPS Demo — Station 1: Echo über TCP.
# Erwartung: "connected via TCP" + Echo von "ping" + "selected: TCP".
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

# Warten, bis der Server den Port belegt hat
for _ in $(seq 1 50); do
  if ss -tln 2>/dev/null | grep -q ":$PORT "; then
    break
  fi
  sleep 0.1
done

$BIN/echo_client --transport=tcp --port="$PORT"
