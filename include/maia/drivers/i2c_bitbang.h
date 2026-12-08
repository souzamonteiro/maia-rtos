#ifndef MAIA_DRIVERS_I2C_BITBANG_H
#define MAIA_DRIVERS_I2C_BITBANG_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum maia_i2c_result {
    MAIA_I2C_OK = 0,
    MAIA_I2C_INVALID = -1,
    MAIA_I2C_NACK = -2,
    MAIA_I2C_TIMEOUT = -3,
    MAIA_I2C_BUSY = -4,
    MAIA_I2C_VERIFY = -5 /* Device readback differs from requested byte. */
} maia_i2c_result_t;

/* Electrical line masks; release=1 means high impedance, never drive high. */
#define MAIA_I2C_SDA 1U
#define MAIA_I2C_SCL 2U
#define MAIA_I2C_BOTH 3U
/* Caller exclusively owns bus AND callbacks, single master, thread/boot only.
 * No lock, heap, IRQ masking, arbitration or bus recovery is provided.
 * Callbacks must return in bounded time; pause waits at least 5us or returns
 * TIMEOUT if its timebase fails. drive changes the requested mask only;
 * sample returns actual input levels. Context may be NULL if callbacks allow it.
 * No concurrent use or ISR calls. This bus description is immutable in use. */
typedef struct maia_i2c_lines {
    void *context;
    void (*drive)(void *context, unsigned mask, unsigned release);
    unsigned (*sample)(void *context);
    maia_i2c_result_t (*pause)(void *context);
} maia_i2c_lines_t;

/* Address range 0x08..0x77; reserved addresses rejected before touching lines.
 * Up to 40 five-us polls per released-SCL wait, then TIMEOUT. All failures
 * release both lines; NACK attempts STOP, whose failure overrides NACK.
 * BUSY means SDA low before START (no recovery pulses are sent).
 * A valid call may change device's register pointer, never register contents.
 * This read uses STOP between address-pointer write and read, per touch protocol.
 * out changes only after successful read AND STOP. */
maia_i2c_result_t maia_i2c_probe_address(const maia_i2c_lines_t *bus, uint8_t address);
maia_i2c_result_t maia_i2c_read_register16(const maia_i2c_lines_t *bus,
                                        uint8_t address, uint16_t reg, uint8_t *out);
/* Sequential read,1..70bytes without 16bit pointer wrap. Intermediate bytes ACK,
 * last byte NACK; STOP between pointer write/read. Entire out unchanged on any
 * failure, including final STOP. Same exclusive/thread and finite wait contract. */
maia_i2c_result_t maia_i2c_read_register16_block(const maia_i2c_lines_t *bus,
    uint8_t address,uint16_t reg,uint8_t *out,uint32_t bytes);
/* One-byte 16-bit-register read using a repeated START between the register
 * pointer and data phase. The whole bus remains owned until STOP. */
maia_i2c_result_t maia_i2c_read_register16_repeated(
    const maia_i2c_lines_t *bus, uint8_t address, uint16_t reg, uint8_t *out);
/* Write one value to a 16-bit register address. On failure, a write prefix may
 * have reached the device; callers must resynchronize rather than assume rollback. */
maia_i2c_result_t maia_i2c_write_register16(
    const maia_i2c_lines_t *bus, uint8_t address, uint16_t reg, uint8_t value);
/* Same exclusive, bounded bus contract. Read8 uses repeated START and commits
 * out only after STOP. Write8 sends one register/value pair; OK means bus ACK
 * and STOP, not verified device state. On any write error the device may already
 * have accepted data: caller must resynchronize, never assume rollback/retry. */
maia_i2c_result_t maia_i2c_read_register8(const maia_i2c_lines_t *bus,
                                       uint8_t address, uint8_t reg, uint8_t *out);
/* Repeated-START read of 1..70 bytes. The device controls register progression
 * (including FIFO registers); output is committed only after successful STOP. */
maia_i2c_result_t maia_i2c_read_register8_block(const maia_i2c_lines_t *bus,
    uint8_t address, uint8_t reg, uint8_t *out, uint32_t bytes);
maia_i2c_result_t maia_i2c_write_register8(const maia_i2c_lines_t *bus,
                                        uint8_t address, uint8_t reg, uint8_t value);
/* Sequential register write,1..70 bytes. On failure, a prefix may have reached
 * the device; callers must not assume rollback or blindly retry. */
maia_i2c_result_t maia_i2c_write_register8_block(const maia_i2c_lines_t *bus,
    uint8_t address, uint8_t reg, const uint8_t *data, uint32_t bytes);
#ifdef __cplusplus
}
#endif
#endif
