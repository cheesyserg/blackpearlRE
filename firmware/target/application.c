#include "stream.h"
#define GP(off) (0x106c18u+(off))
#define PLAY GP(0x15468)
#define CAPTURE GP(0x15430)
#define FORMAT GP(0x15f64)
#define BUS GP(0x15420)
#define CONTROL GP(0x153f0)
#define SETTINGS GP(-0x578)
#define HALF(p) (*(volatile uint16_t *)(p))

/* Names describe the observed calling sites. No time unit is assumed for delay_ticks. */
extern unsigned process_audio_report(unsigned,unsigned);
extern void play_event4(unsigned), play_event8(unsigned);
extern void service_play(unsigned,unsigned,unsigned,unsigned);
extern void service_feedback(unsigned,unsigned,unsigned);
extern void service_bus(unsigned,unsigned,unsigned,unsigned);
extern void service_capture(unsigned,unsigned);
extern void capture_event8(unsigned), capture_event4(unsigned);
extern void check_play(unsigned,unsigned,unsigned);
extern void poll_control(unsigned), poll_input(unsigned,unsigned);
extern void sync_streams(unsigned,unsigned,unsigned,unsigned,unsigned);
extern int dispatch_event(unsigned);
extern void check_output(unsigned), apply_setting(unsigned);
extern void poll_end(void), delay_ticks(unsigned);
extern void request_reset(void) __attribute__((noreturn));

__attribute__((section(".deferred"),noinline))
static void service_deferred(void)
{
    unsigned event=BYTE(GP(-0x72c));
    if (event==2) {
        HALF(GP(0x1664c)+12)=2;
        dispatch_event(GP(0x1664c));
        BYTE(GP(-0x72c))=0;
    } else if (event==3) {
        apply_setting(BYTE(GP(0x15f4c)));
        BYTE(GP(-0x72c))=0;
    }
    poll_end();
}

__attribute__((section(".panel_poll"),noinline))
static void poll_inputs(void)
{
    poll_control(GP(-0x784));
    poll_input(2,GP(-0x77c));
    poll_input(3,GP(-0x780));
    unsigned index=BYTE(GP(0x15f5e));
    sync_streams(PLAY,CAPTURE,BUS,SETTINGS,HALF(GP(-0x697c)+2*index));
    check_output(PLAY);
}

__attribute__((section(".poll")))
void poll_board(void)
{
    if ((int32_t)REG(GP(-0x6f0))>1) {
        if (REG(GP(0x153e4))==1) {
            delay_ticks(10);
            request_reset();
        }
        process_audio_report(GP(0x1b2e4),GP(-0x6d8));
        /* +4 and +8 are pending flags. Capture consumes them in reverse. */
        play_event4(PLAY);
        play_event8(PLAY);
        service_play(PLAY,CONTROL,FORMAT,SETTINGS);
        service_feedback(PLAY,GP(-0x710),SETTINGS);
        service_bus(BUS,PLAY,CAPTURE,GP(0x153c4));
        service_capture(CAPTURE,FORMAT);
        capture_event8(CAPTURE);
        capture_event4(CAPTURE);
        check_play(PLAY,CONTROL,SETTINGS);
        poll_inputs();
    }
    service_deferred();
}
