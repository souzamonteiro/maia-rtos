#ifndef MAIA_NETWORK_HTTP_SERVER_H
#define MAIA_NETWORK_HTTP_SERVER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Native, opt-in, unauthenticated read-only server. GET / lists up to 32
 * entries of /sd; GET /download?file=/sd/... downloads files up to 1 MiB.
 * GET /health reports readiness. Other paths/methods receive HTTP errors.
 * No upload, deletion, directory browsing, TLS or camera support.
 *
 * Start only after lwIP initialization. Thread context only, interrupts
 * enabled; not ISR-safe. Lifecycle calls are
 * serialized. One reusable NORMAL worker owns sockets and VFS handles; its
 * heap workspace/stack remain allocated after stop. Each client has a 5 s
 * exchange deadline plus up to 100 ms/4 KiB of close-time input draining,
 * subject to scheduler and VFS delays. Stop interrupts socket waits;
 * failed VFS closes retain handles for worker retries rather than leaking them.
 *
 * Return 0 on success; -1 invalid argument/output too small, -2 busy or stop
 * timeout, -3 allocation/task creation failure, -4 socket/kernel failure.
 * Starting the same active port and stopping an already stopped server are
 * idempotent. A different active port returns -2. Status returns 0, not length.
 * A stop timeout leaves cleanup in progress; query status or retry stop.
 */
int32_t maia_http_server_start(uint16_t port);
int32_t maia_http_server_stop(void);
int32_t maia_http_server_status(char *buffer, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
