#ifndef PEARL_H
#define PEARL_H
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    void (*write)(uint8_t device, const uint8_t packet[5]);
    uint8_t (*read)(uint8_t device, uint32_t reg);
    void (*delay)(unsigned ticks);
} Bus;

typedef struct {
    uint32_t hz;
    uint8_t mode;             /* 0 PCM, 1 or 2 DSD paths */
    uint8_t volume[2];        /* raw values for devices 31 and 33 */
    uint8_t filter;           /* gp+15f4a */
    bool output_option;      /* gp+1541c */
    bool hp_option;          /* gp+15f52 */
} Stream;

bool configure_pair(const Bus *, const Stream *);
void change_filter(const Bus *, uint8_t device, uint8_t filter);
void power_down(const Bus *, uint8_t device, bool alternate);

typedef struct {
    uint32_t phase[3];       /* gp+153fc, 15400, 15404 */
    uint8_t idle;            /* gp+154a8 */
    void (*report)(uint8_t mask);
} Keys;
void key_event(Keys *, uint8_t code, bool pressed, unsigned system_state);
void report_complete(Keys *);
void poll_releases(Keys *);
typedef volatile uint32_t *(*MapRegister)(uint32_t address);
bool led_effect(MapRegister, unsigned effect, int flashes, int duration, int tick);
typedef void (*RegisterKey)(unsigned id, uint32_t gp_offset, unsigned config,
                            unsigned events, unsigned option);
void register_keys(RegisterKey, MapRegister);

typedef struct {
    void (*gate)(unsigned);
    void (*reset_line)(unsigned);
    void (*delay)(unsigned);
    void (*set_rate)(uint32_t);
    void (*port)(uint32_t, unsigned, unsigned, unsigned, unsigned, unsigned);
    void (*start)(uint32_t, unsigned, unsigned, unsigned, unsigned);
    void (*finish)(unsigned);
    void (*notify)(void);
} AudioHooks;
typedef struct {
    uint8_t request;
    unsigned state;
    unsigned format;
    bool keep_pad22;
} Transition;
bool switch_rate(const Bus *, const Stream *, Transition *, const AudioHooks *, MapRegister);
#endif
