#include <maia/version.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    if (MAIA_RTOS_VERSION_MAJOR != 1 || MAIA_RTOS_VERSION_MINOR != 0 ||
        MAIA_RTOS_VERSION_PATCH != 0 || strcmp(MAIA_RTOS_VERSION_STRING, "1.0.0-alpha")) return 1;
    puts("MaiaRTOS: host metadata contract PASS (no firmware tested)");
    return 0;
}
