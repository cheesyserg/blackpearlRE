#include "board.h"

/* Single dongle binding for the existing context-free AudioHooks ABI. */
static Board *hw;
#define REG(addr) (*hw->reg(addr))

/* 7f10, signed USB units to half-dB attenuation codes. */
uint8_t dac_volume(int16_t channel, int16_t trim, int16_t ui, int16_t offset)
{
    int total = (int)channel + trim + ui + offset;
    if (total < -30720) total = -30720;
    if (total > 0) total = 0;
    return (uint8_t)(-total / 128);
}

static void send_mask(uint8_t mask) { hid_send(hw,mask); }
static void gate(unsigned value) { (void)value; } /* 2b38 returns zero */
static void reset_line(unsigned value) { REG(0x2011008c) = value ? 16 : 528; }
static void finish(unsigned value)
{
    REG(0x20110088) = value ? 16 : 528;
    REG(0x20110088) |= 0xc0;
}

static void field(uint32_t address, uint32_t mask, uint32_t value)
{
    REG(address) = (REG(address) & ~mask) | value;
}

/* 9044..91ae. The constants are binary64 values from dc38 and dc58.
   Keep the original scratch-register behavior when no upper edge is seen. */
static void calibrate(bool family44)
{
    unsigned phase = 0;
    double ratio = family44 ? 1.881600022315979 : 2.0480000972747803;
    for (unsigned i=0; i<16; ++i) {
        field(0x21000010,0xf0000,i<<16);
        hw->delay(1);
        REG(0x21001010) |= 1;
        REG(0x20002000) |= 32;
        REG(0x20003000) |= 32;
        REG(0x20002060) = 5;
        REG(0x20002064) = 11;
        hw->delay(2);
        REG(0x20010020) = 3;
        REG(0x20010040) = 3;
        hw->delay_us(130);
        double target = REG(0x20010028) * ratio;
        uint32_t measured = REG(0x20010048);
        if (measured >= (uint32_t)(target * 0.9958339929580688) &&
            measured <= (uint32_t)(target * 1.0041660070419312)) {
            if (!phase) {
                REG(0x20008004) = i;
                phase = 1;
            }
        } else if (phase == 1) {
            REG(0x20008008) = i-1;
            phase = 2;
        }
        REG(0x21001010) &= ~1u;
        hw->delay_us(60);
        REG(0x20010020) = 0;
        REG(0x20010040) = 0;
        REG(0x20002000) &= ~32u;
        REG(0x20003000) &= ~32u;
    }
    int end = REG(0x20008008) & 255;
    int start = REG(0x20008004) & 255;
    unsigned midpoint = start + (end-start)/2;
    field(0x21000010,0xf0000,(midpoint & 15)<<16);
}

/* 9358 -> 8fb4. The reciprocal multiply and fused remainder test select
   the 44.1 kHz family when the input is divisible by 44100. */
static void set_rate(uint32_t hz)
{
    bool family44 = hz % 44100 == 0;
    int trim = family44 ? hw->trim44 : hw->trim48;
    field(0x21001010,0x1f00,0x200);
    field(0x21001010,0x1f0000,family44 ? 0x30000 : 0x40000);
    REG(0x21001014) = family44 ? 0xc3611 : 0x18937;
    field(0x21001010,12,4);
    field(0x21001010,0xf0,0x40);
    REG(0x21001010) |= 2;
    if (trim == -1) {
        calibrate(family44);
    } else {
        field(0x21000010,0xf0000,((unsigned)trim & 15) << 16);
    }
    REG(0x20008004) = 0;
    REG(0x20008008) = 0;
    field(0x21001010,0xf0,0x10);
    REG(0x21001010) |= 1;
}

/* 99ec and 9a2c */
static void cycle_clock(unsigned port)
{
    unsigned bit = 0x4000u << port;
    REG(0x20003000) &= ~bit;
    REG(0x20002000) &= ~bit;
    REG(0x20003000) |= bit;
    REG(0x20002000) |= bit;
}

/* 99b8 and 9814. Only the block-size 128 path used by switch_rate. */
static void divider(unsigned port, uint32_t source, uint32_t bit_clock)
{
    unsigned div = source < bit_clock ? 0 : (source + bit_clock - 1) / bit_clock;
    if (div <= 255) REG(0x20002078 + 4*port) = ((div-1) << 4) | 3;
}

/* 9910 and 9990. Flatten the OR-reduced stack fields into register words. */
static void enable_port(unsigned index, uint32_t format)
{
    static const unsigned pads[2][4] = {{0,1,2,2},{40,40,22,40}};
    uint32_t base = 0x20140000 + (index << 16);
    REG(0x20003000) |= 0x4000u << index;
    REG(0x20002000) |= 0x4000u << index;
    for (unsigned i=0; i<4; ++i) {
        unsigned pad = pads[index][i];
        if (pad < 40) field(0x20110000 + 4*pad,15,6);
    }
    REG(base) = 0x08080000 | format | 128 | 16;
    REG(base+8) = 0x30304;
    REG(base+12) = index ? 0 : 6;
    REG(base+8) &= ~1u;
    REG(base+8) |= 1;
    if (!index) field(base+8,0x30000,0x10000);
}

/* 939c. The chip ID gates the first port only. */
static void port0(uint32_t hz, unsigned bits, unsigned block, unsigned special,
                  unsigned alternate, unsigned mode)
{
    if (block != 128 || alternate || !hz) return;
    cycle_clock(0);
    for (unsigned i=0; i<3; ++i) field(0x20110000+4*i,0xc0,0x40);
    switch (REG(0x20000000) & ~0x10000u) {
    case 0x49004480: case 0x49004080: if (hz > 384000) return; break;
    case 0x49104480: if (hz > 768000) return; break;
    case 0x49204480: break;
    default: return;
    }
    unsigned fmt;
    if (special) {
        divider(0,45158400,(mode == 1 ? hz/2 : hz)*32);
        fmt = 0x204 | 0xc00 | (mode == 1 ? 0x800000 : 0xc00100);
    } else {
        divider(0,hz%44100 ? 49152000 : 45158400,hz*64);
        fmt = 0x104 | (bits == 24 ? 0x2800 : bits == 32 ? 0xc00 : 0);
    }
    enable_port(0,fmt);
}

/* 96d0, companion port uses twice the stream rate. */
static void port1(uint32_t hz, unsigned bits, unsigned block, unsigned a, unsigned b)
{
    (void)bits;
    if (block != 128 || a || b || !hz) return;
    cycle_clock(1);
    divider(1,hz%44100 ? 49152000 : 45158400,hz*128);
    enable_port(1,0xc02);
}

void bind_board(Board *board, Keys *keys, AudioHooks *hooks)
{
    hw = board;
    keys->report = send_mask;
    *hooks = (AudioHooks){gate,reset_line,board->delay,set_rate,port0,port1,finish,0};
}
