#include "transport.h"

/* I2C0. The context-free DAC bus interface binds one peripheral. */
static I2c *port;
#define REG(a) (*port->map(a))

/* 2cbc -> 145f4 (RAM 4cac), 7f64, 7f90, 7fdc. */
static void prepare(void)
{
    REG(0x20003000) &= ~0x1000u;
    for (unsigned i=6; i<=7; ++i) {
        volatile uint32_t *pad = port->map(0x20110000+4*i);
        *pad = (*pad & ~15u) | 4;
    }
    for (unsigned i=6; i<=7; ++i) REG(0x20110000+4*i) |= 0xc0;
    REG(0x20002000) |= 0x1000;
    REG(0x20003000) |= 0x1000;
    REG(0x20002028) &= ~3u;
    REG(0x20002028) = 1;
    REG(0x20070000) = 0x10000 | ((24000000u/2/100000) << 8);
}

/* Firmware waits indefinitely. Use a bounded poll with a sticky error so
   a failed read cannot lead to a sequence of writes based on invalid data. */
static bool command(unsigned word)
{
    unsigned done = word == 0x21ff ? 1 : 2;
    REG(0x20070004) = word;
    for (unsigned i=0; i<port->poll_limit; ++i) {
        if (REG(0x2007000c) & done) {
            REG(0x2007000c) = done;
            return true;
        }
    }
    port->timeout = true;
    return false;
}

static bool send(uint8_t dev, const uint8_t *bytes, unsigned length)
{
    if (port->timeout) return false;
    prepare();
    if (!command(0x1100 | (dev<<1))) return false;
    for (unsigned i=0; i<length; ++i)
        if (!command(0x100 | bytes[i])) return false;
    return command(0x21ff);
}

static void write_packet(uint8_t dev, const uint8_t packet[5])
{
    (void)send(dev,packet,5);
}

static uint8_t read_register(uint8_t dev, uint32_t reg)
{
    /* f9a8 issues STOP between the pointer write and single-byte read. */
    uint8_t addr[] = {reg>>16, reg>>8, reg, 1};
    if (!send(dev,addr,4) || !command(0x1001 | (dev<<1)) || !command(0x100))
        return 0;
    uint8_t data = REG(0x20070014);
    return command(0x21ff) ? data : 0;
}

Bus bind_i2c(I2c *i, void (*delay_ms)(unsigned))
{
    port=i;
    port->timeout=false;
    return (Bus){write_packet,read_register,delay_ms};
}
