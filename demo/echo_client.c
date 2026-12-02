// TAPS Demo: Echo-Client
//
// Aufbau inspiriert von third_party/ctaps/examples/example_client.c (MIT).
//
// Sendet "ping" an den Server und erwartet das Echo zurück. Der Transport
// (TCP, QUIC oder Racing zwischen beiden) wird ausschließlich über die
// TransportProperties gewählt — der Anwendungscode ist in allen Modi gleich.
//
// Modi (--transport):
//   tcp   preserveMsgBoundaries=AVOID   -> TCP (siehe CTaps-Beispiel-Client)
//   quic  reliability=REQUIRE
//         multistreaming=REQUIRE        -> nur QUIC (+ ALPN + Zertifikate)
//   race  reliability=REQUIRE
//         multistreaming=PREFER         -> QUIC bevorzugt, TCP als Fallback;
//                                          CTaps racet die Kandidaten intern
#include <arpa/inet.h>
#include <getopt.h>
#include <ctaps.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DEFAULT_HOST "127.0.0.1"
#define DEFAULT_PORT 1234
#define CERT_DIR "demo/certs"
#define ALPN "taps-demo"

typedef enum { MODE_TCP, MODE_QUIC, MODE_RACE } transport_mode_t;

static transport_mode_t g_mode = MODE_RACE;

static void on_message_received(ct_connection_t* connection,
                                ct_message_t* message,
                                ct_message_context_t* message_context) {
  printf("[client] received: \"%s\" (selected: %s)\n",
         ct_message_get_content(message),
         ct_connection_get_protocol_name(connection));

  // QUIC-Close läuft über FIN und kann Streams in half-closed Zustand
  // zurücklassen (Paper §2, bekannte CTaps-Limitation) — der Event-Loop
  // beendet sich dann nie. Für QUIC deshalb Abort, für TCP graceful Close.
  if (strcmp(ct_connection_get_protocol_name(connection), "QUIC") == 0) {
    ct_connection_abort(connection);
  } else {
    ct_connection_close(connection);
  }
}

static void on_ready(ct_connection_t* connection) {
  printf("[client] connected via %s, sending \"ping\"\n",
         ct_connection_get_protocol_name(connection));

  ct_message_t* message = ct_message_new_with_content("ping", strlen("ping") + 1);
  if (!message) {
    fprintf(stderr, "[client] failed to allocate message\n");
    ct_connection_close(connection);
    return;
  }
  // CTaps übernimmt eine Deep Copy des Inhalts.
  ct_send_message(connection, message);
  ct_message_free(message);

  ct_receive_callbacks_t receive_request = {
    .receive_callback = on_message_received,
  };
  ct_receive_message(connection, &receive_request);
}

static void on_establishment_error(ct_connection_t* connection) {
  fprintf(stderr,
          "[client] no transport could satisfy the properties "
          "(see CTaps log above for candidate failures)\n");
}

static void on_connection_closed(ct_connection_t* connection) {
  ct_connection_free(connection);
}

int main(int argc, char* argv[]) {
  const char* host = DEFAULT_HOST;
  uint16_t port = DEFAULT_PORT;

  for (int i = 1; i < argc; i++) {
    if (strncmp(argv[i], "--transport=", 12) == 0) {
      const char* value = argv[i] + 12;
      if (strcmp(value, "tcp") == 0) {
        g_mode = MODE_TCP;
      } else if (strcmp(value, "quic") == 0) {
        g_mode = MODE_QUIC;
      } else if (strcmp(value, "race") == 0) {
        g_mode = MODE_RACE;
      } else {
        fprintf(stderr, "Unknown --transport value: %s\n", value);
        return 2;
      }
    } else if (strncmp(argv[i], "--host=", 7) == 0) {
      host = argv[i] + 7;
    } else if (strncmp(argv[i], "--port=", 7) == 0) {
      port = (uint16_t)atoi(argv[i] + 7);
    } else {
      fprintf(stderr,
              "Usage: %s [--transport={tcp,quic,race}] [--host=H] [--port=N]\n",
              argv[0]);
      return 2;
    }
  }

  if (ct_initialize() != 0) {
    fprintf(stderr, "[client] failed to initialize CTaps\n");
    return 1;
  }
  ct_set_log_level(CT_LOG_INFO);

  // Remote-Endpoint über Hostname (wie im grünen quic_listen_test): daraus
  // leitet CTaps das TLS-SNI ab. Mit with_ipv4() bleibt das SNI leer und der
  // QUIC-Handshake bleibt auf der Serverseite stehen.
  ct_remote_endpoint_t* remote = ct_remote_endpoint_new();
  if (!remote) {
    fprintf(stderr, "[client] failed to allocate remote endpoint\n");
    return 1;
  }
  ct_remote_endpoint_with_hostname(remote, host);
  ct_remote_endpoint_with_port(remote, port);
  const ct_remote_endpoint_t* remotes[] = {remote};

  // TransportProperties: die eigentliche TAPS-Entscheidung.
  ct_transport_properties_t* props = ct_transport_properties_new();
  if (!props) {
    fprintf(stderr, "[client] failed to allocate transport properties\n");
    ct_remote_endpoint_free(remote);
    return 1;
  }

  // Security-Parameter nur für QUIC-bezogene Modi; TCP ignoriert sie.
  ct_security_parameters_t* security = NULL;
  char cert_path[256];
  char key_path[256];
  snprintf(cert_path, sizeof(cert_path), CERT_DIR "/cert.pem");
  snprintf(key_path, sizeof(key_path), CERT_DIR "/key.pem");

  switch (g_mode) {
    case MODE_TCP:
      ct_transport_properties_set_preserve_msg_boundaries(props, AVOID);
      break;
    case MODE_QUIC:
    case MODE_RACE:
      ct_transport_properties_set_reliability(props, REQUIRE);
      ct_transport_properties_set_multistreaming(
          props, g_mode == MODE_QUIC ? REQUIRE : PREFER);

      if (access(cert_path, R_OK) != 0 || access(key_path, R_OK) != 0) {
        fprintf(stderr,
                "[client] certificates missing (need %s/%s) — run "
                "`bash build.sh` (or `bash demo/certs/gen-certs.sh`)\n",
                cert_path, key_path);
        ct_transport_properties_free(props);
        ct_remote_endpoint_free(remote);
        return 3;
      }
      security = ct_security_parameters_new();
      if (!security) {
        fprintf(stderr, "[client] failed to allocate security parameters\n");
        ct_transport_properties_free(props);
        ct_remote_endpoint_free(remote);
        return 1;
      }
      ct_security_parameters_add_client_certificate(security, cert_path, key_path);
      ct_security_parameters_add_alpn(security, ALPN);
      break;
  }

  ct_preconnection_t* preconnection =
      ct_preconnection_new(NULL, 0, remotes, 1, props, security);
  if (!preconnection) {
    fprintf(stderr, "[client] failed to allocate preconnection\n");
    ct_security_parameters_free(security);
    ct_transport_properties_free(props);
    ct_remote_endpoint_free(remote);
    return 1;
  }

  ct_connection_callbacks_t connection_callbacks = {
    .ready = on_ready,
    .establishment_error = on_establishment_error,
    .closed = on_connection_closed,
  };

  printf("[client] initiating connection to %s:%u (mode: %s)\n", host, port,
         g_mode == MODE_TCP ? "tcp" : (g_mode == MODE_QUIC ? "quic" : "race"));

  int rc = ct_preconnection_initiate(preconnection, &connection_callbacks);
  if (rc != 0) {
    fprintf(stderr, "[client] failed to initiate preconnection: %s\n",
            strerror(-rc));
    ct_preconnection_free(preconnection);
    ct_security_parameters_free(security);
    ct_transport_properties_free(props);
    ct_remote_endpoint_free(remote);
    return 1;
  }

  ct_start_event_loop();

  ct_preconnection_free(preconnection);
  ct_security_parameters_free(security);
  ct_transport_properties_free(props);
  ct_remote_endpoint_free(remote);
  ct_close();
  return 0;
}
