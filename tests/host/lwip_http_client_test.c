#include <maia/network/http_client.h>

#include "http_client_internal.h"
#include "lwip/sockets.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HTTP_REQUEST_TEST_CAPACITY 768U
#define HTTP_RESPONSE_SEQUENCE_CAPACITY 8U

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

static const uint8_t *g_response;
static size_t g_response_length;
static size_t g_response_position;
static const uint8_t *g_responses[HTTP_RESPONSE_SEQUENCE_CAPACITY];
static size_t g_response_lengths[HTTP_RESPONSE_SEQUENCE_CAPACITY];
static unsigned g_response_count;
static size_t g_receive_chunk;
static char g_request[HTTP_REQUEST_TEST_CAPACITY];
static size_t g_request_length;
static uint64_t g_now_us;
static int g_close_result;
static int g_timeout_reads;
static unsigned g_close_calls;
static unsigned g_socket_calls;

uint64_t maia_time_us(void) {
    return g_now_us;
}

int lwip_socket(int domain, int type, int protocol) {
    CHECK(domain == AF_INET);
    CHECK(type == SOCK_STREAM);
    CHECK(protocol == IPPROTO_TCP);
    CHECK(g_socket_calls < g_response_count);
    g_response = g_responses[g_socket_calls];
    g_response_length = g_response_lengths[g_socket_calls];
    g_response_position = 0U;
    ++g_socket_calls;
    return 3;
}

int lwip_ioctl(int socket_fd, long command, void *argument) {
    CHECK(socket_fd == 3);
    CHECK(command == FIONBIO);
    CHECK(argument != NULL && *(const uint8_t *)argument == 1U);
    return 0;
}

int lwip_connect(int socket_fd, const struct sockaddr *address,
                 socklen_t address_length) {
    CHECK(socket_fd == 3);
    CHECK(address != NULL);
    CHECK(address_length == sizeof(struct sockaddr_in));
    const struct sockaddr_in *endpoint = (const struct sockaddr_in *)address;
    CHECK(endpoint->sin_family == AF_INET);
    CHECK(endpoint->sin_addr.s_addr == UINT32_C(0x0100007F));
    CHECK(endpoint->sin_port != 0U);
    errno = EINPROGRESS;
    return -1;
}

int lwip_getsockopt(int socket_fd, int level, int option, void *value,
                    socklen_t *length) {
    CHECK(socket_fd == 3);
    CHECK(level == SOL_SOCKET);
    CHECK(option == SO_ERROR);
    CHECK(value != NULL && length != NULL);
    CHECK(*length == sizeof(int));
    *(int *)value = 0;
    return 0;
}

int lwip_select(int max_fd, fd_set *read_set, fd_set *write_set,
                fd_set *error_set, struct timeval *timeout) {
    CHECK(max_fd == 4);
    CHECK(error_set == NULL);
    CHECK(timeout != NULL);
    if (read_set != NULL) {
        CHECK(FD_ISSET(3, read_set));
        if (g_timeout_reads) {
            g_now_us += (uint64_t)timeout->tv_sec * UINT64_C(1000000) +
                        (uint64_t)timeout->tv_usec;
            return 0;
        }
        if (g_response_position == g_response_length) return 1;
        return 1;
    }
    CHECK(write_set != NULL && FD_ISSET(3, write_set));
    return 1;
}

ssize_t lwip_send(int socket_fd, const void *data, size_t length, int flags) {
    CHECK(socket_fd == 3);
    CHECK(flags == 0);
    size_t count = length > 7U ? 7U : length;
    CHECK(g_request_length + count < sizeof(g_request));
    memcpy(g_request + g_request_length, data, count);
    g_request_length += count;
    return (ssize_t)count;
}

ssize_t lwip_recv(int socket_fd, void *buffer, size_t length, int flags) {
    CHECK(socket_fd == 3);
    CHECK(flags == 0);
    if (g_response_position == g_response_length) return 0;
    size_t count = g_response_length - g_response_position;
    if (count > length) count = length;
    if (count > g_receive_chunk) count = g_receive_chunk;
    memcpy(buffer, g_response + g_response_position, count);
    g_response_position += count;
    return (ssize_t)count;
}

int lwip_close(int socket_fd) {
    CHECK(socket_fd == 3);
    ++g_close_calls;
    return g_close_result;
}

static void reset_test(const char *response, size_t receive_chunk) {
    memset(g_responses, 0, sizeof(g_responses));
    memset(g_response_lengths, 0, sizeof(g_response_lengths));
    g_responses[0] = (const uint8_t *)response;
    g_response_lengths[0] = response == NULL ? 0U : strlen(response);
    g_response_count = 1U;
    g_response = g_responses[0];
    g_response_length = g_response_lengths[0];
    g_response_position = 0U;
    g_receive_chunk = receive_chunk == 0U ? 1U : receive_chunk;
    g_request_length = 0U;
    memset(g_request, 0, sizeof(g_request));
    g_now_us = UINT64_C(1000000);
    g_close_result = 0;
    g_timeout_reads = 0;
    g_close_calls = 0U;
    g_socket_calls = 0U;
}

static void reset_test_bytes(const uint8_t *response, size_t response_length,
                            size_t receive_chunk) {
    memset(g_responses, 0, sizeof(g_responses));
    memset(g_response_lengths, 0, sizeof(g_response_lengths));
    g_responses[0] = response;
    g_response_lengths[0] = response_length;
    g_response_count = 1U;
    g_response = response;
    g_response_length = response_length;
    g_response_position = 0U;
    g_receive_chunk = receive_chunk == 0U ? 1U : receive_chunk;
    g_request_length = 0U;
    memset(g_request, 0, sizeof(g_request));
    g_now_us = UINT64_C(1000000);
    g_close_result = 0;
    g_timeout_reads = 0;
    g_close_calls = 0U;
    g_socket_calls = 0U;
}

static void set_sequence_response(unsigned index, const char *response) {
    CHECK(index < HTTP_RESPONSE_SEQUENCE_CAPACITY);
    g_responses[index] = (const uint8_t *)response;
    g_response_lengths[index] = strlen(response);
    if (g_response_count <= index) g_response_count = index + 1U;
}

static void set_session_response(const char *response) {
    g_response = (const uint8_t *)response;
    g_response_length = strlen(response);
    g_response_position = 0U;
}

typedef struct {
    uint8_t bytes[32];
    size_t length;
    unsigned calls;
} body_capture_t;

static int capture_body(void *context, const uint8_t *data, size_t length) {
    body_capture_t *capture = context;
    if (length > sizeof(capture->bytes) - capture->length) return -1;
    memcpy(capture->bytes + capture->length, data, length);
    capture->length += length;
    ++capture->calls;
    return 0;
}

static int reject_body(void *context, const uint8_t *data, size_t length) {
    unsigned *calls = context;
    CHECK(data != NULL && length != 0U);
    ++*calls;
    return -1;
}

static int slow_body(void *context, const uint8_t *data, size_t length) {
    (void)context;
    CHECK(data != NULL && length != 0U);
    g_now_us += UINT64_C(1001000);
    return 0;
}

static maia_http_get_result_t get_port(const char *host, const char *path,
                                       uint16_t port, uint8_t *body,
                                       size_t body_capacity,
                                       maia_http_response_t *response) {
    return maia_http_get_ipv4(UINT32_C(0x0100007F), host, port, path, 1000U,
                              body, body_capacity, response);
}

static maia_http_get_result_t get(const char *host, const char *path,
                                  uint8_t *body, size_t body_capacity,
                                  maia_http_response_t *response) {
    return get_port(host, path, 80U, body, body_capacity, response);
}

static maia_http_get_result_t get_stream(
    const char *host, const char *path, uint16_t port, size_t max_body_bytes,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response) {
    return maia_http_get_ipv4_stream(
        UINT32_C(0x0100007F), host, port, path, 1000U, max_body_bytes,
        body_sink, body_sink_context, response);
}

int main(void) {
    uint8_t body[16];
    maia_http_response_t response = {0U, 0U};
    char oversized_header[1100];
    static const char binary_prefix[] =
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n";
    uint8_t binary_response[sizeof(binary_prefix) - 1U + 5U];
    body_capture_t capture = {{0U}, 0U, 0U};
    char resolved_path[MAIA_HTTP_PATH_MAX_BYTES + 1U];

    CHECK(maia_http_status_is_redirect(301U));
    CHECK(maia_http_status_is_redirect(302U));
    CHECK(maia_http_status_is_redirect(303U));
    CHECK(maia_http_status_is_redirect(307U));
    CHECK(maia_http_status_is_redirect(308U));
    CHECK(!maia_http_status_is_redirect(300U));
    CHECK(!maia_http_status_is_redirect(200U));
    CHECK(maia_http_redirect_resolve(
        "http", "example.com", 80U, "/dir/sub/start?old=1",
        "../final?x=1", resolved_path, sizeof(resolved_path)));
    CHECK(strcmp(resolved_path, "/dir/final?x=1") == 0);
    CHECK(maia_http_redirect_resolve(
        "http", "example.com", 80U, "/start",
        "http://EXAMPLE.com:80/a/../final", resolved_path,
        sizeof(resolved_path)));
    CHECK(strcmp(resolved_path, "/final") == 0);
    CHECK(maia_http_redirect_resolve(
        "https", "example.com", 443U, "/dir/start?old=1", "?new=2",
        resolved_path, sizeof(resolved_path)));
    CHECK(strcmp(resolved_path, "/dir/start?new=2") == 0);
    CHECK(maia_http_redirect_resolve(
        "http", "example.com", 80U, "/dir/start?old=1", "#fragment",
        resolved_path, sizeof(resolved_path)));
    CHECK(strcmp(resolved_path, "/dir/start?old=1") == 0);
    CHECK(!maia_http_redirect_resolve(
        "http", "example.com", 80U, "/", "http://other.example/",
        resolved_path, sizeof(resolved_path)));
    CHECK(!maia_http_redirect_resolve(
        "http", "example.com", 8080U, "/", "http://example.com/",
        resolved_path, sizeof(resolved_path)));
    CHECK(!maia_http_redirect_resolve(
        "https", "example.com", 443U, "/", "http://example.com/",
        resolved_path, sizeof(resolved_path)));
    CHECK(!maia_http_redirect_resolve(
        "http", "example.com", 80U, "/", "//user@example.com/",
        resolved_path, sizeof(resolved_path)));

    reset_test("HTTP/1.1 200 OK\r\ncOnTeNt-LeNgTh: 5\r\n"
               "Content-Type: text/plain\r\n\r\nHello", 2U);
    CHECK(get("example.com", "/index?q=1", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 5U);
    CHECK(memcmp(body, "Hello", 5U) == 0);
    g_request[g_request_length] = '\0';
    CHECK(strstr(g_request, "GET /index?q=1 HTTP/1.0\r\n") == g_request);
    CHECK(strstr(g_request, "Host: example.com\r\n") != NULL);
    CHECK(strstr(g_request, "Accept-Encoding: identity\r\n") != NULL);
    CHECK(g_close_calls == 1U);

    reset_test("HTTP/1.1 302 Found\r\nLocation: ../final?x=1\r\n"
               "Content-Length: 3\r\n\r\nBAD", 64U);
    set_sequence_response(
        1U, "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK");
    capture.length = 0U;
    capture.calls = 0U;
    CHECK(get_stream("example.com", "/dir/sub/start?old=1", 80U, 16U,
                     capture_body, &capture, &response) == MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 2U);
    CHECK(capture.length == 2U && memcmp(capture.bytes, "OK", 2U) == 0);
    CHECK(g_socket_calls == 2U && g_close_calls == 2U);
    g_request[g_request_length] = '\0';
    CHECK(strstr(g_request, "GET /dir/sub/start?old=1 HTTP/1.0\r\n") ==
          g_request);
    CHECK(strstr(g_request, "GET /dir/final?x=1 HTTP/1.0\r\n") != NULL);

    reset_test("HTTP/1.1 301 Moved Permanently\r\n"
               "Location: http://EXAMPLE.com:80/a/../final\r\n\r\n",
               64U);
    set_sequence_response(
        1U, "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n");
    CHECK(get("example.com", "/start", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 204U && response.body_length == 0U);
    CHECK(g_socket_calls == 2U && g_close_calls == 2U);
    g_request[g_request_length] = '\0';
    CHECK(strstr(g_request, "GET /final HTTP/1.0\r\n") != NULL);

    reset_test("HTTP/1.1 302 Found\r\nLocation: https://example.com/\r\n"
               "\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_REDIRECT);
    CHECK(response.status_code == 0U && g_socket_calls == 1U &&
          g_close_calls == 1U);
    reset_test("HTTP/1.1 302 Found\r\nLocation: http://other.example/\r\n"
               "\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_REDIRECT);
    reset_test("HTTP/1.1 302 Found\r\nLocation: http://example.com:81/\r\n"
               "\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_REDIRECT);
    reset_test("HTTP/1.1 302 Found\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_REDIRECT);
    reset_test("HTTP/1.1 302 Found\r\nLocation: /one\r\n"
               "Location: /two\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_REDIRECT);

    reset_test("HTTP/1.1 302 Found\r\nLocation: /\r\n\r\n", 64U);
    for (unsigned i = 1U; i < HTTP_RESPONSE_SEQUENCE_CAPACITY; ++i)
        set_sequence_response(i, "HTTP/1.1 302 Found\r\nLocation: /\r\n\r\n");
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_REDIRECT_LIMIT);
    CHECK(response.status_code == 0U &&
          g_socket_calls == MAIA_HTTP_MAX_REDIRECTS + 1U &&
          g_close_calls == MAIA_HTTP_MAX_REDIRECTS + 1U);

    reset_test("HTTP/1.0 200 OK\r\nContent-Length: 0\r\n\r\n", 64U);
    CHECK(get_port("example.com", "/", 8080U, body, sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 0U);
    g_request[g_request_length] = '\0';
    CHECK(strstr(g_request, "Host: example.com:8080\r\n") != NULL);

    reset_test("HTTP/1.0 404 Not Found\r\n\r\nno route", 11U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 404U && response.body_length == 8U);
    CHECK(memcmp(body, "no route", 8U) == 0);

    capture.length = 0U;
    capture.calls = 0U;
    memcpy(binary_response, binary_prefix, sizeof(binary_prefix) - 1U);
    binary_response[sizeof(binary_prefix) - 1U] = 0x00U;
    binary_response[sizeof(binary_prefix)] = 0x01U;
    binary_response[sizeof(binary_prefix) + 1U] = 0x7FU;
    binary_response[sizeof(binary_prefix) + 2U] = 0x80U;
    binary_response[sizeof(binary_prefix) + 3U] = 0xFFU;
    reset_test_bytes(binary_response, sizeof(binary_response), 2U);
    CHECK(get_stream("example.com", "/", 80U, 5U, capture_body, &capture,
                     &response) == MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 5U);
    CHECK(capture.length == 5U && capture.calls >= 2U);
    CHECK(capture.bytes[0] == 0x00U && capture.bytes[1] == 0x01U &&
          capture.bytes[2] == 0x7FU && capture.bytes[3] == 0x80U &&
          capture.bytes[4] == 0xFFU);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n12345", 64U);
    capture.length = 0U;
    capture.calls = 0U;
    CHECK(get_stream("example.com", "/", 80U, 4U, capture_body, &capture,
                     &response) == MAIA_HTTP_GET_ERR_BODY_TOO_LARGE);
    CHECK(capture.length == 0U && response.status_code == 0U &&
          response.body_length == 0U);

    reset_test("HTTP/1.1 200 OK\r\n\r\n12345", 64U);
    CHECK(get_stream("example.com", "/", 80U, 4U, capture_body, &capture,
                     &response) == MAIA_HTTP_GET_ERR_BODY_TOO_LARGE);
    CHECK(capture.length == 0U && response.status_code == 0U);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 1\r\n\r\nx", 64U);
    unsigned rejected_chunks = 0U;
    CHECK(get_stream("example.com", "/", 80U, 4U, reject_body,
                     &rejected_chunks, &response) == MAIA_HTTP_GET_ERR_SINK);
    CHECK(rejected_chunks == 1U && response.status_code == 0U &&
          response.body_length == 0U && g_close_calls == 1U);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 1\r\n\r\nx", 64U);
    CHECK(get_stream("example.com", "/", 80U, 1U, slow_body, NULL,
                     &response) == MAIA_HTTP_GET_ERR_TIMEOUT);
    CHECK(response.status_code == 0U && response.body_length == 0U &&
          g_close_calls == 1U);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n"
               "content-length: 2\r\n\r\nOK", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 2U);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n"
               "content-length: 3\r\n\r\nOK", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("not an HTTP response\r\n\r\n", 32U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);
    CHECK(response.status_code == 0U && response.body_length == 0U);
    CHECK(g_close_calls == 1U);

    reset_test("HTTP/1.1 100 Continue\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n ignored\r\n\r\nOK",
               64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    const char oversized_prefix[] = "HTTP/1.1 200 OK\r\nX-Long: ";
    size_t oversized_length = sizeof(oversized_prefix) - 1U;
    memcpy(oversized_header, oversized_prefix, oversized_length);
    memset(oversized_header + oversized_length, 'a', 1000U);
    oversized_length += 1000U;
    memcpy(oversized_header + oversized_length, "\r\n\r\n", 4U);
    oversized_header[oversized_length + 4U] = '\0';
    reset_test(oversized_header, 128U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_HEADER_TOO_LARGE);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "5\r\nHello\r\n0\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 5U &&
          memcmp(body, "Hello", 5U) == 0);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: Chunked \r\n\r\n"
               "4;name=value\r\nWiki\r\n5\r\npedia\r\n0\r\n"
               "X-Checksum: ok\r\n\r\n", 1U);
    capture.length = 0U;
    capture.calls = 0U;
    CHECK(get_stream("example.com", "/", 80U, 16U, capture_body, &capture,
                     &response) == MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 9U);
    CHECK(capture.length == 9U &&
          memcmp(capture.bytes, "Wikipedia", 9U) == 0);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "0\r\n\r\n", 3U);
    capture.length = 0U;
    capture.calls = 0U;
    CHECK(get_stream("example.com", "/", 80U, 0U, capture_body, &capture,
                     &response) == MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 0U &&
          capture.length == 0U && capture.calls == 0U);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "9\r\n", 64U);
    capture.length = 0U;
    capture.calls = 0U;
    CHECK(get_stream("example.com", "/", 80U, 8U, capture_body, &capture,
                     &response) == MAIA_HTTP_GET_ERR_BODY_TOO_LARGE);
    CHECK(capture.length == 0U && response.status_code == 0U &&
          response.body_length == 0U && g_close_calls == 1U);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "z\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);
    CHECK(response.status_code == 0U && response.body_length == 0U);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "fffffffffffffffff\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "1\r\nxX\n0\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);
    CHECK(response.status_code == 0U && response.body_length == 0U);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "0\r\nContent-Length: 0\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "0\r\n invalid trailer\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: gzip, chunked\r\n\r\n",
               64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING);

    reset_test("HTTP/1.0 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "0\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_UNSUPPORTED_ENCODING);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n"
               "transfer-encoding: chunked\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
               "1\r\nx\r\n0\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n"
               "Transfer-Encoding: chunked\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 17\r\n\r\n", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_BODY_TOO_LARGE);

    reset_test("HTTP/1.0 200 OK\r\n\r\n0123456789abcdefg", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_BODY_TOO_LARGE);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nHi", 64U);
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK", 64U);
    g_close_result = -1;
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_CLOSE);
    CHECK(response.status_code == 0U && response.body_length == 0U);

    reset_test("HTTP/1.1 200 OK\r\n\r\n", 64U);
    g_timeout_reads = 1;
    CHECK(get("example.com", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_TIMEOUT);
    CHECK(g_close_calls == 1U);

    reset_test(NULL, 64U);
    response.status_code = 201U;
    response.body_length = 3U;
    CHECK(get("bad host", "/", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_ARGUMENT);
    CHECK(response.status_code == 201U && response.body_length == 3U);
    CHECK(get("example.com", "relative", body, sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_ARGUMENT);
    CHECK(get("example.com", "/x\r\nHost:bad", body, sizeof(body),
              &response) == MAIA_HTTP_GET_ERR_ARGUMENT);
    CHECK(g_socket_calls == 0U);

    maia_http_session_t session = MAIA_HTTP_SESSION_INITIALIZER;
    reset_test("HTTP/1.1 204 No Content\r\n\r\n", 64U);
    CHECK(maia_http_session_open(&session, UINT32_C(0x0100007F),
                                 "example.com", 80U, 1000U) ==
          MAIA_HTTP_GET_OK);
    CHECK(maia_http_session_is_open(&session));
    CHECK(maia_http_session_get(&session, "/first", 1000U, body,
                                sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 204U && response.body_length == 0U);
    CHECK(maia_http_session_is_open(&session) && g_socket_calls == 1U &&
          g_close_calls == 0U);

    set_session_response(
        "HTTP/1.1 200 OK\r\nContent-Length: 6\r\n"
        "Connection: keep-alive, close\r\n\r\nSecond");
    CHECK(maia_http_session_get(&session, "/second", 1000U, body,
                                sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(response.status_code == 200U && response.body_length == 6U);
    CHECK(memcmp(body, "Second", 6U) == 0);
    CHECK(!maia_http_session_is_open(&session));
    CHECK(g_socket_calls == 1U && g_close_calls == 1U);
    g_request[g_request_length] = '\0';
    CHECK(strstr(g_request, "GET /first HTTP/1.1\r\n") == g_request);
    CHECK(strstr(g_request, "GET /second HTTP/1.1\r\n") != NULL);
    CHECK(strstr(g_request, "Connection: keep-alive\r\n") != NULL);
    CHECK(maia_http_session_get(&session, "/third", 1000U, body,
                                sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_SESSION);
    CHECK(response.status_code == 0U && response.body_length == 0U);
    CHECK(maia_http_session_close(&session) == MAIA_HTTP_GET_OK);
    CHECK(g_close_calls == 1U);

    reset_test("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nFirst", 64U);
    CHECK(maia_http_session_open(&session, UINT32_C(0x0100007F),
                                 "example.com", 80U, 1000U) ==
          MAIA_HTTP_GET_OK);
    CHECK(maia_http_session_get(&session, "/first", 1000U, body,
                                sizeof(body), &response) ==
          MAIA_HTTP_GET_OK);
    CHECK(maia_http_session_is_open(&session) && g_close_calls == 0U);
    set_session_response(
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nabc");
    CHECK(maia_http_session_get(&session, "/broken", 1000U, body,
                                sizeof(body), &response) ==
          MAIA_HTTP_GET_ERR_RESPONSE);
    CHECK(!maia_http_session_is_open(&session));
    CHECK(response.status_code == 0U && response.body_length == 0U);
    CHECK(g_socket_calls == 1U && g_close_calls == 1U);

    puts("lwip_http_client_test: PASS");
    return 0;
}
