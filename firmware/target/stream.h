#ifndef PEARL_RING_H
#define PEARL_RING_H
#include <stdint.h>
#include <stddef.h>
enum { RING_WORDS=4800, RING_BYTES=19200 };
/* Live structures shared with the resident packet and interrupt handlers. */
typedef struct {
    uint32_t state, reserved04[2], words, reserved10[2], write_bytes;
    uint32_t reserved1c, low_count, high_count, reserved28[3];
    uint8_t waiting;
} Ring;
_Static_assert(offsetof(Ring,waiting)==0x34,"stream ABI");
typedef struct { uint32_t hz,bits; } AudioFormat;
#ifdef HOST_TEST
volatile uint32_t *mock_reg(uintptr_t address);
#define REG(a) (*mock_reg(a))
#define BYTE(a) REG(a)
#else
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define BYTE(a) (*(volatile uint8_t *)(uintptr_t)(a))
#endif
void ring_update(volatile Ring *, const volatile AudioFormat *, uint32_t buffer);
void output_dma(uint32_t buffer,unsigned bytes,unsigned channel,unsigned port);
#endif
