# TAPS-Demo

Live-Demo zu **Transport Services (TAPS)** auf Basis von
[CTaps](https://github.com/ikhovind/CTaps) — der ersten Open-Source-TAPS-Implementierung
mit QUIC (Picoquic) — nach dem ANRW '26-Paper
*„An Open Source Implementation of IETF Transport Services over QUIC, TCP and UDP“*
(Hovind, Islam, Fairhurst, Welzl).
Das Paper (© ACM, CC BY 4.0) liegt aus Urheberrechtsgründen nicht im Repo —
frei abrufbar über den [DOI](https://doi.org/10.1145/3822163.3827933).

Die Demo zeigt den Kern von TAPS: Die Anwendung sagt, **was** sie braucht
(`TransportProperties`), nicht **womit** sie es bekommt. Derselbe Echo-Code läuft
über TCP, über QUIC — oder racet beide Protokolle mit automatischem Fallback.

## Die drei Stationen

| Station | Kommando | Erwartetes Log |
|---|---|---|
| 1 — Echo über TCP | `devenv tasks run demo:tcp` | `[client] connected via TCP` → `[client] received: "ping" (selected: TCP)` |
| 2 — Derselbe Code über QUIC | `devenv tasks run demo:quic` | `[client] connected via QUIC` → `[client] received: "ping" (selected: QUIC)` |
| 3 — Racing mit Fallback | `devenv tasks run demo:race` | CTaps-Log: `Candidate protocol is: QUIC` (scheitert, Server ist TCP-only) → `attempt N succeeded with protocol TCP` → `selected: TCP` |

Server und Client sind je **eine** Binary mit Flags — der Anwendungscode ändert
sich zwischen den Stationen nicht, nur die Properties:

```console
$ build/demo/echo_server --transports={tcp,quic,tcp+quic}   # Port 1234
$ build/demo/echo_client --transport={tcp,quic,race}
```

## Setup (devenv / Nix)

```console
$ git clone --recurse-submodules https://github.com/srieger1/taps-demo
$ cd taps-demo
$ direnv allow            # oder: devenv shell
```

Erst-Build (einmalig mit Netz — FetchContent zieht libuv 1.48 + picoquic
`d399d3a`); danach läuft alles offline auf Loopback:

```console
$ devenv tasks run build:ctaps   # CTaps-Bibliothek (skippt, wenn schon gebaut)
$ devenv tasks run build:certs   # Self-Signed-Zertifikate für QUIC
$ devenv tasks run build:demo    # echo_server + echo_client
```

## ACN Lab L5: Container-Setup für Studierende

Studierende (WSL/Linux/macOS, kein Nix) nutzen ein Toolchain-Image; das Repo
wird in den Container gemountet, `build.sh` ersetzt die devenv-Tasks. Details
und Aufgaben: `labsheet.md` im ACN-Labs-Repo (`L5_multipath_quic_taps/`).

```console
$ docker build -t acn-l5-taps:2026.10 .
$ docker run -it --rm --user "$(id -u):$(id -g)" -v "$PWD":/taps-demo acn-l5-taps:2026.10
container$ bash build.sh        # CTaps + Demo + Zertifikate (idempotent)
container$ ./demo/run-1-tcp.sh  # Station 1 (usw.)
```

Unter macOS läuft Docker in einer arm64-VM (OrbStack-Hinweis im ACN-Labs-README);
das Image baut nativ arm64.

Der Server bindet für QUIC die Test-Zertifikate aus
`third_party/ctaps/test/resources/` (in `demo/certs/` gespiegelt); eigenes
Material erzeugt `demo/certs/gen-certs.sh`. **Nur Demo — nichts davon für
Produktiv-Einsatz.**

## Troubleshooting

- **„Port 1234 belegt“ / leere Logs:** Alter Prozess? `ss -tlnp -ulnp | grep 1234`, dann killen.
- **QUIC-Client hängt / bricht ab:** Zertifikate fehlen → `devenv tasks run build:certs`.
- **Fallback forceren:** Station 3 ist genau das (TCP-only-Server + Racing-Client).
- **`ct_connection_close()` hängt bei QUIC:** Bekannte CTaps-Limitation (half-closed
  Streams, Paper §2) — die Demo nutzt deshalb `ct_connection_abort()` für QUIC.

## Warum das TAPS ist (RFC 9621/9622/9623)

- **Preconnection** (`ct_preconnection_new`) bündelt Endpoints + Transport-Properties.
- **`ct_preconnection_initiate()`** startet Candidate Gathering + Racing — die
  Protokollwahl passiert *unterhalb* der API (Paper §1, „relocating functions to
  choose, configure and race transport protocols below the API“).
- **Listener** (`ct_preconnection_listen`) liefert eingehende Verbindungen als Callback.
- Ein CTaps-Listener ist an genau ein Protokoll gebunden (`ct_listener_new(protocol_impl)`);
  der Demo-Server legt deshalb zwei Listener auf denselben Port (TCP-Socket + UDP-Socket).

## Links

- Paper (ANRW '26): [ACM DOI](https://doi.org/10.1145/3822163.3827933) · [IETF-Slides](https://datatracker.ietf.org/meeting/126/materials/slides-126-anrw-transport-and-media-an-open-source-implementation-of-ietf-transport-services-01)
- CTaps: https://github.com/ikhovind/CTaps (gepinnt: Submodule `dfe3d8a1`, v0.3.0)
- RFC 9621 ([Architecture](https://www.rfc-editor.org/info/rfc9621)) ·
  RFC 9622 ([API](https://www.rfc-editor.org/info/rfc9622)) ·
  RFC 9623 ([Implementation](https://www.rfc-editor.org/info/rfc9623))
- [TAPS Implementation Guide (Draft)](https://ietf-tapswg.github.io/api-drafts/draft-ietf-taps-impl.html)

## Status

Fertig zur Vorlesungs-Demo (20–30 Min). Evtl. spätere Nutzung als Übung in
*Advanced Computer Networks* — Komplexität für Studies wird nach Sichtung der
Demo entschieden; ggf. nur seminaristischer Einsatz.
