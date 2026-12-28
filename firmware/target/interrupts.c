#include "stream.h"
#define SLOT(name) __attribute__((section("." #name),noinline))
#define GP(off) (0x106c18u+(off))
#define PLAY GP(0x15468)
#define CAPTURE GP(0x15430)
#define FORMAT GP(0x15f64)
#define PROFILE REG(GP(-0x78c))
#define USB_STATE REG(GP(-0x6f0))
#define USB 0x200d0000u
#define HALF(p) (*(volatile uint16_t *)(p))

/* Retained functions use the integer ilp32 ABI. Addresses in firmware.ld. */
extern void poll_board(void), process_audio(unsigned,unsigned,unsigned,unsigned);
extern void idle_audio(unsigned,unsigned,unsigned);
extern void finish_out(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
extern void finish_in(unsigned), stream_event(unsigned,unsigned);
extern void capture_event(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);

extern void reset_bus(void), ep0_idle(unsigned);
extern void control_a(unsigned,unsigned,unsigned,unsigned);
extern void control_b(unsigned,unsigned,unsigned,unsigned);
extern void receive7(unsigned,unsigned), receive5(unsigned,unsigned);
extern void transmit_a(unsigned,unsigned,unsigned,unsigned,unsigned);
extern void transmit_b(unsigned,unsigned,unsigned,unsigned,unsigned);
extern void send_feedback(unsigned);

SLOT(helpers) static int service_audio(void)
{
    poll_board();
    if (BYTE(GP(0x15f4f)))
        process_audio(PLAY,FORMAT,GP(-0x768),BYTE(PLAY));
    else
        idle_audio(0,0,0); /* Active-low RGB, all three pads high. */
    return 0;
}

/* Serial audio enable bits are cleared even on re-enable. */
SLOT(port_gate) void port_gate(unsigned port,unsigned bits,unsigned enable)
{
    unsigned address=0x20140008u+(port<<16);
    REG(address)&=~bits;
    if (enable==1) REG(address)|=bits;
}

SLOT(port_off) int port_off(unsigned port)
{
    if (port<2) {
        unsigned keep=~(0x4000u<<port);
        REG(0x20003000)&=keep;
        REG(0x20002000)&=keep;
    }
    return 0;
}

SLOT(address) void usb_address(unsigned address)
{
    REG(USB)=(REG(USB)&~255u)|address;
}

SLOT(power) void usb_power(unsigned power)
{
    REG(USB)=(REG(USB)&0xffff00ffu)|(power<<8);
}

SLOT(select_ep) void select_endpoint(unsigned ep)
{
    if (ep<=15) REG(USB+12)=(REG(USB+12)&0xff00ffffu)|(ep<<16);
}

SLOT(tick) int application_tick(void) { return service_audio(); }

SLOT(channel) void dma_channel(unsigned ch,unsigned on)
{
    REG(0x20021000)=(0x10000u | !!on)<<ch;
}

SLOT(mask) void dma_mask(unsigned ch,unsigned bits,unsigned on)
{
    unsigned mask=bits<<ch;
    if (on) REG(0x2000801c)|=mask;
    else REG(0x2000801c)&=~mask;
    REG(0x20021004)=REG(0x2000801c);
}

/* Pending bits are acknowledged individually with a fresh status read.
   A callback can cause another completion before this ISR returns. */
SLOT(helpers) static int take(unsigned ch)
{
    unsigned bit=1u<<ch;
    if (!(REG(0x20021008)&bit)) return 0;
    REG(0x20021008)=REG(0x20021008)&bit;
    return 1;
}

static inline void log_event(unsigned message)
{
    ((void (*)(unsigned))REG(0x80080))(message);
}

SLOT(dma_irq) void dma_irq(void)
{
    if (take(0))
        finish_out(7,PLAY,GP(0x153f0),REG(FORMAT),REG(FORMAT+4),GP(-0x54c),0);
    if (take(1)) finish_in(1);
    take(4);
    if (take(2)) {
        unsigned tick=REG(GP(-0x714));
        if (tick==REG(GP(-0x718))) {
            /* No USB progress since the previous output ring completion. */
            port_gate(0,1,0);
            port_off(0);
            port_gate(1,1,0);
            port_off(1);
            dma_channel(2,0);
            dma_channel(7,0);
            BYTE(PLAY+0x34)=1;
            REG(PLAY+0x38)=2;
        } else REG(GP(-0x718))=tick;
    }
    take(7);
    if (take(5)) {
        stream_event(0,PLAY);
        log_event(0x4800d834);
    }
    if (take(6)) {
        capture_event(1,CAPTURE,GP(0x12cb4),0,REG(FORMAT+8),REG(FORMAT+12));
        log_event(0x4800d840);
    }
    take(3);
}

SLOT(helpers) static void usb_reset(void)
{
    reset_bus();
    REG(0x20006000)&=~128u;
    if (REG(GP(0x15428))==3)
        usb_address(BYTE(GP(-0x778)));
    REG(GP(0x15428))=0;
    REG(USB+8)=(REG(USB+8)&0xffffff)|0x07000000;
    unsigned profile=PROFILE;
    if (profile<=1)
        usb_power(profile ? 0x71 : 0x41);
}

SLOT(usb_irq) void usb_irq(void)
{
    unsigned bus=BYTE(USB+10);
    unsigned tx=HALF(USB+2);
    unsigned rx=HALF(USB+4);
    if (bus&4) usb_reset();
    if (tx&1) {
        select_endpoint(0);
        if (!(REG(GP(0x1547c))|REG(GP(0x153e8)))) ep0_idle(0);
        else {
            unsigned profile=PROFILE;
            if (profile==0) control_a(PLAY,FORMAT,GP(0x153e4),GP(0x153f0));
            if (profile==1) control_b(PLAY,FORMAT,GP(0x153e4),GP(0x153f0));
        }
    }
    if (rx&128) receive7(GP(0x1b2d4),0);
    if (rx&32) receive5(GP(0x1b2c4),0);
    if (tx&64) {
        /* EP6 completion visits the last two report slots in reverse order. */
        for (unsigned i=0;i<5;i++) {
            unsigned addr=GP(0x153fc)+4*(i<3 ? i : 7-i);
            unsigned state=REG(addr);
            if (state==1 || state==5) REG(addr)=i<3 && state==1 ? 2 : 3;
        }
    }
    if ((bus&1) && (int32_t)USB_STATE>1 && REG(GP(0x15420))) {
        REG(GP(0x15428))=1;
        REG(GP(0x15420))=0;
    }
    if (bus&2) {
        REG(0x21000004)|=1;
        REG(GP(0x15424))=1;
    }
    if (tx&2) {
        unsigned state=USB_STATE;
        if (state==3 || state==2)
            (state==3 ? transmit_b : transmit_a)(CAPTURE,GP(0x1b2f0),
                REG(FORMAT+8),REG(FORMAT+12),GP(0x12cb4));
        else goto count_only;
    }
    if ((tx&8) && USB_STATE==3) send_feedback(GP(-0x710));
count_only:
    if (tx&8) REG(GP(-0x6e8))++;
}

SLOT(usb_entry) void usb_entry(void) { usb_irq(); }
