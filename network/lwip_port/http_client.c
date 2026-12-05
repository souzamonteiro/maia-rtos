#include <maia/kernel.h>
#include <maia/network/http_client.h>

#include "lwip/inet.h"
#include "lwip/sockets.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#define HTTP_HEADER_MAX_BYTES 1024U
#define HTTP_REQUEST_MAX_BYTES 640U
#define HTTP_RECEIVE_CHUNK_BYTES 256U
#define HTTP_HOST_MAX_BYTES 253U
#define HTTP_PATH_MAX_BYTES 255U

static int http_host_valid(const char *host) {
    if (host == NULL) return 0;
    size_t length = strlen(host);
    if (length == 0U || length > HTTP_HOST_MAX_BYTES) return 0;
    for (size_t i = 0U; i < length; ++i) {
        char ch = host[i];
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '.' || ch == '-'))
            return 0;
    }
    return 1;
}

static int http_path_valid(const char *path) {
    if (path == NULL || path[0] != '/') return 0;
    size_t length = strlen(path);
    if (length == 0U || length > HTTP_PATH_MAX_BYTES) return 0;
    for (size_t i = 0U; i < length; ++i) {
        unsigned char ch = (unsigned char)path[i];
        if (ch < 0x21U || ch > 0x7EU || ch == '#' || ch == '\\') return 0;
    }
    return 1;
}

static int http_wait(int socket_fd, int want_write, uint64_t deadline_us) {
    for (;;) {
        uint64_t now = maia_time_us();
        if (now >= deadline_us) return 0;
        uint64_t remaining_us = deadline_us - now;
        struct timeval timeout = {
            .tv_sec = (long)(remaining_us / UINT64_C(1000000)),
            .tv_usec = (long)(remaining_us % UINT64_C(1000000)),
        };
        fd_set descriptors;
        FD_ZERO(&descriptors);
        FD_SET(socket_fd, &descriptors);
        int ready = lwip_select(socket_fd + 1,
                                want_write ? NULL : &descriptors,
                                want_write ? &descriptors : NULL,
                                NULL, &timeout);
        if (ready > 0) return 1;
        if (ready == 0) return 0;
        if (errno != EINTR) return -1;
    }
}

static size_t http_find_crlf(const char *text, size_t start, size_t length) {
    for (size_t i = start; i + 1U < length; ++i) {
        if (text[i] == '\r' && text[i + 1U] == '\n') return i;
    }
    return SIZE_MAX;
}

static char http_ascii_lower(char ch) {
    if (ch >= 'A' && ch <= 'Z') return (char)(ch + ('a' - 'A'));
    return ch;
}

static int http_name_equals(const char *name, size_t length,
                            const char *expected) {
    size_t expected_length = strlen(expected);
    if (length != expected_length) return 0;
    for (size_t i = 0U; i < length; ++i) {
        if (http_ascii_lower(name[i]) != expected[i]) return 0;
    }
    return 1;
}

static int http_parse_content_length(const char *value, size_t length,
                                     size_t *content_length) {
    size_t i = 0U;
    while (i < length && (value[i] == ' ' || value[i] == '\t')) ++i;
    if (i == length || value[i] < '0' || value[i] > '9') return 0;

    size_t parsed = 0U;
    while (i < length && value[i] >= '0' && value[i] <= '9') {
        size_t digit = (size_t)(value[i] - '0');
        if (parsed > (SIZE_MAX - digit) / 10U) return 0;
        parsed = parsed * 10U + digit;
        ++i;
    }
    while (i < length && (value[i] == ' ' || value[i] == '\t')) ++i;
    if (i != length) return 0;
    *content_length = parsed;
    return 1;
}

static int http_parse_headers(const char *header, size_t length,
                              uint16_t *status_code, int *has_content_length,
                              size_t *content_length) {
    size_t status_end = http_find_crlf(header, 0U, length);
    if (status_end == SIZE_MAX || status_end < 12U ||
        (memcmp(header, "HTTP/1.0 ", 9U) != 0 &&
         memcmp(header, "HTTP/1.1 ", 9U) != 0) ||
        header[9] < '2' || header[9] > '5' ||
        header[10] < '0' || header[10] > '9' ||
        header[11] < '0' || header[11] > '9' ||
        (status_end > 12U && header[12] != ' '))
        return MAIA_HTTP_GET_ERR_RESPONSE;

    *status_code = (uint16_t)((uint16_t)(header[9] - '0') * 100U +
                              (uint16_t)(header[10] - '0') * 10U +
                              (uint16_t)(header[11] - '0'));
    *has_content_length = 0;
    *content_length = 0U;

    size_t position = status_end + 2U;
    while (position < length) {
        size_t line_end = http_find_crlf(header, position, length);
        if (line_end == SIZE_MAX || line_end == position)
            return MAIA_HTTP_GET_ERR_RESPONSE;
        if (header[position] == ' ' || header[position] == '\t')
            return MAIA_HTTP_GET_ERR_RESPONSE;
        size_t colon = position;
        while (colon < line_end && header[colon] != ':') ++colon;
        if (colon == position || colon == line_end)
            return MAIA_HTTP_GET_ERR_RESPONSE;

        size_t value_start = colon + 1U;
        while (value_start < line_end &&
               (header[value_start] == ' ' || header[value_start] == '\t'))
            ++value_start;
        size_t value_length = line_end - value_start;

        if (http_name_equals(header + position, colon - position,
                             "content-length")) {
            size_t parsed_length = 0U;
            if (!http_parse_content_length(header + value_start, value_length,
                                           &parsed_length) ||
                (*has_content_length && parsed_length != *content_length))
                return MAIA_HTTP_GET_ERR_RESPONSE;
            *has_content_length = 1;
            *content_length = parsed_length;
        } else if (http_name_equals(header + position, colon - position,
                                    "transfer-encoding")) {
            return MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING;
        }
        position = line_end + 2U;
    }
    return MAIA_HTTP_GET_OK;
}

static maia_http_get_result_t http_deliver_body(
    const uint8_t *data, size_t length, size_t max_body_bytes,
    size_t *body_length, maia_http_body_sink_fn body_sink,
    void *body_sink_context) {
    if (length > max_body_bytes - *body_length)
        return MAIA_HTTP_GET_ERR_BODY_TOO_LARGE;
    if (length != 0U && body_sink(body_sink_context, data, length) != 0)
        return MAIA_HTTP_GET_ERR_SINK;
    *body_length += length;
    return MAIA_HTTP_GET_OK;
}

static maia_http_get_result_t http_receive(
    int socket_fd, uint64_t deadline_us, size_t max_body_bytes,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response) {
    char header[HTTP_HEADER_MAX_BYTES];
    uint8_t received[HTTP_RECEIVE_CHUNK_BYTES];
    size_t header_length = 0U;
    size_t body_length = 0U;
    size_t expected_body_length = 0U;
    uint16_t status_code = 0U;
    int has_content_length = 0;
    int headers_complete = 0;

    for (;;) {
        int ready = http_wait(socket_fd, 0, deadline_us);
        if (ready == 0) return MAIA_HTTP_GET_ERR_TIMEOUT;
        if (ready < 0) return MAIA_HTTP_GET_ERR_RESPONSE;

        ssize_t count = lwip_recv(socket_fd, received, sizeof(received), 0);
        if (count < 0) {
            if (errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR)
                continue;
            return MAIA_HTTP_GET_ERR_RESPONSE;
        }
        if (count == 0) {
            if (!headers_complete ||
                (has_content_length && body_length != expected_body_length))
                return MAIA_HTTP_GET_ERR_RESPONSE;
            response->status_code = status_code;
            response->body_length = body_length;
            return MAIA_HTTP_GET_OK;
        }

        size_t i = 0U;
        while (i < (size_t)count) {
            if (!headers_complete) {
                if (header_length == sizeof(header))
                    return MAIA_HTTP_GET_ERR_HEADER_TOO_LARGE;
                header[header_length++] = (char)received[i++];
                if (received[i - 1U] == 0U)
                    return MAIA_HTTP_GET_ERR_RESPONSE;
                if (header_length < 4U ||
                    memcmp(header + header_length - 4U, "\r\n\r\n", 4U) != 0)
                    continue;

                int parse_result = http_parse_headers(
                    header, header_length - 2U, &status_code,
                    &has_content_length, &expected_body_length);
                if (parse_result != MAIA_HTTP_GET_OK)
                    return (maia_http_get_result_t)parse_result;
                if (has_content_length &&
                    expected_body_length > max_body_bytes)
                    return MAIA_HTTP_GET_ERR_BODY_TOO_LARGE;
                headers_complete = 1;
                if (has_content_length && expected_body_length == 0U) {
                    response->status_code = status_code;
                    response->body_length = 0U;
                    return MAIA_HTTP_GET_OK;
                }
                continue;
            }

            size_t body_count = (size_t)count - i;
            if (has_content_length) {
                size_t remaining = expected_body_length - body_length;
                if (body_count > remaining) body_count = remaining;
            }
            maia_http_get_result_t sink_result = http_deliver_body(
                received + i, body_count, max_body_bytes, &body_length,
                body_sink, body_sink_context);
            if (sink_result != MAIA_HTTP_GET_OK) return sink_result;
            if (maia_time_us() >= deadline_us)
                return MAIA_HTTP_GET_ERR_TIMEOUT;
            if (has_content_length && body_length == expected_body_length) {
                response->status_code = status_code;
                response->body_length = body_length;
                return MAIA_HTTP_GET_OK;
            }
            i = (size_t)count;
        }
    }
}

maia_http_get_result_t maia_http_get_ipv4_stream(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t max_body_bytes,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response) {
    if (server_ipv4 == 0U || !http_host_valid(host) || port == 0U ||
        !http_path_valid(path) || timeout_ms == 0U || timeout_ms > 60000U ||
        body_sink == NULL || response == NULL)
        return MAIA_HTTP_GET_ERR_ARGUMENT;

    response->status_code = 0U;
    response->body_length = 0U;

    char request[HTTP_REQUEST_MAX_BYTES];
    int request_length;
    if (port == 80U) {
        request_length = snprintf(request, sizeof(request),
                                  "GET %s HTTP/1.0\r\nHost: %s\r\n"
                                  "Connection: close\r\nAccept: */*\r\n"
                                  "Accept-Encoding: identity\r\n\r\n",
                                  path, host);
    } else {
        request_length = snprintf(request, sizeof(request),
                                  "GET %s HTTP/1.0\r\nHost: %s:%u\r\n"
                                  "Connection: close\r\nAccept: */*\r\n"
                                  "Accept-Encoding: identity\r\n\r\n",
                                  path, host, (unsigned)port);
    }
    if (request_length <= 0 ||
        (size_t)request_length >= sizeof(request))
        return MAIA_HTTP_GET_ERR_ARGUMENT;

    int socket_fd = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd < 0) return MAIA_HTTP_GET_ERR_CONNECT;

    maia_http_get_result_t result = MAIA_HTTP_GET_ERR_CONNECT;
    uint64_t deadline_us =
        maia_time_us() + (uint64_t)timeout_ms * UINT64_C(1000);
    uint8_t nonblocking = 1U;
    if (lwip_ioctl(socket_fd, FIONBIO, &nonblocking) != 0) goto cleanup;

    struct sockaddr_in endpoint;
    memset(&endpoint, 0, sizeof(endpoint));
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = lwip_htons(port);
    endpoint.sin_addr.s_addr = server_ipv4;
    int connected = lwip_connect(socket_fd,
                                 (const struct sockaddr *)&endpoint,
                                 sizeof(endpoint));
    if (connected != 0) {
        if (errno != EINPROGRESS && errno != EWOULDBLOCK) goto cleanup;
        int ready = http_wait(socket_fd, 1, deadline_us);
        if (ready == 0) {
            result = MAIA_HTTP_GET_ERR_TIMEOUT;
            goto cleanup;
        }
        if (ready < 0) goto cleanup;
        int socket_error = 0;
        socklen_t error_length = sizeof(socket_error);
        if (lwip_getsockopt(socket_fd, SOL_SOCKET, SO_ERROR, &socket_error,
                            &error_length) != 0 || socket_error != 0)
            goto cleanup;
    }

    size_t sent = 0U;
    while (sent < (size_t)request_length) {
        int ready = http_wait(socket_fd, 1, deadline_us);
        if (ready == 0) {
            result = MAIA_HTTP_GET_ERR_TIMEOUT;
            goto cleanup;
        }
        if (ready < 0) {
            result = MAIA_HTTP_GET_ERR_SEND;
            goto cleanup;
        }
        ssize_t count = lwip_send(socket_fd, request + sent,
                                  (size_t)request_length - sent, 0);
        if (count > 0) {
            sent += (size_t)count;
        } else if (count < 0 &&
                   (errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR)) {
            continue;
        } else {
            result = MAIA_HTTP_GET_ERR_SEND;
            goto cleanup;
        }
    }

    result = http_receive(socket_fd, deadline_us, max_body_bytes, body_sink,
                          body_sink_context, response);

cleanup:
    if (lwip_close(socket_fd) != 0 && result == MAIA_HTTP_GET_OK)
        result = MAIA_HTTP_GET_ERR_CLOSE;
    if (result != MAIA_HTTP_GET_OK) {
        response->status_code = 0U;
        response->body_length = 0U;
    }
    return result;
}

typedef struct {
    uint8_t *body;
    size_t body_length;
} http_buffer_sink_context_t;

static int http_buffer_sink(void *context, const uint8_t *data,
                            size_t length) {
    http_buffer_sink_context_t *buffer = context;
    if (length > SIZE_MAX - buffer->body_length) return -1;
    memcpy(buffer->body + buffer->body_length, data, length);
    buffer->body_length += length;
    return 0;
}

maia_http_get_result_t maia_http_get_ipv4(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, uint8_t *body, size_t body_capacity,
    maia_http_response_t *response) {
    if (body_capacity != 0U && body == NULL)
        return MAIA_HTTP_GET_ERR_ARGUMENT;
    http_buffer_sink_context_t context = {body, 0U};
    return maia_http_get_ipv4_stream(
        server_ipv4, host, port, path, timeout_ms, body_capacity,
        http_buffer_sink, &context, response);
}
