# TAPS-Demo Design (CTaps, devenv, Vortrag 20–30 Min)

Status: Freigegeben (2026-10-18). Station 3 bleibt drin. Implementierung über writing-plans-Plan.

## 1. Verstandnis (korrigierbar)

- Ziel: Live-Demo im Vortrag (20–30 Min), ein Laptop, offline-fähig uber Loopback.
- Basis: CTaps aus dem Paper (C, QUIC via Picoquic + TCP/UDP via libuv). Paper: `3822163.3827933.pdf` (ANRW '26, Hovind et al.).
- Erfolg: lauffahig live, Protokollwahl und Racing sichtbar, Aha-Effekt ("gleicher Code, anderer Transport").
- Annahmen: Build lauft vorab (fertige Binaries + Skripte); im Vortrag kein Compile-Marathon.
- Ablage: `/home/flex/Dev/taps-demo`, als devenv (devenv 2.3.1 + direnv + Nix 2.34.8 vorhanden).
- Scope-Entscheid: Ansatz A als Kern (Echo TCP -> Echo QUIC -> Racing mit Fallback). `Clone()`/Multistreaming und Migration nur als Folien-Brucke (Paper Fig. 2, Tab. 1: -26,6 % Code), nicht live. Nativ-vs-TAPS-Vergleich nur auf Folie, kein nativer Doppel-Build.

## 2. Story (Ablauf 20–30 Min)

1. TAPS-Prinzip (2 Min, Folie): Preconnection -> Initiate/Listen -> Racing -> Ready/Receive. Ein API-Aufruf, das System wahlt den Stack (RFC 9621/9622/9623, Paper §1).
2. Station 1 – Echo uber TCP (5 Min): CTaps-Client/Server (Ping/Pong, Port 1234), `preserveMsgBoundaries=AVOID` -> TCP. Zeigt Preconnection/Initiate/Receive-Callbacks (`examples/example_client.c`, `example_server.c`).
3. Station 2 – Gleicher Code über QUIC (5–8 Min): derselbe Client/Server, nur `TransportProperties` Richtung Multistreaming/QUIC + Security-Parameter (ALPN + Cert, Pattern aus `benchmark/src/client/taps_benchmark_racing_client.c`: `reliability=REQUIRE`, `multistreaming=PREFER`, `add_alpn("benchmark")`, Client-Cert). Zeigt: Protokollwechsel ohne App-Umschreibung.
4. Station 3 – Racing mit Fallback (5–8 Min): Client mit `reliability=REQUIRE, multistreaming=PREFER` racet QUIC gegen TCP; Logs zeigen Kandidaten und Gewinner. Fallback sichtbar machen, indem QUIC auf Serverseite entfällt bzw. der Client-Log den TCP-Gewinn zeigt.
5. Brücke (3 Min, Folie statt live): Migration + `Clone()`/Multistreaming aus Paper §2/§3. Auf Loopback kein echter Pfadwechsel — daher erzählt, nicht live geracet.

Entscheid (User, 2026-10-18): Station 3 bleibt drin, `Clone()` nur Folie.

## 3. Repo-Layout (devenv, in `/home/flex/Dev/taps-demo`)

```text
taps-demo/
  devenv.yaml / devenv.nix   # C-Toolchain: cmake, ninja, pkg-config, glib, openssl; Tasks: fetch/build/certs/demo
  .envrc                     # direnv -> devenv
  third_party/ctaps/         # CTaps als Pin (Submodule oder FetchContent-Pin, Commit aus cmake/dependencies.cmake)
  demo/
    echo_client.c            # CTaps-Beispiel + --transport={tcp,quic,race} + Log des gewahlten Stacks
    echo_server.c            # Listener, der TCP+QUIC annimmt (Verifikation s. §4)
    certs/                   # per Task generiert (openssl, self-signed, nur fur QUIC/Loopback)
    run-1-tcp.sh / run-2-quic.sh / run-3-racing.sh
  README.md                  # Setup (devenv shell), Build, Demo-Ablauf pro Station, Troubleshooting, Paper-Links
  docs/superpowers/specs/2026-10-08-taps-demo-design.md  # diese Datei
  3822163.3827933.pdf        # liegt schon
```

- `devenv tasks`: `setup` (FetchContent-Cache vorab bauen — einziger Schritt mit Netz: libuv v1.48.0 + Picoquic-Pin), `certs`, `build`, `demo:tcp`, `demo:quic`, `demo:race`.
- Vortrag selbst läuft offline auf Loopback; nur der erste Build braucht Netz.
- CTaps-Pinning: Default Submodule auf Commit aus `cmake/dependencies.cmake`; Alternative FetchContent-Build im Task (Entscheidung bei Implementierung, dokumentiert in README).
- README.md (vom User gewünscht) ist fester Deliverable: enthält Setup (`devenv shell` / direnv allow), Build (`tasks`), Demo-Ablauf pro Station (Befehle + erwartete Logs), Troubleshooting (Port belegt, QUIC-Cert fehlt, Fallback-Forcierung), Links (Paper-PDF, CTaps-Repo, RFC 9621/9622/9623, TAPS-Impl-Draft).

## 4. Kritischer Pfad + Verifikation

- Toolchain-Lücke: hier fehlen `cmake/pkg-config/glib`; alles kommt aus devenv/nixpkgs — kein System-Install nötig.
- Offene Verifikation zuerst (Advisory-Punkt): ob ein CTaps-Listener auf einem Port TCP und QUIC annimmt. Falls nein: Server mit zwei Listenern (TCP-Port + QUIC-Port), Client racet uber zwei Remote-Kandidaten — gleiche Story, minimal mehr Setup. Verifikation direkt nach Spec-Freigabe per Build + Echo-Run.
- QUIC-Certs: self-signed per `openssl` im Task, Client mit `add_client_certificate` wie im Racing-Client; `RESOURCE_FOLDER`-Pfad auf `demo/certs` zeigen.
- Smoke-Test pro Station: Server starten -> Client sendet "ping" -> "pong" + Log des gewählten Protokolls; Race-Skript zeigt zusätzlich den Verlierer-Abbruch.
- Kein Git-Repo bisher: `git init` + erster Commit des Specs; Remote `https://github.com/srieger1/taps-demo` (push erst nach User-Freigabe).
- Mögliche spätere Nutzung: Basis für Übung in Advanced Computer Networks — User entscheidet nach Sicht der Demo, ob zu komplex für Studies; ggf. nur Demo in Vorlesung/seminaristischer Teil.
- Nicht-Ziele: kein nativer TCP/QUIC-Doppel-Build, keine live-Migration über Pfadwechsel. PyTAPS nicht als Basis gewählt: basiert auf altem draft-ietf-taps-interface-04 (vor-RFC), nur TCP/UDP/TLS, praktisch nicht mehr gepflegt — nicht wegen Python-Verfügbarkeit (Nix könnte python3 liefern). PyTAPS bleibt als einfachere Python-Alternative im Hinterkopf, falls die Demo später als Übung für Studies aufbereitet wird (Entscheidung offen, User prüft Komplexität nach Demo).

## 5. Akzeptanz

- `devenv shell` stellt Toolchain bereit; Tasks bauen CTaps + Demo ohne Handarbeit.
- Drei Skripte laufen je in <30 s auf Loopback, inkl. sichtbarem Protokoll-Log.
- README führt Dritte (Vortragender + Nachbauer) ohne Rückfragen durch Setup und Ablauf.
- Fallback-Szenario reproduzierbar (QUIC aus -> TCP gewinnt, im Log sichtbar).
