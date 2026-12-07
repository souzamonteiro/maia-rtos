#ifndef MAIA_BOARDS_TAB5_HTTPS_CA_H
#define MAIA_BOARDS_TAB5_HTTPS_CA_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the pinned ISRG Root X1 PEM trust anchor used by the Tab5 fixture. */
const unsigned char *maia_tab5_https_ca_pem(size_t *length);

#ifdef __cplusplus
}
#endif

#endif
