#define _POSIX_C_SOURCE 200809L

#include <maia/boards/tab5_https_ca.h>
#include <maia/boards/tab5_network_time.h>
#include <maia/network/https_client.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define LWIP_SOL_SOCKET 0x0fff
#define LWIP_SO_ERROR 0x1007

int lwip_socket(int domain, int type, int protocol);
int lwip_ioctl(int socket_fd, long command, void *argument);
int lwip_connect(int socket_fd, const struct sockaddr *address,
                 socklen_t address_length);
int lwip_getsockopt(int socket_fd, int level, int option, void *value,
                    socklen_t *length);
int lwip_select(int max_fd, fd_set *read_set, fd_set *write_set,
                fd_set *error_set, struct timeval *timeout);
ssize_t lwip_send(int socket_fd, const void *data, size_t length, int flags);
ssize_t lwip_recv(int socket_fd, void *data, size_t length, int flags);
int lwip_close(int socket_fd);

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static int g_clock_valid = 1;
static uint8_t g_body[128];
static size_t g_body_length;
static unsigned g_timing_records;
static int g_timing_format_valid = 1;
static char g_timing_line[384];

void maia_console_puts(const char *text) {
    if (text == NULL || strncmp(text, "[TLS_TIMING] ", 13U) != 0) return;
    ++g_timing_records;
    if (strlen(text) >= sizeof(g_timing_line) ||
    strstr(text, " server_addr=") == NULL ||
        strstr(text, " wall_us=") == NULL ||
        strstr(text, " mbedtls_us=") == NULL ||
        strstr(text, " wait_us=") == NULL ||
        strstr(text, " want_read=") == NULL ||
        strstr(text, " want_write=") == NULL) {
        g_timing_format_valid = 0;
        return;
    }
    memcpy(g_timing_line, text, strlen(text) + 1U);
}

uint64_t maia_time_us(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0U;
    return (uint64_t)now.tv_sec * UINT64_C(1000000) +
           (uint64_t)now.tv_nsec / UINT64_C(1000);
}

int maia_tab5_network_time_get_unix_seconds(uint64_t *seconds) {
    if (!g_clock_valid || seconds == NULL) return -1;
    time_t now = time(NULL);
    if (now <= 0) return -1;
    *seconds = (uint64_t)now;
    return 0;
}

int maia_entropy_mbedtls_rng(void *context, unsigned char *output,
                             size_t length) {
    (void)context;
    FILE *random = fopen("/dev/urandom", "rb");
    if (random == NULL) return -1;
    size_t read = fread(output, 1U, length, random);
    int close_result = fclose(random);
    return read == length && close_result == 0 ? 0 : -1;
}

int lwip_socket(int domain, int type, int protocol) {
    return socket(domain, type, protocol);
}

int lwip_ioctl(int socket_fd, long command, void *argument) {
    (void)command;
    int flags = fcntl(socket_fd, F_GETFL);
    if (flags < 0 || argument == NULL) return -1;
    if (*(const uint8_t *)argument != 0U) flags |= O_NONBLOCK;
    else flags &= ~O_NONBLOCK;
    int result = fcntl(socket_fd, F_SETFL, flags);
    return result;
}

int lwip_connect(int socket_fd, const struct sockaddr *address,
                 socklen_t address_length) {
    struct sockaddr_in native_address;
    /* lwIP uses BSD's one-byte length and family. Linux uses a
     * two-byte family at offset zero. Port and IPv4 offsets agree. */
    if (address_length != sizeof(native_address) ||
        ((const unsigned char *)address)[1] != AF_INET) {
        errno = EINVAL;
        return -1;
    }
    memcpy(&native_address, address, sizeof(native_address));
    native_address.sin_family = AF_INET;
#if defined(__APPLE__)
    native_address.sin_len = (uint8_t)address_length;
#endif
    int result = connect(socket_fd, (const struct sockaddr *)&native_address,
                         address_length);
    return result;
}

int lwip_getsockopt(int socket_fd, int level, int option, void *value,
                    socklen_t *length) {
    if (level == LWIP_SOL_SOCKET) {
        level = SOL_SOCKET;
        if (option == LWIP_SO_ERROR) option = SO_ERROR;
    }
    return getsockopt(socket_fd, level, option, value, length);
}

int lwip_select(int max_fd, fd_set *read_set, fd_set *write_set,
                fd_set *error_set, struct timeval *timeout) {
    int result = select(max_fd, read_set, write_set, error_set, timeout);
    return result;
}

ssize_t lwip_send(int socket_fd, const void *data, size_t length, int flags) {
    ssize_t result = send(socket_fd, data, length, flags);
    return result;
}

ssize_t lwip_recv(int socket_fd, void *data, size_t length, int flags) {
    ssize_t result = recv(socket_fd, data, length, flags);
    return result;
}

int lwip_close(int socket_fd) {
    return close(socket_fd);
}

static int body_sink(void *context, const uint8_t *data, size_t length) {
    (void)context;
    if (length > sizeof(g_body) - g_body_length) return -1;
    memcpy(g_body + g_body_length, data, length);
    g_body_length += length;
    return 0;
}

static int read_file(const char *path, unsigned char **bytes, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (file == NULL || fseek(file, 0, SEEK_END) != 0) return -1;
    long file_length = ftell(file);
    if (file_length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return -1;
    }
    unsigned char *buffer = malloc((size_t)file_length + 1U);
    if (buffer == NULL) {
        fclose(file);
        return -1;
    }
    size_t count = fread(buffer, 1U, (size_t)file_length, file);
    int close_result = fclose(file);
    if (count != (size_t)file_length || close_result != 0) {
        free(buffer);
        return -1;
    }
    buffer[count] = '\0';
    *bytes = buffer;
    *length = count + 1U;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    const char *mode = argv[1];
    char *port_end = NULL;
    unsigned long port = strtoul(argv[2], &port_end, 10);
    if (port_end == argv[2] || *port_end != '\0' ||
        port == 0UL || port > 65535UL)
        return 2;

    const unsigned char *ca_pem = NULL;
    size_t ca_length = 0U;
    unsigned char *owned_ca = NULL;
    if (strcmp(mode, "unknown-ca") == 0) {
        ca_pem = maia_tab5_https_ca_pem(&ca_length);
    } else if (read_file(argv[3], &owned_ca, &ca_length) == 0) {
        ca_pem = owned_ca;
    } else {
        return 2;
    }

    const char *host = strcmp(mode, "hostname-mismatch") == 0
                           ? "wrong.example" : "localhost";
    if (strcmp(mode, "clock-invalid") == 0) g_clock_valid = 0;

    maia_http_response_t response = {1U, 1U};
    maia_http_get_result_t result = maia_https_get_ipv4_stream(
        htonl(UINT32_C(0x7F000001)), host, (uint16_t)port, "/", 5000U,
        sizeof(g_body), ca_pem, ca_length, body_sink, NULL, &response);

    int failed = 0;
    if (strcmp(mode, "valid") == 0 ||
        strcmp(mode, "valid-redirect") == 0) {
        failed = result != MAIA_HTTP_GET_OK || response.status_code != 200U ||
                 g_body_length != 13U ||
                 memcmp(g_body, "HTTPS_TEST_OK", 13U) != 0;
    } else if (strcmp(mode, "clock-invalid") == 0) {
        failed = result != MAIA_HTTP_GET_ERR_CLOCK ||
                 response.status_code != 0U || response.body_length != 0U;
    } else {
        failed = result != MAIA_HTTP_GET_ERR_TLS_VERIFY ||
                 response.status_code != 0U || response.body_length != 0U;
    }
#if defined(MAIA_DIAGNOSTIC_HTTPS_TIMING)
    unsigned expected_timing_records =
        strcmp(mode, "clock-invalid") == 0 ? 0U
        : strcmp(mode, "valid-redirect") == 0 ? 2U : 1U;
    if (g_timing_records != expected_timing_records || !g_timing_format_valid)
        failed = 1;
    if ((strcmp(mode, "valid") == 0 ||
         strcmp(mode, "valid-redirect") == 0) &&
        (strstr(g_timing_line, "host=localhost server_addr=") == NULL ||
         strstr(g_timing_line, "result=0") == NULL ||
         strstr(g_timing_line, "wall_us=0") != NULL))
        failed = 1;
    if ((strcmp(mode, "unknown-ca") == 0 ||
         strcmp(mode, "hostname-mismatch") == 0) &&
        (strstr(g_timing_line, "result=0") != NULL ||
         strstr(g_timing_line, "wall_us=0") != NULL))
        failed = 1;
#endif
    free(owned_ca);
    if (failed) {
        fprintf(stderr, "mode=%s result=%d status=%u body=%lu\n", mode,
                result, (unsigned)response.status_code,
                (unsigned long)response.body_length);
        return 1;
    }
    return 0;
}
