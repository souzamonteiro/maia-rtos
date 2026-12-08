#include <maia/kernel.h>
#include <maia/services/vfs.h>
#include <maia/boards/tab5_wifi_netif.h>
#include <maia/network/http_client.h>
#include <maia/soc/esp32p4_board_io.h>
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#include <maia_shell/maia_shell.hpp>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

class MaiaShellHttpDownloadTestAccess {
public:
    static int invoke(MaiaShell &shell, int argc, char **argv) {
        return shell.cmd_http_download(argc, argv);
    }

    static int invoke_http_seq(MaiaShell &shell, int argc, char **argv) {
        return shell.cmd_http_seq(argc, argv);
    }
};

enum class FailureMode {
    none,
    write,
    sync,
    close
};

struct FakeVfs {
    FailureMode failure;
    bool file_exists;
    bool file_open;
    unsigned write_calls;
    unsigned sync_calls;
    unsigned close_calls;
    unsigned unlink_calls;
    unsigned delay_calls;
    unsigned close_failures_remaining;
    size_t file_length;
    char file_data[16];
};

static FakeVfs g_vfs;
static char g_output[4096];
static size_t g_output_length;
static unsigned g_wifi_status_calls;
static unsigned g_http_session_get_calls;
static unsigned g_http_session_close_calls;
static unsigned g_status_failure_call;
static bool g_http_session_open;

static void reset_test(FailureMode failure) {
    memset(&g_vfs, 0, sizeof(g_vfs));
    g_vfs.failure = failure;
    if (failure == FailureMode::close) {
        g_vfs.close_failures_remaining = 3U;
    }
    memset(g_output, 0, sizeof(g_output));
    g_output_length = 0U;
    g_wifi_status_calls = 0U;
    g_http_session_get_calls = 0U;
    g_http_session_close_calls = 0U;
    g_status_failure_call = 0U;
    g_http_session_open = false;
}

static void capture_output(const char *text) {
    size_t length = strlen(text);
    if (length + 1U > sizeof(g_output) - g_output_length) {
        assert(false);
    }
    memcpy(g_output + g_output_length, text, length);
    g_output_length += length;
    g_output[g_output_length++] = '\n';
}

extern "C" int maia_tab5_wifi_netif_resolve(const char *name, uint32_t *ipv4,
                                             uint32_t timeout_ms) {
    assert(strcmp(name, "example.test") == 0);
    assert(timeout_ms == 10000U);
    *ipv4 = 0x01020304U;
    return 0;
}

extern "C" int32_t host_wifi_status(char *buffer, size_t max_length) {
    ++g_wifi_status_calls;
    assert(g_wifi_status_calls == g_http_session_get_calls + 1U);
    if (g_wifi_status_calls == g_status_failure_call) return -1;
    unsigned frames = 100U + (g_wifi_status_calls - 1U) * 8U;
    unsigned errors = g_wifi_status_calls == 3U ? 4U : 3U;
    int written = snprintf(buffer, max_length,
                           "C6 link: ready; frames rx %u err %u tx 10 err 0\n",
                           frames, errors);
    assert(written >= 0 && (size_t)written < max_length);
    return 0;
}

extern "C" void *maia_mem_alloc(size_t size) {
    return malloc(size);
}

extern "C" maia_status_t maia_mem_free(void *ptr) {
    free(ptr);
    return MAIA_OK;
}

extern "C" maia_http_get_result_t maia_http_session_open(
    maia_http_session_t *session, uint32_t server_ipv4, const char *host,
    uint16_t port, uint32_t timeout_ms) {
    assert(session != nullptr);
    assert(server_ipv4 == 0x01020304U);
    assert(strcmp(host, "example.test") == 0);
    assert(port == 18080U && timeout_ms == 10000U);
    g_http_session_open = true;
    return MAIA_HTTP_GET_OK;
}

extern "C" maia_http_get_result_t maia_http_session_get(
    maia_http_session_t *session, const char *path, uint32_t timeout_ms,
    uint8_t *body, size_t body_capacity, maia_http_response_t *response) {
    static const char *const paths[] = {"/ka1", "/ka2"};
    static const char *const bodies[] = {
        "fixture-connection=4 first\n",
        "fixture-connection=4 second\n",
    };
    assert(session != nullptr && g_http_session_open);
    assert(g_wifi_status_calls == g_http_session_get_calls + 1U);
    assert(timeout_ms == 10000U && body_capacity == 2048U);
    assert(g_http_session_get_calls < 2U);
    unsigned index = g_http_session_get_calls++;
    assert(strcmp(path, paths[index]) == 0);
    size_t body_length = strlen(bodies[index]);
    memcpy(body, bodies[index], body_length);
    response->status_code = 200U;
    response->body_length = body_length;
    if (index == 1U) g_http_session_open = false;
    return MAIA_HTTP_GET_OK;
}

extern "C" int maia_http_session_is_open(
    const maia_http_session_t *session) {
    assert(session != nullptr);
    return g_http_session_open ? 1 : 0;
}

extern "C" maia_http_get_result_t maia_http_session_close(
    maia_http_session_t *session) {
    assert(session != nullptr);
    ++g_http_session_close_calls;
    g_http_session_open = false;
    return MAIA_HTTP_GET_OK;
}

extern "C" maia_vfs_result_t maia_vfs_open(const char *path, uint32_t flags,
                                            maia_vfs_fd_t *out_fd) {
    assert(strcmp(path, "/sd/result.bin") == 0);
    assert(flags == (MAIA_VFS_OPEN_WRITE | MAIA_VFS_OPEN_CREATE_NEW));
    assert(!g_vfs.file_exists);
    g_vfs.file_exists = true;
    g_vfs.file_open = true;
    *out_fd = 7U;
    return MAIA_VFS_OK;
}

extern "C" maia_vfs_result_t maia_vfs_write(maia_vfs_fd_t fd,
                                             const void *buffer,
                                             uint32_t count,
                                             uint32_t *out_written) {
    assert(fd == 7U);
    assert(g_vfs.file_open);
    ++g_vfs.write_calls;
    *out_written = 0U;
    if (g_vfs.failure == FailureMode::write && g_vfs.write_calls == 2U) {
        return MAIA_VFS_IO_ERROR;
    }
    assert(count <= sizeof(g_vfs.file_data) - g_vfs.file_length);
    memcpy(g_vfs.file_data + g_vfs.file_length, buffer, count);
    g_vfs.file_length += count;
    *out_written = count;
    return MAIA_VFS_OK;
}

extern "C" maia_vfs_result_t maia_vfs_sync(maia_vfs_fd_t fd) {
    assert(fd == 7U);
    assert(g_vfs.file_open);
    ++g_vfs.sync_calls;
    if (g_vfs.failure == FailureMode::sync) {
        return MAIA_VFS_IO_ERROR;
    }
    return MAIA_VFS_OK;
}

extern "C" maia_vfs_result_t maia_vfs_close(maia_vfs_fd_t fd) {
    assert(fd == 7U);
    assert(g_vfs.file_open);
    ++g_vfs.close_calls;
    if (g_vfs.close_failures_remaining != 0U) {
        --g_vfs.close_failures_remaining;
        return MAIA_VFS_IO_ERROR;
    }
    g_vfs.file_open = false;
    return MAIA_VFS_OK;
}

extern "C" maia_vfs_result_t maia_vfs_unlink(const char *path) {
    assert(strcmp(path, "/sd/result.bin") == 0);
    assert(!g_vfs.file_open);
    assert(g_vfs.file_exists);
    ++g_vfs.unlink_calls;
    g_vfs.file_exists = false;
    return MAIA_VFS_OK;
}

extern "C" void maia_task_delay_ticks(uint32_t ticks) {
    assert(ticks == 1U);
    ++g_vfs.delay_calls;
}

extern "C" maia_http_get_result_t maia_http_get_ipv4_stream(
    uint32_t server_ipv4, const char *host, uint16_t port, const char *path,
    uint32_t timeout_ms, size_t max_body_bytes,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response) {
    static const uint8_t first[] = {'a', 'b', 'c'};
    static const uint8_t second[] = {'d', 'e', 'f'};
    assert(server_ipv4 == 0x01020304U);
    assert(strcmp(host, "example.test") == 0);
    assert(port == 80U);
    assert(strcmp(path, "/file") == 0);
    assert(timeout_ms == 10000U);
    assert(max_body_bytes == 64U * 1024U);
    if (body_sink(body_sink_context, first, sizeof(first)) != 0 ||
        body_sink(body_sink_context, second, sizeof(second)) != 0) {
        return MAIA_HTTP_GET_ERR_SINK;
    }
    response->status_code = 200U;
    response->body_length = sizeof(first) + sizeof(second);
    return MAIA_HTTP_GET_OK;
}

static int run_download(FailureMode failure) {
    reset_test(failure);
    MaiaShell shell;
    shell.init(capture_output);
    char command[] = "http-download";
    char host[] = "example.test";
    char remote_path[] = "/file";
    char destination[] = "/sd/result.bin";
    char *argv[] = {command, host, remote_path, destination};
    return MaiaShellHttpDownloadTestAccess::invoke(shell, 4, argv);
}

static int run_http_seq(unsigned status_failure_call) {
    reset_test(FailureMode::none);
    g_status_failure_call = status_failure_call;
    MaiaShell shell;
    shell.init(capture_output);
    char command[] = "http-seq";
    char host[] = "example.test";
    char first_path[] = "/ka1";
    char second_path[] = "/ka2";
    char port[] = "18080";
    char *argv[] = {command, host, first_path, second_path, port};
    return MaiaShellHttpDownloadTestAccess::invoke_http_seq(shell, 5, argv);
}

static void test_successful_download(void) {
    assert(run_download(FailureMode::none) == 0);
    assert(g_vfs.file_exists);
    assert(!g_vfs.file_open);
    assert(g_vfs.file_length == 6U);
    assert(memcmp(g_vfs.file_data, "abcdef", 6U) == 0);
    assert(g_vfs.write_calls == 2U);
    assert(g_vfs.sync_calls == 1U);
    assert(g_vfs.close_calls == 1U);
    assert(g_vfs.unlink_calls == 0U);
    assert(strstr(g_output, "http-download: HTTP status=200 saved 6 bytes") !=
           nullptr);
}

static void test_write_failure_removes_partial_file(void) {
    assert(run_download(FailureMode::write) == 1);
    assert(g_vfs.file_length == 3U);
    assert(!g_vfs.file_exists);
    assert(!g_vfs.file_open);
    assert(g_vfs.close_calls == 1U);
    assert(g_vfs.unlink_calls == 1U);
    assert(strstr(g_output, "http-download: write failed (VFS -10)") !=
           nullptr);
}

static void test_sync_failure_removes_file(void) {
    assert(run_download(FailureMode::sync) == 1);
    assert(g_vfs.file_length == 6U);
    assert(g_vfs.sync_calls == 1U);
    assert(g_vfs.close_calls == 1U);
    assert(g_vfs.unlink_calls == 1U);
    assert(!g_vfs.file_exists);
    assert(strstr(g_output, "http-download: sync failed (VFS -10)") !=
           nullptr);
}

static void test_close_failure_retries_then_removes_file(void) {
    assert(run_download(FailureMode::close) == 1);
    assert(g_vfs.file_length == 6U);
    assert(g_vfs.close_calls == 4U);
    assert(g_vfs.delay_calls == 2U);
    assert(g_vfs.unlink_calls == 1U);
    assert(!g_vfs.file_open);
    assert(!g_vfs.file_exists);
    assert(strstr(g_output, "http-download: close failed (VFS -10)") !=
           nullptr);
}

static void test_http_seq_samples_wifi_counters_around_requests(void) {
    assert(run_http_seq(0U) == 0);
    assert(g_wifi_status_calls == 3U);
    assert(g_http_session_get_calls == 2U);
    assert(g_http_session_close_calls == 1U);
    assert(!g_http_session_open);
    assert(strstr(g_output,
                  "http-seq: wifi status before GET 1: C6 link: ready; "
                  "frames rx 100 err 3") != nullptr);
    assert(strstr(g_output,
                  "http-seq: wifi status after GET 1: C6 link: ready; "
                  "frames rx 108 err 3") != nullptr);
    assert(strstr(g_output,
                  "http-seq: wifi status after GET 2: C6 link: ready; "
                  "frames rx 116 err 4") != nullptr);
    assert(strstr(g_output, "http-seq: connection reused") != nullptr);
}

static void test_http_seq_reports_failed_counter_sample(void) {
    assert(run_http_seq(2U) == 0);
    assert(g_wifi_status_calls == 3U);
    assert(g_http_session_get_calls == 2U);
    assert(strstr(g_output,
                  "http-seq: Wi-Fi status sample failed at after GET 1") !=
           nullptr);
}

int main(void) {
    test_successful_download();
    test_write_failure_removes_partial_file();
    test_sync_failure_removes_file();
    test_close_failure_retries_then_removes_file();
    test_http_seq_samples_wifi_counters_around_requests();
    test_http_seq_reports_failed_counter_sample();
    puts("HTTP download VFS failure tests passed");
    return 0;
}
