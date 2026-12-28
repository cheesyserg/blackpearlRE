#ifndef PEARL_TRANSPORT_H
#define PEARL_TRANSPORT_H
#include "board.h"

typedef struct {
    MapRegister map;
    unsigned poll_limit;
    bool timeout;
} I2c;
Bus bind_i2c(I2c *, void (*delay_ms)(unsigned));

enum Profile { HID_ONLY, PLAYBACK, DUPLEX, LEGACY_PLAYBACK, LEGACY_DUPLEX };
typedef struct {
    enum Profile profile;
    uint8_t address, pending_address, configuration, alt[4];
    uint32_t rate[2];
    int16_t volume[3];
    uint8_t reply[98];
    const uint8_t *next;
    unsigned remaining;
    bool zlp, pending, dirty;
} Usb;
void usb_reset(Usb *, enum Profile);
/* Complete SETUP and optional OUT data. Returns false to stall. */
bool usb_setup(Usb *, const uint8_t setup[8], const uint8_t *out, unsigned size);
int usb_in_packet(Usb *, uint8_t packet[64]);
void usb_status_complete(Usb *);
bool usb_playback(Usb *, Stream *, Transition *);
typedef struct {
    uint32_t source, source_stride, destination, destination_stride, count, control;
    unsigned channel;
} Transfer;
bool dma_plan(Transfer *, bool capture, unsigned bits, uint32_t memory, unsigned bytes);
void dma_submit(const Board *, const Transfer *, unsigned hart);
/* Caller supplies the USB FIFO byte accesses. */
typedef struct {
    Usb usb;
    uint8_t setup[8];
    bool awaiting_out;
    uint8_t (*read8)(uint32_t);
    void (*write8)(uint32_t,uint8_t);
} ControlPipe;
void ep0_service(ControlPipe *, const Board *);
bool arm_audio(const Board *, const Usb *, bool capture, uint32_t buffer,
               unsigned capacity, unsigned bytes, unsigned hart);
bool packet_silent(const uint32_t *, unsigned samples, unsigned mode);
void usb_attach(const Board *, bool high_speed, unsigned hart);
void usb_fifos(const Board *, enum Profile);
bool feedback_send(const Board *, const Usb *);
unsigned dma_complete(const Board *);
bool unpack_pcm(const uint8_t *payload, unsigned bytes, unsigned bits,
                unsigned mode, uint32_t *words, unsigned capacity);
#endif
