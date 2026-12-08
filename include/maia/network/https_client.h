#ifndef MAIA_NETWORK_HTTPS_CLIENT_H
#define MAIA_NETWORK_HTTPS_CLIENT_H

#include <maia/network/http_client.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Performs a bounded HTTP/1.0 GET over verified TLS 1.2 IPv4 connections.
 * ca_pem must contain one or more trusted PEM certificates, including the
 * terminating NUL byte. The host is used for SNI, hostname verification, and
 * the Host header. A synchronized wall clock is mandatory. The same HTTP
 * framing, body limits, and sink contract as maia_http_get_ipv4_stream apply.
 * Same-origin redirects are followed for at most five hops, with a new TLS
 * connection and certificate verification for each hop. Cross-origin and
 * protocol-changing redirects are rejected.
 * Returns MAIA_HTTP_GET_ERR_CLOCK if SNTP time is unavailable,
 * MAIA_HTTP_GET_ERR_TLS_VERIFY for an untrusted/invalid peer certificate, or
 * MAIA_HTTP_GET_ERR_TLS for other TLS failures. Task context only.
 */
maia_http_get_result_t maia_https_get_ipv4_stream(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t max_body_bytes,
    const unsigned char *ca_pem, size_t ca_pem_length,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response);

maia_http_get_result_t maia_https_get_ipv4(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t body_capacity,
    const unsigned char *ca_pem, size_t ca_pem_length, uint8_t *body,
    maia_http_response_t *response);

#ifdef __cplusplus
}
#endif

#endif
