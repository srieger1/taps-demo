// TAPS Demo: Echo-Server
//
// Nimmt Verbindungen über TCP und/oder QUIC an (je nach --transports-Flag)
// und spiegelt jede empfangene Nachricht zurück (Echo).
//
// CTaps-Besonderheit (siehe Paper §2): Ein ct_listener_t ist an genau EIN
// Protokoll gebunden. Für "tcp+quic" erstellt der Server daher zwei
// Preconnections/Listener auf demselben Port — TCP (Stream-Socket) und QUIC
// (UDP-Socket) belegen den Port 1234 ohne Konflikt.
#include <arpa/inet.h>
#include <getopt.h>
#include <ctaps.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_PORT 1234
#define CERT_DIR "demo/certs"
#define ALPN "taps-demo"

// Echo-Callback: Nachricht zurückschicken und weiter auf Nachrichten warten.
// Die Verbindung bleibt offen, bis der Client sie schließt.
static void on_message_received(ct_connection_t* connection,
                                ct_message_t* message,
                                ct_message_context_t* message_context) {
  printf("[server] echo %zu bytes: \"%s\" (%s)\n",
         ct_message_get_length(message),
         ct_message_get_content(message),
         ct_connection_get_protocol_name(connection));

  ct_send_message(connection, message);

  ct_receive_callbacks_t receive_request = {
    .receive_callback = on_message_received,
  };
  ct_receive_message(connection, &receive_request);
}

static void on_connection_received(ct_listener_t* listener,
                                   ct_connection_t* new_connection) {
  printf("[server] connection received via %s\n",
         ct_connection_get_protocol_name(new_connection));

  ct_receive_callbacks_t receive_request = {
    .receive_callback = on_message_received,
  };
  ct_receive_message(new_connection, &receive_request);
}

static void on_listener_closed(ct_listener_t* listener) {
  printf("[server] listener closed\n");
  ct_listener_free(listener);
}

static int g_listener_failures = 0;

// CTaps meldet Bind-Fehler (z. B. "address already in use") hier — nicht über
// den Rückgabewert von ct_preconnection_listen(). Ohne diesen Callback
// endet ein zweiter Server still mit exit 0.
static void on_listener_establishment_error(ct_listener_t* listener, int error_code) {
  fprintf(stderr, "[server] listener failed to start: %s\n", strerror(-error_code));
  g_listener_failures++;
}

static void on_connection_closed(ct_connection_t* connection) {
  ct_connection_free(connection);
}

// Listener für einen einzelnen Transport anlegen. CTaps wählt das Protokoll
// anhand der TransportProperties aus der Kandidaten-Reihenfolge
// (UDP -> TCP -> QUIC, siehe protocol_registry.c):
//  - multistreaming=AVOID   -> TCP (bevorzugt Protokolle ohne Multistreaming)
//  - multistreaming=REQUIRE -> QUIC (einziger Kandidat mit Multistreaming)
static int listen_on(uint16_t port, bool quic) {
  ct_transport_properties_t* props = ct_transport_properties_new();
  if (!props) {
    fprintf(stderr, "[server] failed to allocate transport properties\n");
    return -1;
  }

  ct_security_parameters_t* security = NULL;
  if (quic) {
    ct_transport_properties_set_multistreaming(props, REQUIRE);

    security = ct_security_parameters_new();
    if (!security) {
      fprintf(stderr, "[server] failed to allocate security parameters\n");
      ct_transport_properties_free(props);
      return -1;
    }
    char cert_path[256];
    char key_path[256];
    snprintf(cert_path, sizeof(cert_path), CERT_DIR "/cert.pem");
    snprintf(key_path, sizeof(key_path), CERT_DIR "/key.pem");
    ct_security_parameters_add_server_certificate(security, cert_path, key_path);
    ct_security_parameters_add_alpn(security, ALPN);
  } else {
    ct_transport_properties_set_multistreaming(props, AVOID);
  }

  // Wie im grünen quic_listen_test: Interface "lo" binden und einen
  // Remote-Endpoint mit Hostname setzen — ohne das bleibt der QUIC-Listener
  // nach dem ersten Paket stehen.
  ct_local_endpoint_t* local = ct_local_endpoint_new();
  ct_local_endpoint_with_interface(local, "lo");
  ct_local_endpoint_with_port(local, port);

  ct_remote_endpoint_t* listener_remote = ct_remote_endpoint_new();
  ct_remote_endpoint_with_hostname(listener_remote, "127.0.0.1");

  const ct_local_endpoint_t* locals[] = {local};
  const ct_remote_endpoint_t* remotes[] = {listener_remote};

  ct_preconnection_t* preconnection =
      ct_preconnection_new(locals, 1, remotes, 1, props, security);

  ct_listener_callbacks_t listener_callbacks = {
    .connection_received = on_connection_received,
    .listener_closed = on_listener_closed,
    .establishment_error = on_listener_establishment_error,
  };
  ct_connection_callbacks_t connection_callbacks = {
    .closed = on_connection_closed,
  };

  int rc = ct_preconnection_listen(preconnection, &listener_callbacks,
                                   &connection_callbacks);
  if (rc < 0) {
    fprintf(stderr, "[server] failed to listen on port %u (%s): %s\n", port,
            quic ? "QUIC" : "TCP", strerror(-rc));
    return rc;
  }

  // Preconnection/Endpoints/Properties werden vom Listener deep-copy'd;
  // hier freigeben.
  ct_transport_properties_free(props);
  ct_local_endpoint_free(local);
  ct_remote_endpoint_free(listener_remote);
  if (security) {
    ct_security_parameters_free(security);
  }
  return 0;
}

int main(int argc, char* argv[]) {
  uint16_t port = DEFAULT_PORT;
  bool want_tcp = true;
  bool want_quic = true;

  for (int i = 1; i < argc; i++) {
    if (strncmp(argv[i], "--transports=", 13) == 0) {
      const char* value = argv[i] + 13;
      if (strcmp(value, "tcp") == 0) {
        want_tcp = true;
        want_quic = false;
      } else if (strcmp(value, "quic") == 0) {
        want_tcp = false;
        want_quic = true;
      } else if (strcmp(value, "tcp+quic") == 0) {
        want_tcp = true;
        want_quic = true;
      } else {
        fprintf(stderr, "Unknown --transports value: %s\n", value);
        return 2;
      }
    } else if (strncmp(argv[i], "--port=", 7) == 0) {
      port = (uint16_t)atoi(argv[i] + 7);
    } else {
      fprintf(stderr, "Usage: %s [--transports={tcp,quic,tcp+quic}] [--port=N]\n",
              argv[0]);
      return 2;
    }
  }

  if (ct_initialize() != 0) {
    fprintf(stderr, "[server] failed to initialize CTaps\n");
    return 1;
  }
  ct_set_log_level(CT_LOG_INFO);

  printf("[server] listening on port %u (transports: %s%s%s)\n", port,
         want_tcp ? "TCP" : "", (want_tcp && want_quic) ? "+" : "",
         want_quic ? "QUIC" : "");

  if (want_tcp && listen_on(port, false) != 0) {
    return 1;
  }
  if (want_quic && listen_on(port, true) != 0) {
    return 1;
  }

  ct_start_event_loop();

  ct_close();
  if (g_listener_failures > 0) {
    fprintf(stderr, "[server] %d listener(s) failed to start — aborting\n",
            g_listener_failures);
    return 1;
  }
  printf("[server] shut down\n");
  return 0;
}
