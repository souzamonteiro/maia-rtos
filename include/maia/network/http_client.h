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
    MAIA_HTTP_GET_ERR_REDIRECT_LIMIT = -15,
    MAIA_HTTP_GET_ERR_SESSION = -16
} maia_http_get_result_t;

typedef struct {
    uint16_t status_code;
    size_t body_length;
} maia_http_response_t;

#define MAIA_HTTP_SESSION_STORAGE_BYTES 280U
typedef struct {
    uintptr_t _alignment;
    uint8_t _storage[MAIA_HTTP_SESSION_STORAGE_BYTES];
} maia_http_session_t;
#define MAIA_HTTP_SESSION_INITIALIZER {0U, {0U}}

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

/* Caller-owned HTTP/1.1 session. Initialize with
 * MAIA_HTTP_SESSION_INITIALIZER and do not copy or modify the object while it
 * is in use. The session is bound to the supplied IPv4 address, host and port;
 * it performs sequential requests only.
 * It reuses the connection only after a complete Content-Length, chunked, or
 * bodyless response that permits persistence. A close-delimited response,
 * Connection: close, redirect, or exchange error closes the session.
 *
 * Task context only; not ISR-safe. Each operation has its own bounded timeout
 * (1..60000 ms), subject to scheduler/mailbox delays. The session does not
 * follow redirects; a redirect status is returned and the connection is
 * closed. Call close before reinitializing or discarding an open session.
 */
maia_http_get_result_t maia_http_session_open(
    maia_http_session_t *session, uint32_t server_ipv4, const char *host,
    uint16_t port, uint32_t timeout_ms);
maia_http_get_result_t maia_http_session_get_stream(
    maia_http_session_t *session, const char *path, uint32_t timeout_ms,
    size_t max_body_bytes, maia_http_body_sink_fn body_sink,
    void *body_sink_context, maia_http_response_t *response);
maia_http_get_result_t maia_http_session_get(
    maia_http_session_t *session, const char *path, uint32_t timeout_ms,
    uint8_t *body, size_t body_capacity, maia_http_response_t *response);
int maia_http_session_is_open(const maia_http_session_t *session);
maia_http_get_result_t maia_http_session_close(
    maia_http_session_t *session);

#ifdef __cplusplus
}
#endif

#endif
