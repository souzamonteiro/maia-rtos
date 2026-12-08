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
    MAIA_HTTP_GET_ERR_CLOSE = -9,
    MAIA_HTTP_GET_ERR_SINK = -10,
    MAIA_HTTP_GET_ERR_TLS = -11,
    MAIA_HTTP_GET_ERR_TLS_VERIFY = -12,
    MAIA_HTTP_GET_ERR_CLOCK = -13,
    MAIA_HTTP_GET_ERR_REDIRECT = -14,
    MAIA_HTTP_GET_ERR_REDIRECT_LIMIT = -15
} maia_http_get_result_t;

typedef struct {
    uint16_t status_code;
    size_t body_length;
} maia_http_response_t;

/* Receives binary body chunks in task context; data is valid only for the
 * duration of the call. Return zero to accept a chunk or nonzero to abort.
 * The callback is synchronous and is not preempted by the timeout; the
 * deadline is checked after it returns. Earlier chunks may already have
 * reached the sink if a later call fails. */
typedef int (*maia_http_body_sink_fn)(void *context, const uint8_t *data,
                                      size_t length);

/* Performs a bounded HTTP/1.0 GET over a nonblocking IPv4 lwIP socket.
 * server_ipv4 is in network byte order; host is used in the Host header.
 * path must be origin-form (start with '/') and contain printable ASCII
 * without spaces or fragments. timeout_ms (1..60000) bounds the socket
 * operation, subject to scheduler/mailbox delays. The stream function enforces
 * max_body_bytes and calls body_sink with binary chunks; the buffering wrapper
 * writes to caller-owned body and does not NUL-terminate it.
 * Content-Length, connection-close framing, and a single
 * Transfer-Encoding: chunked are supported. Other transfer encodings,
 * duplicate Transfer-Encoding fields, and responses combining
 * Transfer-Encoding with Content-Length are rejected. Chunk trailers are
 * validated and ignored. Same-origin redirects (301, 302, 303, 307, 308) are
 * followed for at most five hops; cross-origin/protocol redirects, invalid or
 * missing Location fields, and excess hops return redirect errors. TLS is not
 * supported. Other final HTTP status lines from 200 through 599 are returned
 * as successful exchanges.
 *
 * Task context only; not ISR-safe. Returns MAIA_HTTP_GET_OK or a negative
 * maia_http_get_result_t value. After arguments validate, response is zeroed
 * before network I/O and remains zero on failure. Invalid arguments leave a
 * non-null response object unchanged.
 */
maia_http_get_result_t maia_http_get_ipv4_stream(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t max_body_bytes,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response);

/* Buffering convenience wrapper over maia_http_get_ipv4_stream. */
maia_http_get_result_t maia_http_get_ipv4(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, uint8_t *body, size_t body_capacity,
    maia_http_response_t *response);

#ifdef __cplusplus
}
#endif

#endif
