#ifndef PEARL_BOARD_H
#define PEARL_BOARD_H
#include "pearl.h"

/* Wire this to an MMIO adapter only on the actual target. */
typedef struct {
    MapRegister reg;
    void (*fifo16)(uint32_t address, uint16_t word);
    void (*delay)(unsigned ticks);
    int trim48, trim44;
    void (*delay_us)(unsigned);
    uint16_t (*read16)(uint32_t address);
} Board;

typedef struct {
    int32_t adc[2];
    uint8_t effect, flashes;
    int16_t tick, duration;
    bool restore;
} Panel;

void board_init(Board *, Panel *);
void sample_keys(const Board *, Panel *);
bool key_low(const Board *, const Panel *, unsigned id);
void panel_led(const Board *, Panel *, bool enabled, unsigned state, unsigned mode);
void hid_send(const Board *, uint8_t mask);
void hid_interrupt(const Board *, Keys *);
uint8_t dac_volume(int16_t channel, int16_t trim, int16_t ui, int16_t offset);
void bind_board(Board *, Keys *, AudioHooks *);
#endif
