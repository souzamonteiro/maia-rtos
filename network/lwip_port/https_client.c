#include <maia/boards/tab5_network_time.h>
#include <maia/kernel.h>
#include <maia/network/https_client.h>
#include <maia/services/entropy.h>

#include "http_client_internal.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#if defined(MAIA_DIAGNOSTIC_HTTPS_TIMING)
#include <maia/console.h>
#include <stdio.h>
#endif

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/platform_time.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

typedef struct {
    int socket_fd;
    uint64_t deadline_us;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config config;
    mbedtls_x509_crt ca;
} https_session_t;

static int https_host_valid(const char *host) {
    if (host == NULL) return 0;
    size_t length = strlen(host);
    if (length == 0U || length > 253U) return 0;
    for (size_t i = 0U; i < length; ++i) {
        char ch = host[i];
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '.' || ch == '-'))
            return 0;
    }
    return 1;
}

static int https_path_valid(const char *path) {
    if (path == NULL || path[0] != '/') return 0;
    size_t length = strlen(path);
    if (length == 0U || length > 255U) return 0;
    for (size_t i = 0U; i < length; ++i) {
        unsigned char ch = (unsigned char)path[i];
        if (ch < 0x21U || ch > 0x7EU || ch == '#' || ch == '\\') return 0;
    }
    return 1;
}

time_t maia_mbedtls_time_now(time_t *timer) {
    uint64_t seconds = 0U;
    if (maia_tab5_network_time_get_unix_seconds(&seconds) != 0) return 0;
    time_t converted = (time_t)seconds;
    if (converted < 0 || (uint64_t)converted != seconds) return 0;
    if (timer != NULL) *timer = converted;
    return converted;
}

mbedtls_ms_time_t mbedtls_ms_time(void) {
    uint64_t milliseconds = maia_time_us() / UINT64_C(1000);
    if (milliseconds > (uint64_t)INT64_MAX) return INT64_MAX;
    return (mbedtls_ms_time_t)milliseconds;
}

static int https_wait(https_session_t *session, int want_write) {
    for (;;) {
        uint64_t now = maia_time_us();
        if (now >= session->deadline_us) return 0;
        uint64_t remaining_us = session->deadline_us - now;
        struct timeval timeout = {
            .tv_sec = (long)(remaining_us / UINT64_C(1000000)),
            .tv_usec = (long)(remaining_us % UINT64_C(1000000)),
        };
        fd_set descriptors;
        FD_ZERO(&descriptors);
        FD_SET(session->socket_fd, &descriptors);
        int ready = lwip_select(
            session->socket_fd + 1,
            want_write ? NULL : &descriptors,
            want_write ? &descriptors : NULL, NULL, &timeout);
        if (ready > 0) return 1;
        if (ready == 0) return 0;
        if (errno != EINTR) return -1;
    }
}

static int https_socket_connect(https_session_t *session,
                                uint32_t server_ipv4, uint16_t port) {
    session->socket_fd = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (session->socket_fd < 0) return MAIA_HTTP_GET_ERR_CONNECT;

    uint8_t nonblocking = 1U;
    if (lwip_ioctl(session->socket_fd, FIONBIO, &nonblocking) != 0)
        return MAIA_HTTP_GET_ERR_CONNECT;

    struct sockaddr_in endpoint;
    memset(&endpoint, 0, sizeof(endpoint));
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = lwip_htons(port);
    endpoint.sin_addr.s_addr = server_ipv4;
    int connected = lwip_connect(session->socket_fd,
                                 (const struct sockaddr *)&endpoint,
                                 sizeof(endpoint));
    if (connected == 0) return MAIA_HTTP_GET_OK;
    if (errno != EINPROGRESS && errno != EWOULDBLOCK)
        return MAIA_HTTP_GET_ERR_CONNECT;

    int ready = https_wait(session, 1);
    if (ready == 0) return MAIA_HTTP_GET_ERR_TIMEOUT;
    if (ready < 0) return MAIA_HTTP_GET_ERR_CONNECT;

    int socket_error = 0;
    socklen_t error_length = sizeof(socket_error);
    if (lwip_getsockopt(session->socket_fd, SOL_SOCKET, SO_ERROR, &socket_error,
                        &error_length) != 0 || socket_error != 0)
        return MAIA_HTTP_GET_ERR_CONNECT;
    return MAIA_HTTP_GET_OK;
}

static int https_ssl_send(void *context, const unsigned char *data,
                          size_t length) {
    https_session_t *session = context;
    int count = lwip_send(session->socket_fd, data, length, 0);
    if (count > 0) return count;
    if (count < 0 &&
        (errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR))
        return MBEDTLS_ERR_SSL_WANT_WRITE;
    return MBEDTLS_ERR_NET_SEND_FAILED;
}

static int https_ssl_recv(void *context, unsigned char *data, size_t length) {
    https_session_t *session = context;
    int count = lwip_recv(session->socket_fd, data, length, 0);
    if (count > 0) return count;
    if (count == 0) return 0;
    if (errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR)
        return MBEDTLS_ERR_SSL_WANT_READ;
    return MBEDTLS_ERR_NET_RECV_FAILED;
}

static int https_transport_wait(void *context, int want_write,
                                uint64_t deadline_us) {
    https_session_t *session = context;
    (void)want_write;
    if (deadline_us < session->deadline_us) session->deadline_us = deadline_us;
    return maia_time_us() < session->deadline_us ? 1 : 0;
}

static ssize_t https_transport_send(void *context, const void *data,
                                    size_t length) {
    https_session_t *session = context;
    for (;;) {
        int result = mbedtls_ssl_write(&session->ssl, data, length);
        if (result > 0) return result;
        if (result == MBEDTLS_ERR_SSL_WANT_READ ||
            result == MBEDTLS_ERR_SSL_WANT_WRITE) {
            int ready = https_wait(session,
                                   result == MBEDTLS_ERR_SSL_WANT_WRITE);
            if (ready > 0) continue;
            errno = ready == 0 ? ETIMEDOUT : EIO;
            return -1;
        }
        errno = EIO;
        return -1;
    }
}

static ssize_t https_transport_recv(void *context, void *data, size_t length) {
    https_session_t *session = context;
    for (;;) {
        int result = mbedtls_ssl_read(&session->ssl, data, length);
        if (result >= 0) return result;
        if (result == MBEDTLS_ERR_SSL_WANT_READ ||
            result == MBEDTLS_ERR_SSL_WANT_WRITE) {
            int ready = https_wait(session,
                                   result == MBEDTLS_ERR_SSL_WANT_WRITE);
            if (ready > 0) continue;
            errno = ready == 0 ? ETIMEDOUT : EIO;
            return -1;
        }
        errno = EIO;
        return -1;
    }
}

static int https_transport_close(void *context) {
    https_session_t *session = context;
    if (session->socket_fd >= 0) {
        for (;;) {
            int result = mbedtls_ssl_close_notify(&session->ssl);
            if (result == 0 ||
                (result != MBEDTLS_ERR_SSL_WANT_READ &&
                 result != MBEDTLS_ERR_SSL_WANT_WRITE))
                break;
            int ready = https_wait(session,
                                   result == MBEDTLS_ERR_SSL_WANT_WRITE);
            if (ready <= 0) break;
        }
        int close_result = lwip_close(session->socket_fd);
        session->socket_fd = -1;
        mbedtls_ssl_free(&session->ssl);
        mbedtls_ssl_config_free(&session->config);
        mbedtls_x509_crt_free(&session->ca);
        free(session);
        return close_result;
    }
    mbedtls_ssl_free(&session->ssl);
    mbedtls_ssl_config_free(&session->config);
    mbedtls_x509_crt_free(&session->ca);
    free(session);
    return 0;
}

static void https_session_free(https_session_t *session) {
    if (session == NULL) return;
    if (session->socket_fd >= 0) (void)lwip_close(session->socket_fd);
    mbedtls_ssl_free(&session->ssl);
    mbedtls_ssl_config_free(&session->config);
    mbedtls_x509_crt_free(&session->ca);
    free(session);
}

static int https_handshake(https_session_t *session, uint32_t server_ipv4,
                           const char *host,
                           const unsigned char *ca_pem,
                           size_t ca_pem_length) {
    int result = mbedtls_x509_crt_parse(&session->ca, ca_pem, ca_pem_length);
    if (result != 0) return MAIA_HTTP_GET_ERR_TLS_VERIFY;

    result = mbedtls_ssl_config_defaults(
        &session->config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
        MBEDTLS_SSL_PRESET_DEFAULT);
    if (result != 0) return MAIA_HTTP_GET_ERR_TLS;

    mbedtls_ssl_conf_min_version(&session->config, MBEDTLS_SSL_MAJOR_VERSION_3,
                                 MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_max_version(&session->config, MBEDTLS_SSL_MAJOR_VERSION_3,
                                 MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_authmode(&session->config, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&session->config, &session->ca, NULL);
    mbedtls_ssl_conf_rng(&session->config, maia_entropy_mbedtls_rng, NULL);
    static const int ciphersuites[] = {
        MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
        MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        0
    };
    mbedtls_ssl_conf_ciphersuites(&session->config, ciphersuites);

    result = mbedtls_ssl_setup(&session->ssl, &session->config);
    if (result != 0) return MAIA_HTTP_GET_ERR_TLS;
    result = mbedtls_ssl_set_hostname(&session->ssl, host);
    if (result != 0) return MAIA_HTTP_GET_ERR_TLS;
    mbedtls_ssl_set_bio(&session->ssl, session, https_ssl_send, https_ssl_recv,
                        NULL);

    uint64_t handshake_start_us = maia_time_us();
    uint64_t mbedtls_time_us = 0U;
    uint64_t socket_wait_us = 0U;
    uint32_t want_read_count = 0U;
    uint32_t want_write_count = 0U;
    int handshake_result = MAIA_HTTP_GET_OK;
    for (;;) {
        uint64_t call_start_us = maia_time_us();
        result = mbedtls_ssl_handshake(&session->ssl);
        uint64_t call_end_us = maia_time_us();
        if (call_end_us >= call_start_us)
            mbedtls_time_us += call_end_us - call_start_us;
        if (result == 0) break;
        if (result == MBEDTLS_ERR_SSL_WANT_READ ||
            result == MBEDTLS_ERR_SSL_WANT_WRITE) {
            if (result == MBEDTLS_ERR_SSL_WANT_READ)
                ++want_read_count;
            else
                ++want_write_count;
            uint64_t wait_start_us = maia_time_us();
            int ready = https_wait(session,
                                   result == MBEDTLS_ERR_SSL_WANT_WRITE);
            uint64_t wait_end_us = maia_time_us();
            if (wait_end_us >= wait_start_us)
                socket_wait_us += wait_end_us - wait_start_us;
            if (ready > 0) continue;
            handshake_result = ready == 0 ? MAIA_HTTP_GET_ERR_TIMEOUT
                                          : MAIA_HTTP_GET_ERR_TLS;
            break;
        }
        if (mbedtls_ssl_get_verify_result(&session->ssl) != 0U)
            handshake_result = MAIA_HTTP_GET_ERR_TLS_VERIFY;
        else
            handshake_result = MAIA_HTTP_GET_ERR_TLS;
        break;
    }
    if (handshake_result == MAIA_HTTP_GET_OK &&
        mbedtls_ssl_get_verify_result(&session->ssl) != 0U)
        handshake_result = MAIA_HTTP_GET_ERR_TLS_VERIFY;
#if defined(MAIA_DIAGNOSTIC_HTTPS_TIMING)
    uint64_t handshake_end_us = maia_time_us();
    uint64_t wall_time_us = handshake_end_us >= handshake_start_us
        ? handshake_end_us - handshake_start_us : 0U;
    char line[384];
    int length = snprintf(
        line, sizeof(line),
        "[TLS_TIMING] host=%s server_addr=%08lx result=%d "
        "wall_us=%llu mbedtls_us=%llu "
        "wait_us=%llu want_read=%lu want_write=%lu\n",
        host, (unsigned long)server_ipv4, handshake_result,
        (unsigned long long)wall_time_us,
        (unsigned long long)mbedtls_time_us,
        (unsigned long long)socket_wait_us,
        (unsigned long)want_read_count, (unsigned long)want_write_count);
    if (length > 0 && (size_t)length < sizeof(line))
        maia_console_puts(line);
#endif
    return handshake_result;
}

static int https_arguments_valid(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, const unsigned char *ca_pem, size_t ca_pem_length,
    maia_http_body_sink_fn body_sink, maia_http_response_t *response) {
    return server_ipv4 != 0U && https_host_valid(host) && port != 0U &&
           https_path_valid(path) && timeout_ms != 0U && timeout_ms <= 60000U &&
           ca_pem != NULL && ca_pem_length > 1U &&
           ca_pem[ca_pem_length - 1U] == '\0' && body_sink != NULL &&
           response != NULL;
}

maia_http_get_result_t maia_https_get_ipv4_stream(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t max_body_bytes,
    const unsigned char *ca_pem, size_t ca_pem_length,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response) {
    if (!https_arguments_valid(server_ipv4, host, port, path, timeout_ms,
                               ca_pem, ca_pem_length, body_sink, response))
        return MAIA_HTTP_GET_ERR_ARGUMENT;

    response->status_code = 0U;
    response->body_length = 0U;
    uint64_t seconds = 0U;
    if (maia_tab5_network_time_get_unix_seconds(&seconds) != 0 || seconds == 0U)
        return MAIA_HTTP_GET_ERR_CLOCK;

    uint64_t deadline_us =
        maia_time_us() + (uint64_t)timeout_ms * UINT64_C(1000);
    char current_path[MAIA_HTTP_PATH_MAX_BYTES + 1U];
    char next_path[MAIA_HTTP_PATH_MAX_BYTES + 1U];
    char redirect_location[MAIA_HTTP_LOCATION_MAX_BYTES];
    memcpy(current_path, path, strlen(path) + 1U);
    unsigned redirects = 0U;
    maia_http_get_result_t result = MAIA_HTTP_GET_ERR_TLS;

    for (;;) {
        https_session_t *session = calloc(1U, sizeof(*session));
        if (session == NULL) {
            result = MAIA_HTTP_GET_ERR_TLS;
            break;
        }
        session->socket_fd = -1;
        session->deadline_us = deadline_us;
        mbedtls_ssl_init(&session->ssl);
        mbedtls_ssl_config_init(&session->config);
        mbedtls_x509_crt_init(&session->ca);

        result = (maia_http_get_result_t)https_socket_connect(
            session, server_ipv4, port);
        if (result == MAIA_HTTP_GET_OK)
            result = (maia_http_get_result_t)https_handshake(
                session, server_ipv4, host, ca_pem, ca_pem_length);
        if (result != MAIA_HTTP_GET_OK) {
            https_session_free(session);
            break;
        }

        maia_http_transport_t transport = {
            session, https_transport_wait, https_transport_send,
            https_transport_recv, https_transport_close
        };
        result = maia_http_get_over_transport(
            &transport, host, port, current_path, timeout_ms, deadline_us,
            max_body_bytes, body_sink, body_sink_context, response,
            redirect_location, sizeof(redirect_location));
        if (result != MAIA_HTTP_GET_OK ||
            !maia_http_status_is_redirect(response->status_code))
            break;
        if (redirects == MAIA_HTTP_MAX_REDIRECTS) {
            result = MAIA_HTTP_GET_ERR_REDIRECT_LIMIT;
            break;
        }
        if (!maia_http_redirect_resolve(
                "https", host, port, current_path, redirect_location,
                next_path, sizeof(next_path))) {
            result = MAIA_HTTP_GET_ERR_REDIRECT;
            break;
        }
        memcpy(current_path, next_path, strlen(next_path) + 1U);
        ++redirects;
    }

    if (result != MAIA_HTTP_GET_OK) {
        response->status_code = 0U;
        response->body_length = 0U;
    }
    return result;
}

typedef struct {
    uint8_t *body;
    size_t body_length;
} https_buffer_sink_context_t;

static int https_buffer_sink(void *context, const uint8_t *data,
                             size_t length) {
    https_buffer_sink_context_t *buffer = context;
    if (length > SIZE_MAX - buffer->body_length) return -1;
    memcpy(buffer->body + buffer->body_length, data, length);
    buffer->body_length += length;
    return 0;
}

maia_http_get_result_t maia_https_get_ipv4(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t body_capacity,
    const unsigned char *ca_pem, size_t ca_pem_length, uint8_t *body,
    maia_http_response_t *response) {
    if (body_capacity != 0U && body == NULL)
        return MAIA_HTTP_GET_ERR_ARGUMENT;
    https_buffer_sink_context_t context = {body, 0U};
    return maia_https_get_ipv4_stream(
        server_ipv4, host, port, path, timeout_ms, body_capacity, ca_pem,
        ca_pem_length, https_buffer_sink, &context, response);
}
