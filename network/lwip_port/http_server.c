#include <maia/console.h>
#include <maia/kernel.h>
#include <maia/network/http_server.h>
#include <maia/services/vfs.h>

#include "lwip/sockets.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define SERVER_HEADER_BYTES 1024U
#define SERVER_PAGE_BYTES 8192U
#define SERVER_FILE_LIMIT (1024U * 1024U)
#define SERVER_CLIENT_US UINT64_C(5000000)

typedef struct {
    _Alignas(16) uint8_t stack[16384];
    char request[SERVER_HEADER_BYTES + 1U];
    char page[SERVER_PAGE_BYTES];
    uint8_t chunk[1024];
    maia_vfs_fd_t file;
    maia_vfs_dir_t directory;
    int file_open;
    int directory_open;
    int client;
    int client_close_reported;
} server_workspace_t;

static maia_mutex_t g_lock = {.owner_task_id = -1};
static server_workspace_t *g_work;
static maia_task_id_t g_task = -1;
static int g_listener = -1;
static uint16_t g_port;
static unsigned g_running;
static unsigned g_stop;
static uint32_t g_requests;
static uint32_t g_errors;

static unsigned load_flag(const unsigned *flag) {
    return __atomic_load_n(flag, __ATOMIC_ACQUIRE);
}

static void report_error(const char *operation, int error) {
    char line[128];
    __atomic_add_fetch(&g_errors, 1U, __ATOMIC_RELAXED);
    (void)snprintf(line, sizeof(line), "[HTTPD] %s failed (%d)\n",
                   operation, error);
    maia_console_puts(line);
}

static int wait_socket(int fd, int write_ready, uint64_t deadline) {
    while (!load_flag(&g_stop)) {
        uint64_t now = maia_time_us();
        if (now >= deadline) return 0;
        uint64_t wait = deadline - now;
        if (wait > UINT64_C(100000)) wait = UINT64_C(100000);
        struct timeval timeout = {
            .tv_sec = 0, .tv_usec = (long)wait
        };
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);
        int result = lwip_select(fd + 1, write_ready ? NULL : &set,
                                 write_ready ? &set : NULL, NULL, &timeout);
        if (result > 0) return 1;
        if (result < 0 && errno != EINTR) return -1;
    }
    return 0;
}

static int send_bytes(int fd, const void *data, size_t length,
                       uint64_t deadline) {
    const uint8_t *bytes = data;
    while (length != 0U) {
        if (wait_socket(fd, 1, deadline) != 1) return -1;
        ssize_t sent = lwip_send(fd, bytes, length, 0);
        if (sent < 0 && (errno == EWOULDBLOCK || errno == EAGAIN ||
                         errno == EINTR)) continue;
        if (sent <= 0) return -1;
        bytes += (size_t)sent;
        length -= (size_t)sent;
    }
    return 0;
}

static int response_header(int fd, unsigned status, const char *reason,
                            const char *type, size_t length,
                            uint64_t deadline) {
    char header[256];
    int count = snprintf(header, sizeof(header),
        "HTTP/1.1 %u %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\n"
        "Connection: close\r\nX-Content-Type-Options: nosniff\r\n%s\r\n",
        status, reason, type, (unsigned long)length,
        status == 405U ? "Allow: GET\r\n" : "");
    if (count < 0 || (size_t)count >= sizeof(header)) return -1;
    return send_bytes(fd, header, (size_t)count, deadline);
}

static int response_text(int fd, unsigned status, const char *reason,
                          uint64_t deadline) {
    if (response_header(fd, status, reason, "text/plain; charset=utf-8",
                         strlen(reason), deadline) != 0) return -1;
    return send_bytes(fd, reason, strlen(reason), deadline);
}

static int append(char *buffer, size_t capacity, size_t *length,
                    const char *format, ...) {
    va_list args;
    va_start(args, format);
    int count = vsnprintf(buffer + *length, capacity - *length, format, args);
    va_end(args);
    if (count < 0 || (size_t)count >= capacity - *length) return -1;
    *length += (size_t)count;
    return 0;
}

static int escape_name(const char *name, char *html, size_t html_capacity,
                         char *url, size_t url_capacity) {
    size_t html_length = 0U, url_length = 0U;
    for (size_t i = 0U; name[i] != '\0'; ++i) {
        unsigned char ch = (unsigned char)name[i];
        const char *entity = ch == '&' ? "&amp;" : ch == '<' ? "&lt;" :
                             ch == '>' ? "&gt;" : ch == '"' ? "&quot;" :
                             ch == '\'' ? "&#39;" : NULL;
        if (entity != NULL) {
            if (append(html, html_capacity, &html_length, "%s", entity) != 0)
                return -1;
        } else if (append(html, html_capacity, &html_length, "%c", ch) != 0) {
            return -1;
        }
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.') {
            if (append(url, url_capacity, &url_length, "%c", ch) != 0) return -1;
        } else if (append(url, url_capacity, &url_length, "%%%02X", ch) != 0) {
            return -1;
        }
    }
    html[html_length] = '\0';
    url[url_length] = '\0';
    return 0;
}

static int cleanup_handles(void) {
    if (g_work->client >= 0) {
        if (lwip_close(g_work->client) == 0) {
            g_work->client = -1;
            g_work->client_close_reported = 0;
        } else {
            int error = errno;
            if (!g_work->client_close_reported) {
                report_error("client close", error);
                g_work->client_close_reported = 1;
            }
            if (error == EBADF) g_work->client = -1;
        }
    }
    if (g_work->file_open) {
        maia_vfs_result_t result = maia_vfs_close(g_work->file);
        if (result == MAIA_VFS_OK) g_work->file_open = 0;
        else if (result != MAIA_VFS_BUSY) {
            if (g_work->file_open == 1) report_error("VFS close", result);
            g_work->file_open = result == MAIA_VFS_INVALID ? 0 : 2;
        }
    }
    if (g_work->directory_open) {
        maia_vfs_result_t result = maia_vfs_closedir(g_work->directory);
        if (result == MAIA_VFS_OK) g_work->directory_open = 0;
        else if (result != MAIA_VFS_BUSY) {
            if (g_work->directory_open == 1) report_error("VFS closedir", result);
            g_work->directory_open = result == MAIA_VFS_INVALID ? 0 : 2;
        }
    }
    return g_work->client >= 0 || g_work->file_open || g_work->directory_open;
}

static int index_response(int fd, uint64_t deadline) {
    if (maia_vfs_opendir("/sd", &g_work->directory) != MAIA_VFS_OK)
        return response_text(fd, 503U, "Storage unavailable", deadline);
    g_work->directory_open = 1;
    size_t length = 0U;
    if (append(g_work->page, sizeof(g_work->page), &length,
        "<!doctype html><html><head><meta charset=\"utf-8\">"
        "<title>MaiaRTOS HTTP file server</title></head><body>"
        "<h1>MaiaRTOS HTTP file server</h1><p>Read-only /sd. "
        "Camera, upload and deletion are not available.</p>"
        "<p>Uptime: %lu seconds; requests: %lu</p><ul>",
        (unsigned long)(maia_time_us() / UINT64_C(1000000)),
        (unsigned long)__atomic_load_n(&g_requests, __ATOMIC_RELAXED)) != 0)
        return -1;
    unsigned count = 0U;
    int truncated = 0;
    for (;;) {
        maia_vfs_dirent_t entry;
        int has_entry = 0;
        maia_vfs_result_t result = maia_vfs_readdir(g_work->directory, &entry,
                                                    &has_entry);
        if (result != MAIA_VFS_OK)
            return response_text(fd, 503U, "Directory read failed", deadline);
        if (!has_entry) break;
        if (count == 32U || length > sizeof(g_work->page) - 2600U) {
            truncated = 1;
            break;
        }
        char html[6U * MAIA_VFS_PATH_MAX + 1U];
        char url[3U * MAIA_VFS_PATH_MAX + 1U];
        if (escape_name(entry.name, html, sizeof(html), url, sizeof(url)) != 0)
            return -1;
        if (entry.info.is_directory) {
            if (append(g_work->page, sizeof(g_work->page), &length,
                       "<li>%s [directory]</li>", html) != 0) return -1;
        } else if (append(g_work->page, sizeof(g_work->page), &length,
            "<li><a href=\"/download?file=/sd/%s\">%s</a> (%lu bytes)</li>",
            url, html, (unsigned long)entry.info.size) != 0) return -1;
        ++count;
    }
    if (append(g_work->page, sizeof(g_work->page), &length,
        "</ul>%s<p>Downloads are limited to 1 MiB; connections close after "
        "one request.</p></body></html>",
        truncated ? "<p>Listing truncated (32 entries/page-size limit).</p>" :
                    "") != 0) return -1;
    if (response_header(fd, 200U, "OK", "text/html; charset=utf-8",
                         length, deadline) != 0) return -1;
    return send_bytes(fd, g_work->page, length, deadline);
}

static int hex_digit(unsigned char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static int download_path(const char *encoded, char *path) {
    size_t length = 0U;
    while (*encoded != '\0') {
        unsigned char ch = (unsigned char)*encoded++;
        if (ch == '%') {
            if (encoded[0] == '\0' || encoded[1] == '\0') return -1;
            int hi = hex_digit((unsigned char)encoded[0]);
            int lo = hex_digit((unsigned char)encoded[1]);
            if (hi < 0 || lo < 0) return -1;
            ch = (unsigned char)(hi * 16 + lo);
            encoded += 2;
        }
        if (ch < 0x20U || ch == 0x7FU || ch == '\\' || ch == ':' ||
            length == MAIA_VFS_PATH_MAX) return -1;
        path[length++] = (char)ch;
    }
    path[length] = '\0';
    if (strncmp(path, "/sd/", 4U) != 0 || length == 4U) return -1;
    const char *segment = path + 4;
    for (const char *at = segment;; ++at) {
        if (*at != '/' && *at != '\0') continue;
        size_t count = (size_t)(at - segment);
        if (count == 0U || (count == 1U && segment[0] == '.') ||
            (count == 2U && segment[0] == '.' && segment[1] == '.')) return -1;
        if (*at == '\0') break;
        segment = at + 1;
    }
    return 0;
}

static int download_response(int fd, const char *encoded, uint64_t deadline) {
    char path[MAIA_VFS_PATH_MAX + 1U];
    if (strchr(encoded, '&') != NULL || download_path(encoded, path) != 0)
        return response_text(fd, 400U, "Invalid file path", deadline);
    maia_vfs_result_t result = maia_vfs_open(path, MAIA_VFS_OPEN_READ,
                                            &g_work->file);
    if (result != MAIA_VFS_OK)
        return response_text(fd, result == MAIA_VFS_NOT_FOUND ? 404U : 503U,
                             result == MAIA_VFS_NOT_FOUND ? "Not Found" :
                                                          "File unavailable",
                             deadline);
    g_work->file_open = 1;
    maia_vfs_info_t info;
    uint32_t position;
    if (maia_vfs_file_info(g_work->file, &info, &position) != MAIA_VFS_OK)
        return response_text(fd, 503U, "File metadata unavailable", deadline);
    if (info.is_directory)
        return response_text(fd, 404U, "Not Found", deadline);
    if (info.size > SERVER_FILE_LIMIT)
        return response_text(fd, 413U, "File exceeds 1 MiB", deadline);
    if (response_header(fd, 200U, "OK", "application/octet-stream",
                         info.size, deadline) != 0) return -1;
    uint32_t remaining = info.size;
    while (remaining != 0U && !load_flag(&g_stop) &&
           maia_time_us() < deadline) {
        uint32_t wanted = remaining > sizeof(g_work->chunk) ?
                          (uint32_t)sizeof(g_work->chunk) : remaining;
        uint32_t received = 0U;
        result = maia_vfs_read(g_work->file, g_work->chunk, wanted, &received);
        if (result != MAIA_VFS_OK || received == 0U || received > wanted) {
            report_error("VFS read", result);
            return -1;
        }
        if (send_bytes(fd, g_work->chunk, received, deadline) != 0) return -1;
        remaining -= received;
    }
    return remaining == 0U ? 0 : -1;
}

static int header_name_equal(const char *name, const char *expected) {
    while (*name != '\0' && *expected != '\0') {
        char ch = *name++;
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + ('a' - 'A'));
        if (ch != *expected++) return 0;
    }
    return *name == '\0' && *expected == '\0';
}

static int serve_client(int fd) {
    uint64_t deadline = maia_time_us() + SERVER_CLIENT_US;
    size_t length = 0U;
    char *end = NULL;
    while (end == NULL) {
        if (length == SERVER_HEADER_BYTES)
            return response_text(fd, 431U, "Headers too large", deadline);
        if (wait_socket(fd, 0, deadline) != 1) return -1;
        ssize_t received = lwip_recv(fd, g_work->request + length,
                                     SERVER_HEADER_BYTES - length, 0);
        if (received < 0 && (errno == EWOULDBLOCK || errno == EAGAIN ||
                             errno == EINTR)) continue;
        if (received <= 0) return -1;
        if (memchr(g_work->request + length, '\0', (size_t)received) != NULL)
            return response_text(fd, 400U, "Bad Request", deadline);
        length += (size_t)received;
        g_work->request[length] = '\0';
        end = strstr(g_work->request, "\r\n\r\n");
    }
    *end = '\0';
    char *line_end = strstr(g_work->request, "\r\n");
    if (line_end == NULL) line_end = end;
    *line_end = '\0';
    char *method = g_work->request;
    char *target = strchr(method, ' ');
    if (target == NULL) return response_text(fd, 400U, "Bad Request", deadline);
    *target++ = '\0';
    char *version = strchr(target, ' ');
    if (version == NULL) return response_text(fd, 400U, "Bad Request", deadline);
    *version++ = '\0';
    int http11 = strcmp(version, "HTTP/1.1") == 0;
    if ((!http11 && strcmp(version, "HTTP/1.0") != 0) || target[0] != '/')
        return response_text(fd, 400U, "Bad Request", deadline);
    for (const char *at = target; *at != '\0'; ++at)
        if ((unsigned char)*at <= 0x20U || (unsigned char)*at >= 0x7FU)
            return response_text(fd, 400U, "Bad Request", deadline);
    unsigned hosts = 0U, lengths = 0U;
    char *header = line_end == end ? end : line_end + 2;
    while (header < end) {
        char *next = strstr(header, "\r\n");
        if (next == NULL) next = end;
        *next = '\0';
        char *value = strchr(header, ':');
        if (value == NULL || value == header)
            return response_text(fd, 400U, "Bad Request", deadline);
        *value++ = '\0';
        for (const char *at = header; *at != '\0'; ++at)
            if (!((*at >= 'a' && *at <= 'z') ||
                  (*at >= 'A' && *at <= 'Z') ||
                  (*at >= '0' && *at <= '9') || *at == '-'))
                return response_text(fd, 400U, "Bad Request", deadline);
        while (*value == ' ' || *value == '\t') ++value;
        size_t value_length = strlen(value);
        while (value_length && (value[value_length - 1U] == ' ' ||
                                value[value_length - 1U] == '\t'))
            value[--value_length] = '\0';
        for (size_t i = 0U; i < value_length; ++i)
            if (((unsigned char)value[i] < 0x20U && value[i] != '\t') ||
                (unsigned char)value[i] >= 0x7FU)
                return response_text(fd, 400U, "Bad Request", deadline);
        if (header_name_equal(header, "host")) {
            if (++hosts != 1U || value_length == 0U)
                return response_text(fd, 400U, "Bad Request", deadline);
        }
        if (header_name_equal(header, "content-length")) {
            if (++lengths != 1U || strcmp(value, "0") != 0)
                return response_text(fd, 400U, "Request body unsupported", deadline);
        }
        if (header_name_equal(header, "transfer-encoding"))
            return response_text(fd, 400U, "Request body unsupported", deadline);
        header = next == end ? end : next + 2;
    }
    if (http11 && hosts != 1U)
        return response_text(fd, 400U, "Host required", deadline);
    if (strcmp(method, "GET") != 0)
        return response_text(fd, 405U, "Method Not Allowed", deadline);
    if (strcmp(target, "/") == 0) return index_response(fd, deadline);
    if (strcmp(target, "/health") == 0) {
        const char *body = "MaiaRTOS HTTP server ready\n";
        if (response_header(fd, 200U, "OK", "text/plain; charset=utf-8",
                             strlen(body), deadline) != 0) return -1;
        return send_bytes(fd, body, strlen(body), deadline);
    }
    if (strncmp(target, "/download?file=", 15U) == 0)
        return download_response(fd, target + 15, deadline);
    return response_text(fd, 404U, "Not Found", deadline);
}

static void finish_client(int fd) {
    /* Deliver the response FIN before discarding unread request bytes. Closing
     * with unread data can reset TCP and truncate a rejection response. */
    if (lwip_shutdown(fd, SHUT_WR) != 0) {
        if (errno != ENOTCONN && errno != ECONNRESET)
            report_error("client shutdown", errno);
        return;
    }
    size_t remaining = 4096U;
    uint64_t deadline = maia_time_us() + UINT64_C(100000);
    while (remaining != 0U && wait_socket(fd, 0, deadline) == 1) {
        size_t wanted = remaining < sizeof(g_work->chunk) ?
                        remaining : sizeof(g_work->chunk);
        ssize_t received = lwip_recv(fd, g_work->chunk, wanted, 0);
        if (received > 0) remaining -= (size_t)received;
        else if (received == 0) break;
        else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
            if (errno != ECONNRESET) report_error("client drain", errno);
            break;
        }
    }
}

static void server_worker(void *argument) {
    (void)argument;
    int listener_close_reported = 0;
    for (;;) {
        if (!load_flag(&g_running)) {
            maia_status_t result = maia_task_wait_notification(MAIA_TASK_WAIT_FOREVER);
            if (result != MAIA_OK) report_error("worker wait", result);
            continue;
        }
        if (cleanup_handles()) {
            maia_task_delay_ticks(5U);
            continue;
        }
        if (load_flag(&g_stop)) {
            if (lwip_close(g_listener) != 0) {
                int error = errno;
                if (!listener_close_reported) {
                    report_error("listener close", error);
                    listener_close_reported = 1;
                }
                if (error != EBADF) {
                    maia_task_delay_ticks(5U);
                    continue;
                }
            }
            listener_close_reported = 0;
            g_listener = -1;
            __atomic_store_n(&g_running, 0U, __ATOMIC_RELEASE);
            continue;
        }
        int ready = wait_socket(g_listener, 0, maia_time_us() + UINT64_C(100000));
        if (ready < 0) {
            report_error("listener wait", errno);
            __atomic_store_n(&g_stop, 1U, __ATOMIC_RELEASE);
        }
        if (ready != 1) continue;
        int client = lwip_accept(g_listener, NULL, NULL);
        if (client < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                report_error("accept", errno);
            continue;
        }
        g_work->client = client;
        uint32_t nonblocking = 1U;
        if (client >= FD_SETSIZE ||
            lwip_ioctl(client, FIONBIO, &nonblocking) != 0) {
            report_error("client setup", errno);
        } else {
            __atomic_add_fetch(&g_requests, 1U, __ATOMIC_RELAXED);
            if (serve_client(client) != 0 && !load_flag(&g_stop))
                report_error("client exchange", -1);
            if (!load_flag(&g_stop)) finish_client(client);
        }
    }
}

static int32_t unlock_result(int32_t result) {
    maia_status_t status = maia_mutex_unlock(&g_lock, maia_task_current_id());
    if (status != MAIA_OK) {
        report_error("lifecycle unlock", status);
        return -4;
    }
    return result;
}

int32_t maia_http_server_start(uint16_t port) {
    if (port == 0U) return -1;
    maia_status_t status = maia_mutex_lock(&g_lock, 2000U);
    if (status != MAIA_OK) return -2;
    if (load_flag(&g_running))
        return unlock_result(!load_flag(&g_stop) && port == g_port ? 0 : -2);
    int listener = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener < 0) {
        report_error("socket", errno);
        return unlock_result(-4);
    }
    int reuse = 1;
    uint32_t nonblocking = 1U;
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = lwip_htons(port);
    address.sin_addr.s_addr = INADDR_ANY;
    if (listener >= FD_SETSIZE ||
        lwip_setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                        &reuse, sizeof(reuse)) != 0 ||
        lwip_ioctl(listener, FIONBIO, &nonblocking) != 0 ||
        lwip_bind(listener, (const struct sockaddr *)&address, sizeof(address)) != 0 ||
        lwip_listen(listener, 2) != 0) {
        report_error("listener setup", errno);
        if (lwip_close(listener) != 0) report_error("setup close", errno);
        return unlock_result(-4);
    }
    if (g_work == NULL) {
        g_work = maia_mem_alloc_aligned(sizeof(*g_work), 16U);
        if (g_work == NULL) {
            if (lwip_close(listener) != 0) report_error("setup close", errno);
            return unlock_result(-3);
        }
        memset(g_work, 0, sizeof(*g_work));
        g_work->client = -1;
    }
    g_listener = listener;
    g_port = port;
    __atomic_store_n(&g_stop, 0U, __ATOMIC_RELEASE);
    __atomic_store_n(&g_running, 1U, __ATOMIC_RELEASE);
    if (g_task < 0) {
        status = maia_task_create("httpd", server_worker, NULL, MAIA_PRIO_NORMAL,
                                  g_work->stack, sizeof(g_work->stack), &g_task);
        if (status != MAIA_OK) {
            __atomic_store_n(&g_running, 0U, __ATOMIC_RELEASE);
            report_error("task create", status);
            if (lwip_close(listener) != 0) report_error("setup close", errno);
            if (maia_mem_free(g_work) != MAIA_OK) report_error("workspace free", -1);
            else g_work = NULL;
            return unlock_result(-3);
        }
    } else if (maia_task_notify(g_task) != MAIA_OK) {
        report_error("worker notify", -1);
        __atomic_store_n(&g_stop, 1U, __ATOMIC_RELEASE);
        return unlock_result(-4);
    }
    return unlock_result(0);
}

int32_t maia_http_server_stop(void) {
    if (maia_mutex_lock(&g_lock, 2000U) != MAIA_OK) return -2;
    __atomic_store_n(&g_stop, 1U, __ATOMIC_RELEASE);
    uint64_t deadline = maia_time_us() + UINT64_C(2000000);
    while (load_flag(&g_running)) {
        if (maia_time_us() >= deadline) return unlock_result(-2);
        maia_task_delay_ticks(1U);
    }
    return unlock_result(0);
}

int32_t maia_http_server_status(char *buffer, size_t capacity) {
    if (buffer == NULL || capacity == 0U) return -1;
    if (maia_mutex_lock(&g_lock, 2000U) != MAIA_OK) return -2;
    int length = snprintf(buffer, capacity,
        "HTTP file server: %s; port %u; read-only /sd; requests %lu; errors %lu",
        load_flag(&g_running) ? (load_flag(&g_stop) ? "stopping" : "running") :
                               "stopped",
        g_port, (unsigned long)__atomic_load_n(&g_requests, __ATOMIC_RELAXED),
        (unsigned long)__atomic_load_n(&g_errors, __ATOMIC_RELAXED));
    return unlock_result(length < 0 || (size_t)length >= capacity ? -1 : 0);
}
