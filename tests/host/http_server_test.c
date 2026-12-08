#define _POSIX_C_SOURCE 200809L
#include <maia/kernel.h>
#include <maia/network/http_server.h>
#include <maia/services/vfs.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    exit(1); } } while (0)

static pthread_mutex_t lifecycle = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t wake_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake_condition = PTHREAD_COND_INITIALIZER;
static int notified;
static maia_task_entry_fn worker_entry;
static void *worker_argument;
static unsigned task_creations;
static unsigned storage_busy;
static unsigned close_busy_once;
static unsigned open_files;
static unsigned directory_index;
static uint32_t file_position;
static maia_vfs_fd_t active_file;
static const uint8_t binary[] = {0, 1, 127, 255, '<', '&', '\r', '\n', 42};

uint64_t maia_time_us(void) {
    struct timespec now;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    return (uint64_t)now.tv_sec * UINT64_C(1000000) +
           (uint64_t)now.tv_nsec / 1000U;
}
void maia_console_puts(const char *text) { fputs(text, stderr); }
void maia_task_delay_ticks(uint32_t ticks) {
    struct timespec delay = {.tv_sec = ticks / 1000U,
                            .tv_nsec = (long)(ticks % 1000U) * 1000000L};
    while (nanosleep(&delay, &delay) != 0) CHECK(errno == EINTR);
}
maia_task_id_t maia_task_current_id(void) { return 1; }
maia_status_t maia_mutex_lock(maia_mutex_t *mutex, uint32_t timeout) {
    (void)mutex; (void)timeout;
    CHECK(pthread_mutex_lock(&lifecycle) == 0);
    return MAIA_OK;
}
maia_status_t maia_mutex_unlock(maia_mutex_t *mutex, int32_t id) {
    (void)mutex; (void)id;
    CHECK(pthread_mutex_unlock(&lifecycle) == 0);
    return MAIA_OK;
}
void *maia_mem_alloc_aligned(size_t size, size_t alignment) {
    void *result = NULL;
    return posix_memalign(&result, alignment, size) == 0 ? result : NULL;
}
maia_status_t maia_mem_free(void *memory) { free(memory); return MAIA_OK; }
static void *task_entry(void *argument) {
    (void)argument;
    worker_entry(worker_argument);
    return NULL;
}
maia_status_t maia_task_create(const char *name, maia_task_entry_fn entry,
    void *argument, uint8_t priority, void *stack, size_t size,
    maia_task_id_t *id) {
    CHECK(strcmp(name, "httpd") == 0 && priority == MAIA_PRIO_NORMAL);
    CHECK(stack != NULL && size >= 16384U);
    worker_entry = entry; worker_argument = argument;
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, task_entry, NULL) == 0);
    CHECK(pthread_detach(thread) == 0);
    ++task_creations;
    *id = 2;
    return MAIA_OK;
}
maia_status_t maia_task_notify(maia_task_id_t id) {
    CHECK(id == 2);
    CHECK(pthread_mutex_lock(&wake_lock) == 0);
    notified = 1;
    CHECK(pthread_cond_signal(&wake_condition) == 0);
    CHECK(pthread_mutex_unlock(&wake_lock) == 0);
    return MAIA_OK;
}
maia_status_t maia_task_wait_notification(uint32_t timeout) {
    CHECK(timeout == MAIA_TASK_WAIT_FOREVER);
    CHECK(pthread_mutex_lock(&wake_lock) == 0);
    while (!notified) CHECK(pthread_cond_wait(&wake_condition, &wake_lock) == 0);
    notified = 0;
    CHECK(pthread_mutex_unlock(&wake_lock) == 0);
    return MAIA_OK;
}

int lwip_socket(int domain, int type, int protocol) {
    return socket(domain, type, protocol);
}
int lwip_ioctl(int fd, long command, void *argument) {
    (void)command;
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0) return -1;
    return fcntl(fd, F_SETFL, *(uint32_t *)argument ? flags | O_NONBLOCK : flags);
}
int lwip_setsockopt(int fd, int level, int option, const void *value,
                    socklen_t length) {
    CHECK(level == 0x0fff && option == 0x0004);
    return setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, value, length);
}
int lwip_bind(int fd, const struct sockaddr *address, socklen_t length) {
    CHECK(length == 16U);
    const unsigned char *raw = (const unsigned char *)address;
    struct sockaddr_in native;
    memset(&native, 0, sizeof(native));
    native.sin_family = raw[1];
    memcpy(&native.sin_port, raw + 2, 2);
    memcpy(&native.sin_addr.s_addr, raw + 4, 4);
#if defined(__APPLE__)
    native.sin_len = sizeof(native);
#endif
    return bind(fd, (const struct sockaddr *)&native, sizeof(native));
}
int lwip_listen(int fd, int backlog) { return listen(fd, backlog); }
int lwip_accept(int fd, struct sockaddr *address, socklen_t *length) {
    CHECK(address == NULL && length == NULL);
    return accept(fd, NULL, NULL);
}
static void select_from_lwip(int count, const unsigned char *bits, fd_set *set) {
    FD_ZERO(set);
    for (int fd = 0; fd < count; ++fd)
        if (bits[fd / 8] & (1U << (fd % 8))) FD_SET(fd, set);
}
static void select_to_lwip(int count, unsigned char *bits, const fd_set *set) {
    memset(bits, 0, (size_t)(count + 7) / 8U);
    for (int fd = 0; fd < count; ++fd)
        if (FD_ISSET(fd, set)) bits[fd / 8] |= (unsigned char)(1U << (fd % 8));
}
int lwip_select(int count, void *read_bits, void *write_bits, void *error_bits,
                 struct timeval *timeout) {
    CHECK(error_bits == NULL);
    fd_set reads, writes;
    if (read_bits) select_from_lwip(count, read_bits, &reads);
    if (write_bits) select_from_lwip(count, write_bits, &writes);
    int result = select(count, read_bits ? &reads : NULL,
                        write_bits ? &writes : NULL, NULL, timeout);
    if (result >= 0) {
        if (read_bits) select_to_lwip(count, read_bits, &reads);
        if (write_bits) select_to_lwip(count, write_bits, &writes);
    }
    return result;
}
ssize_t lwip_send(int fd, const void *bytes, size_t length, int flags) {
    if (length > 37U) length = 37U;
    return send(fd, bytes, length, flags);
}
ssize_t lwip_recv(int fd, void *bytes, size_t length, int flags) {
    if (length > 17U) length = 17U;
    return recv(fd, bytes, length, flags);
}
int lwip_close(int fd) { return close(fd); }
int lwip_shutdown(int fd, int how) { return shutdown(fd, how); }

maia_vfs_result_t maia_vfs_opendir(const char *path, maia_vfs_dir_t *dir) {
    CHECK(strcmp(path, "/sd") == 0);
    if (__atomic_load_n(&storage_busy, __ATOMIC_RELAXED)) return MAIA_VFS_BUSY;
    directory_index = 0;
    *dir = 1;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_readdir(maia_vfs_dir_t dir,
                                   maia_vfs_dirent_t *entry, int *has_entry) {
    CHECK(dir == 1);
    const char *names[] = {"sample.bin", "a&<.txt", "folder", "big.bin"};
    *has_entry = directory_index < 4U;
    if (*has_entry) {
        memset(entry, 0, sizeof(*entry));
        strcpy(entry->name, names[directory_index]);
        entry->info.size = sizeof(binary);
        entry->info.is_directory = directory_index == 2U;
        ++directory_index;
    }
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_closedir(maia_vfs_dir_t dir) {
    CHECK(dir == 1); return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_open(const char *path, uint32_t flags,
                               maia_vfs_fd_t *fd) {
    CHECK(flags == MAIA_VFS_OPEN_READ);
    if (__atomic_load_n(&storage_busy, __ATOMIC_RELAXED)) return MAIA_VFS_BUSY;
    if (strcmp(path, "/sd/sample.bin") == 0) *fd = 1;
    else if (strcmp(path, "/sd/a&<.txt") == 0) *fd = 2;
    else if (strcmp(path, "/sd/big.bin") == 0) *fd = 3;
    else if (strcmp(path, "/sd/broken.bin") == 0) *fd = 4;
    else return MAIA_VFS_NOT_FOUND;
    active_file = *fd;
    file_position = 0;
    CHECK(__atomic_add_fetch(&open_files, 1U, __ATOMIC_RELAXED) == 1U);
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_file_info(maia_vfs_fd_t fd, maia_vfs_info_t *info,
                                    uint32_t *position) {
    CHECK(fd == active_file);
    info->size = fd == 3U ? 1024U * 1024U + 1U : (uint32_t)sizeof(binary);
    info->is_directory = 0;
    *position = file_position;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_read(maia_vfs_fd_t fd, void *buffer, uint32_t count,
                               uint32_t *read_count) {
    CHECK(fd == active_file);
    if (fd == 4U) return MAIA_VFS_IO_ERROR;
    uint32_t available = (uint32_t)sizeof(binary) - file_position;
    if (count > available) count = available;
    if (count > 3U) count = 3U;
    memcpy(buffer, binary + file_position, count);
    file_position += count; *read_count = count;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_close(maia_vfs_fd_t fd) {
    CHECK(fd == active_file);
    if (__atomic_exchange_n(&close_busy_once, 0U, __ATOMIC_RELAXED))
        return MAIA_VFS_BUSY;
    CHECK(__atomic_sub_fetch(&open_files, 1U, __ATOMIC_RELAXED) == 0U);
    return MAIA_VFS_OK;
}

static int connect_client(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    CHECK(fd >= 0);
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    CHECK(inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) == 1);
    CHECK(connect(fd, (const struct sockaddr *)&address, sizeof(address)) == 0);
    struct timeval timeout = {.tv_sec = 3};
    CHECK(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
    return fd;
}
static size_t exchange(uint16_t port, const char *request, char *response,
                        size_t capacity) {
    int fd = connect_client(port);
    CHECK(send(fd, request, strlen(request), 0) == (ssize_t)strlen(request));
    size_t length = 0;
    for (;;) {
        CHECK(length < capacity - 1U);
        ssize_t received = recv(fd, response + length, capacity - 1U - length, 0);
        if (received < 0 && errno == ECONNRESET && length != 0U) break;
        CHECK(received >= 0);
        if (received == 0) break;
        length += (size_t)received;
    }
    response[length] = '\0';
    CHECK(close(fd) == 0);
    return length;
}
static void expect_status(uint16_t port, const char *request, unsigned status) {
    char response[12000], prefix[32];
    size_t length = exchange(port, request, response, sizeof(response));
    snprintf(prefix, sizeof(prefix), "HTTP/1.1 %u ", status);
    CHECK(strncmp(response, prefix, strlen(prefix)) == 0);
    char *body = strstr(response, "\r\n\r\n");
    char *content_length = strstr(response, "\r\nContent-Length: ");
    if (body == NULL || content_length == NULL)
        fprintf(stderr, "Incomplete response (%zu bytes) for %.80s: %.240s\n",
                length, request, response);
    CHECK(body != NULL && content_length != NULL);
    CHECK(length - (size_t)(body + 4 - response) ==
          strtoul(content_length + 18, NULL, 10));
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    uint16_t port = (uint16_t)(20000U + (unsigned)getpid() % 20000U);
    CHECK(maia_http_server_start(0) == -1);
    CHECK(maia_http_server_start(port) == 0);
    CHECK(maia_http_server_start(port) == 0);
    CHECK(maia_http_server_start((uint16_t)(port + 1U)) == -2);
    char response[12000], status[256];
    size_t length = exchange(port, "GET / HTTP/1.1\r\nHost: test\r\n\r\n",
                             response, sizeof(response));
    CHECK(length > 0 && strstr(response, "HTTP/1.1 200 OK") == response);
    CHECK(strstr(response, "a&amp;&lt;.txt") != NULL);
    CHECK(strstr(response, "/download?file=/sd/a%26%3C.txt") != NULL);
    CHECK(strstr(response, "folder [directory]") != NULL);
    CHECK(strstr(response, "upload and deletion are not available") != NULL);
    __atomic_store_n(&close_busy_once, 1U, __ATOMIC_RELAXED);
    length = exchange(port, "GET /download?file=/sd/sample.bin HTTP/1.1\r\n"
                           "Host: test\r\n\r\n", response, sizeof(response));
    char *body = strstr(response, "\r\n\r\n");
    CHECK(body != NULL);
    body += 4;
    CHECK(length - (size_t)(body - response) == sizeof(binary));
    CHECK(memcmp(body, binary, sizeof(binary)) == 0);
    expect_status(port, "GET /health HTTP/1.0\r\n\r\n", 200);
    CHECK(__atomic_load_n(&open_files, __ATOMIC_RELAXED) == 0U);
    expect_status(port, "GET /download?file=/sd/a%26%3C.txt HTTP/1.0\r\n\r\n", 200);
    expect_status(port, "GET /download?file=/usb/sample.bin HTTP/1.0\r\n\r\n", 400);
    expect_status(port, "GET /download?file=/sd/%2e%2e/x HTTP/1.0\r\n\r\n", 400);
    expect_status(port, "GET /download?file=/sd/a%00.bin HTTP/1.0\r\n\r\n", 400);
    expect_status(port, "GET /download?file=/sd/a% HTTP/1.0\r\n\r\n", 400);
    expect_status(port, "GET /download?file=/sd/missing HTTP/1.0\r\n\r\n", 404);
    expect_status(port, "GET /download?file=/sd/big.bin HTTP/1.0\r\n\r\n", 413);
    expect_status(port, "POST / HTTP/1.0\r\n\r\n", 405);
    expect_status(port, "GET /upload HTTP/1.0\r\n\r\n", 404);
    expect_status(port, "GET / HTTP/1.1\r\n\r\n", 400);
    expect_status(port, "GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n", 400);
    expect_status(port, "GET / HTTP/1.0\r\nContent-Length: 1\r\n\r\nx", 400);
    expect_status(port, "GET / HTTP/1.0\r\nTransfer-Encoding: chunked\r\n\r\n", 400);
    char large[1100];
    memset(large, 'x', sizeof(large));
    memcpy(large, "GET / HTTP/1.0\r\nX: ", 19);
    large[sizeof(large) - 1U] = '\0';
    expect_status(port, large, 431);
    __atomic_store_n(&storage_busy, 1U, __ATOMIC_RELAXED);
    expect_status(port, "GET / HTTP/1.0\r\n\r\n", 503);
    __atomic_store_n(&storage_busy, 0U, __ATOMIC_RELAXED);
    length = exchange(port, "GET /download?file=/sd/broken.bin HTTP/1.0\r\n\r\n",
                       response, sizeof(response));
    CHECK(strstr(response, "Content-Length: 9") != NULL);
    body = strstr(response, "\r\n\r\n");
    CHECK(body != NULL && length == (size_t)(body + 4 - response));
    expect_status(port, "GET /health HTTP/1.0\r\n\r\n", 200);
    int partial = connect_client(port);
    CHECK(send(partial, "GET /", 5, 0) == 5);
    maia_task_delay_ticks(50);
    uint64_t began = maia_time_us();
    CHECK(maia_http_server_stop() == 0);
    CHECK(maia_time_us() - began < UINT64_C(1000000));
    close(partial);
    CHECK(maia_http_server_status(status, sizeof(status)) == 0);
    CHECK(strstr(status, "stopped") != NULL);
    CHECK(maia_http_server_start(port) == 0);
    expect_status(port, "GET /health HTTP/1.0\r\n\r\n", 200);
    CHECK(task_creations == 1U);
    CHECK(maia_http_server_stop() == 0);
    CHECK(maia_http_server_stop() == 0);
    puts("http_server_test: PASS");
    return 0;
}
