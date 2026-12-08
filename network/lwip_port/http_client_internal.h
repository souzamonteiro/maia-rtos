#ifndef MAIA_HTTP_CLIENT_INTERNAL_H
#define MAIA_HTTP_CLIENT_INTERNAL_H

#include <maia/network/http_client.h>

#include <sys/types.h>

#define MAIA_HTTP_LOCATION_MAX_BYTES 512U
#define MAIA_HTTP_MAX_REDIRECTS 5U
#define MAIA_HTTP_PATH_MAX_BYTES 255U

typedef struct {
    void *context;
    int (*wait)(void *context, int want_write, uint64_t deadline_us);
    ssize_t (*send_data)(void *context, const void *data, size_t length);
    ssize_t (*receive_data)(void *context, void *data, size_t length);
    int (*close_connection)(void *context);
} maia_http_transport_t;

maia_http_get_result_t maia_http_get_over_transport(
    const maia_http_transport_t *transport, const char *host, uint16_t port,
    const char *path, uint32_t timeout_ms, uint64_t deadline_us,
    size_t max_body_bytes,
    maia_http_body_sink_fn body_sink, void *body_sink_context,
    maia_http_response_t *response, char *redirect_location,
    size_t redirect_location_capacity);

int maia_http_status_is_redirect(uint16_t status_code);
int maia_http_redirect_resolve(const char *scheme, const char *host,
                               uint16_t port, const char *base_path,
                               const char *location, char *next_path,
                               size_t next_path_capacity);

#endif
