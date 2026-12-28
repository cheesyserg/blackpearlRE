#include "pearl.h"

/* 4800314c press, 480031ec release (table at 4800d86c indexed by code-15).
   The event code is byte 4 in the firmware event object. */
void key_event(Keys *keys, uint8_t code, bool pressed, unsigned system_state)
{
    keys->idle = 0;
    if (system_state == 3 && code != 0x0f) return;
    unsigned index;
    switch (code) {
    case 0x29: index = 0; break; /* HID volume increment */
    case 0x2a: index = 1; break; /* HID volume decrement */
    case 0x28:
    case 0x0f: index = 2; break; /* HID play/pause */
    default: return;
    }
    uint32_t *phase = &keys->phase[index];
    if (pressed) {
        *phase = 1;
        keys->report(1u << index);
    } else if (*phase == 2) {
        keys->report(0);
        *phase = 0;
    } else if (*phase == 1) {
        *phase = 5; /* release arrived before report completion */
    }
}

/* 480108bc, first three slots. The USB side advances the phase separately. */
void poll_releases(Keys *keys)
{
    for (unsigned i = 0; i < 3; ++i)
        if (keys->phase[i] == 3) {
            keys->phase[i] = 0;
            keys->report(0);
        }
}

/* 48004150 and 4800412c, specialized for the pads used by 48004250. */
static void pwm(MapRegister map, unsigned pad, unsigned duty)
{
    unsigned channel = pad == 33 ? 1 : pad;
    *map(0x20002000) |= 0x08040000;
    *map(0x20003000) |= 0x08040000;
    *map(0x20110000 + 4*pad) = 9;
    *map(0x20002040 + 4*channel) = 0x75;
    volatile uint32_t *control = map(0x20100000 + 4*channel);
    *control = (duty << 16) | 0xff00;
    *control |= 1;
}

/* 48002fa4. Component names assume RGB argument order. The caller uses
   brightness 255 with divisor 255.0, so the components pass through. */
bool led_effect(MapRegister map, unsigned effect, int flashes, int duration, int tick)
{
    static const uint8_t rgb[][3] = {
        {255,255,255}, {0,255,0}, {255,0,0}, {0,0,255}, {0,0,0}, {102,0,255}
    };
    if (effect > 5 || effect == 4) return tick == 0;
    /* RISC-V signed division by zero yields -1, remainder returns dividend. */
    int period = flashes ? duration / flashes : -1;
    int phase = period ? tick % period : tick;
    int half = flashes ? duration / (2LL * flashes) : -1;
    if (phase > half) {
        pwm(map,5,rgb[effect][2]);
        pwm(map,3,rgb[effect][0]);
        pwm(map,33,rgb[effect][1]);
    } else {
        *map(0x20110014) = 0x10;
        *map(0x2011000c) = 0x10;
        *map(0x20110084) = 0x10;
    }
    return tick == 0;
}

/* 48017c80, USB interrupt branch. */
void report_complete(Keys *keys)
{
    for (unsigned i = 0; i < 3; ++i) {
        if (keys->phase[i] == 1) keys->phase[i] = 2;
        else if (keys->phase[i] == 5) keys->phase[i] = 3;
    }
}

/* 4800fbc8..4800fca0. Pass GP offsets to the adapter instead of creating
   invalid host pointers. IDs >= 40 skip the direct pad setup in 480034b8. */
void register_keys(RegisterKey add, MapRegister map)
{
    add(15,0x15f14,0x2354,0x23,0);
    *map(0x2011003c) |= 0xc0;
    add(40,0x15e90,0x51c8,3,0);
    add(41,0x15ee8,0x51c8,3,0);
    add(42,0x15ebc,0x51c8,3,0);
    add(43,0x15e64,0x51c8,0x63,0);
    *map(0x2011003c) |= 0xc0;
    add(44,0x15e38,0x51c8,0x63,0);
    *map(0x2011003c) |= 0xc0;
    add(45,0x15e0c,0x51c8,0x20,0);
}
