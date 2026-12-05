#ifndef MAIA_NETWORK_HTTP_CLIENT_H
#define MAIA_NETWORK_HTTP_CLIENT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MAIA_HTTP_GET_OK = 0,
    MAIA_HTTP_GET_ERR_ARGUMENT = -1,
    MAIA_HTTP_GET_ERR_CONNECT = -2,
    MAIA_HTTP_GET_ERR_SEND = -3,
    MAIA_HTTP_GET_ERR_TIMEOUT = -4,
    MAIA_HTTP_GET_ERR_RESPONSE = -5,
    MAIA_HTTP_GET_ERR_HEADER_TOO_LARGE = -6,
    MAIA_HTTP_GET_ERR_BODY_TOO_LARGE = -7,
    MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING = -8,
    MAIA_HTTP_GET_ERR_CLOSE = -9
} maia_http_get_result_t;

typedef struct {
    uint16_t status_code;
    size_t body_length;
} maia_http_response_t;

/* Performs one bounded HTTP/1.0 GET over a nonblocking IPv4 lwIP socket.
 * server_ipv4 is in network byte order; host is used in the Host header.
 * path must be origin-form (start with '/') and contain printable ASCII
 * without spaces or fragments. timeout_ms (1..60000) bounds the socket
 * operation, subject to scheduler/mailbox delays. The caller owns body and
 * chooses its capacity; the body is binary data and is not NUL-terminated.
 * Content-Length and connection-close framing are supported; transfer
 * encodings (including chunked), TLS, and redirects are not. Final HTTP status
 * lines from 200 through 599 are returned as successful exchanges.
 *
 * Task context only; not ISR-safe. Returns MAIA_HTTP_GET_OK or a negative
 * maia_http_get_result_t value. After arguments validate, response is zeroed
 * before network I/O and remains zero on failure. Invalid arguments leave a
 * non-null response object unchanged.
 */
maia_http_get_result_t maia_http_get_ipv4(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, uint8_t *body, size_t body_capacity,
    maia_http_response_t *response);

#ifdef __cplusplus
}
#endif

#endif
