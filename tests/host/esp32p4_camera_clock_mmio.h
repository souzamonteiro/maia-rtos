#include <stdint.h>

volatile uint32_t *maia_camera_clock_test_mmio(uint32_t address);

#define MAIA_MMIO32(address) (*maia_camera_clock_test_mmio((uint32_t)(address)))
