#include "board.h"
#define REG(addr) (*board->reg(addr))

/* 0x8698, only the two input configurations requested at fb70 and fb7c. */
static void setup_adc(const Board *board, unsigned input)
{
    REG(0x20003000) |= 1u << 27;
    REG(0x20002000) |= 1u << 27;
    REG(0x21003000) |= 1;
    REG(0x21002000) |= 1;
    REG(0x21002010) = 0;
    REG(0x2101002c) = 3;
    REG(0x21004000) |= 0x1000;
    REG(0x21010000 + 4*input) = 0x352c0f;
    if (input == 0) REG(0x21005000) = 0x20;
    else REG(0x21005004) |= 0x20;
    REG(0x2101004c) |= 0x1000u << input;
    REG(0x21010044) |= 0x1000u << input;
    REG(0x21010030) = 0x101;
    REG(0x21010040) = 1;
}

void board_init(Board *board, Panel *panel)
{
    *panel = (Panel){.adc={1023,1023}};
    /* 2d1c calls 2a88, 2a38, 2a68 in that order. */
    REG(0x20110088) = 0x10;
    REG(0x20110088) |= 0xc0;
    REG(0x200020f8) = 0x106;
    REG(0x20110300) = 1;
    REG(0x20110310) = 1024;
    REG(0x2011008c) = 0x10;
    REG(0x20110010) = 0x210;
    setup_adc(board,0);
    setup_adc(board,1);
    REG(0x20110010) = 0x210;
    REG(0x2011003c) = 0x20; /* 34b8, only ID below 40 */
    REG(0x2011003c) |= 0xc0;
}

/* 14a98, retain previous samples until ready. Status is write-one-to-clear. */
void sample_keys(const Board *board, Panel *panel)
{
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t mask = 1u << i;
        if (REG(0x2101004c) & mask) {
            panel->adc[i] = (int32_t)REG(0x21010050 + i*4);
            REG(0x2101004c) = mask;
        }
    }
}

/* 11c9c (RAM 2354) and 14b10 (RAM 51c8) return zero for asserted.
   Expose positive logic to the caller. Gaps are intentional. */
bool key_low(const Board *board, const Panel *panel, unsigned id)
{
    int32_t a = panel->adc[0], b = panel->adc[1];
    switch (id) {
    case 15: return !(REG(0x20110110) & (1u << 15));
    case 40: return a < 34;
    case 41: return a >= 52 && a <= 118;
    case 42: return a >= 120 && a <= 278;
    case 43: return b >= 101 && b <= 193;
    case 44: return b >= 195 && b <= 278;
    case 45: return b >= 11 && b <= 99;
    default: return false;
    }
}

/* fd70 -> 10010. Steady output is direct GPIO. Temporary effects use PWM.
   Timer servicing is external to this function, as in the image. */
void panel_led(const Board *board, Panel *panel, bool enabled, unsigned state, unsigned mode)
{
    const unsigned low = 0x10, high = 0x210;
    if (!enabled) {
        REG(0x20110014) = high;
        REG(0x2011000c) = high;
        REG(0x20110084) = high;
    } else if (panel->effect) {
        /* Jump table d7e4, RAM targets plus f948. */
        static const uint8_t colors[] = {0,0,0,5,5,5,2,2,1,3};
        unsigned e = panel->effect;
        if (e > 9 || !led_effect(board->reg,colors[e],panel->flashes,
                                 panel->duration,panel->tick)) return;
        if (e == 7 || e == 8) {
            panel->flashes = 0;
            panel->duration = 100;
            panel->tick = 50;
            panel->effect++;
        } else {
            panel->effect = 0;
            panel->restore = true;
        }
    } else if (mode <= 2) {
        REG(0x20110084) = state == 1 && mode == 0 ? low : high;
        REG(0x2011000c) = state == 1 && mode != 0 ? low : high;
        REG(0x20110014) = state == 1 ? high : low;
    }
}

/* 17554 -> 17520 -> 15e8c -> 1708c. Endpoint 6, aligned two-byte
   consumer report. Keep the FIFO access 16-bit, never a 32-bit store. */
void hid_send(const Board *board, uint8_t mask)
{
    board->fifo16(0x200d0038,3u | ((uint16_t)mask << 8));
    REG(0x200d000c) = (REG(0x200d000c) & 0xff00ffffu) | (6u << 16);
    uint16_t status = board->read16(0x200d0012);
    REG(0x200d0010) = board->read16(0x200d0010) | ((uint32_t)((status & 0xff00) | 1) << 16);
}

/* 17c7c branch only. Caller must share the interrupt snapshot if the
   controller clears status on read. */
void hid_interrupt(const Board *board, Keys *keys)
{
    if (board->read16(0x200d0002) & (1u << 6)) report_complete(keys);
}
