#include "device.h"
extern void port_gate(u32,u32,u32),dma_channel(u32,u32),send_report(u32,u32);
void start_timer(u32);
extern int port_off(u32);
extern void usb_start(u32),delay_ms(u32);
#define FORMAT GP(0x15f64)
#define TIMER 0x20010000u
#define CALL(p,x) ((void (*)(u32))REG(p))(x)

AT(init_play) void init_play(u32 p)
{
    REG(p)=0;
    REG(p+4)=0;
    REG(p+8)=0;
    REG(p+24)=0;
    REG(p+28)=0;
    REG(p+12)=2;
    REG(p+16)=0;
    REG(p+32)=0;
    REG(p+36)=0;
    REG(p+20)=0;
    BYTE(p+40)=0;
    REG(p+44)=0;
    BYTE(p+52)=1;
    REG(p+48)=0;
    REG(p+56)=0;
    REG(p+60)=0;
    BYTE(p+64)=0;
}
AT(reset_play) void reset_play(u32 p)
{
    REG(p+28)=0;
    REG(p+24)=0;
    REG(p+32)=0;
    REG(p+36)=0;
    BYTE(p+52)=1;
    REG(p+48)=0;
    BYTE(p+64)=0;
}
extern u32 core_frequency(void);
static volatile u32 idle_since __attribute__((section(".pm_state")));
static inline u32 now(void)
{
    u32 ticks;
    __asm__ volatile("csrr %0,mcycle":"=r"(ticks));
    return ticks;
}
AT(pm_stop) static void stop_ports(void)
{
    port_gate(0,1,0);
    port_off(0);
    port_gate(1,1,0);
    port_off(1);
    dma_channel(2,0);
    dma_channel(7,0);
}
/* Called on alt zero or a stalled stream. Only retain an initialized PCM pair. */
AT(pm_hold) void idle_pcm(u32 play)
{
    if (REG(play)!=1 || REG(play+44) || !power_policy) {
        REG(play)=2;
        return;
    }
    REG(play)=PCM_HELD;
    extern void effects_restart(void);
    effects_restart(); /* Preserve the usual new-stream DSP reset on warm resume. */
    stop_ports();
    REG(play+56)=0;
    reset_play(play);
    idle_since=now();
}
AT(pm_poll) static void expire_pcm(u32 play)
{
    if (REG(play)!=PCM_HELD) return;
    if (!power_policy || (power_policy==1 && now()-idle_since>=5*core_frequency()))
        REG(play)=2;
}
AT(feedback_body) static void restart_playback(u32 play,u32 feedback,u32 settings)
{
    REG(play)=3;
    /* Stop the old reader before accepting bytes for the next stream.
       DAC shutdown can take several packets. Never rewind after that. */
    stop_ports();
    reset_play(play);
    CALL(settings+36,BYTE(play+44));
    CALL(settings+16,1);
    CALL(settings+12,1);
    REG(feedback)=(u32)((float)REG(FORMAT)*1.024f*8.0f);
    REG(GP(-0x6e8))=0;
    BYTE(GP(-0x6ec))=0;
    CALL(settings+32,0);
    u32 callback=REG(GP(-0x744));
    if (callback) ((void (*)(void))callback)();
}
AT(service_feedback) void service_feedback(u32 play,u32 feedback,u32 settings)
{
    expire_pcm(play);
    if (REG(play)==2) restart_playback(play,feedback,settings);
}
AT(init_audio) void init_audio(u32 high)
{
    REG(0x20002000)|=32;
    REG(0x20003000)|=32;
    REG(0x20002064)=13;
    if (high<=1) REG(TIMER+68)=high ? 4000 : 500;
    REG(TIMER+64)=3;
    REG(TIMER+4)|=2;
}
AT(start_timer_body) static void start_timer_body(u32 ms)
{
    REG(0x20002000)|=32;
    REG(0x20003000)|=32;
    REG(0x20002068)=5;
    REG(TIMER+100)=ms*24000;
    REG(TIMER+96)=1;
    REG(TIMER+4)|=4;
}
AT(check_sample_event) void check_sample_event(u32 busy,u32 p,int32_t sample)
{
    if (busy || REG(p+28)) return;
    u32 mode=REG(p);
    if ((mode==3 && sample>500 && sample<900) ||
        ((mode==1 || mode==4) && sample>900)) {
        if (REG(p+4)==1) {
            REG(p+28)=1;
            start_timer(500);
        }
    }
}
AT(no_event) void no_event(void) {}
AT(reconnect_body) static void reconnect_body(u32 pending,u32 profile)
{
    if (!BYTE(pending)) return;
    usb_start(REG(profile));
    init_audio(BYTE(profile));
    BYTE(pending)=0;
}
AT(no_profile) void no_profile(void) {}
AT(set_profile) void set_profile(u32 control,u32 profile) { (void)control; (void)profile; }
AT(init_settings_body) static void init_settings_body(void)
{
    REG(0x20003000)|=0x08000004;
    REG(0x20002000)|=0x08000004;
    REG(0x21004000)|=0x800;
    delay_ms(1);
    REG(0x20160008)=1;
    while (REG(0x20160008)&1) {}
    (void)REG(0x20160020);
    (void)REG(0x20160024);
    REG(GP(-0x73c))=REG(0x20000000);
    REG(0x21004000)&=~0x800u;
}
AT(poll_control) void poll_control(u32 report)
{
    for (u32 i=0;i<5;i++) {
        u32 slot=GP(0x153fc)+4*(i<3 ? i : 7-i);
        if (REG(slot)==3) {
            REG(slot)=0;
            send_report(report,0);
        }
    }
}

AT(reconnect) void reconnect(u32 pending,u32 profile) { reconnect_body(pending,profile); }

AT(init_settings) void init_settings(void) { init_settings_body(); }

AT(start_timer) void start_timer(u32 ms) { start_timer_body(ms); }

extern int volume_code(int,int,int,u32,int);
extern u32 adc_port(u32,u32),adc_run(u32),disable_capture(u32);
extern void pulse_resume(u32),schedule_gain(u32),select_clock(u32);
extern void configure_tx(u32,u32,u32,u32,u32,u32),configure_rx(u32,u32,u32,u32,u32);
extern void enter_sleep(u32),leave_sleep(u32,u32);
typedef void (*set_output)(u32,u32,u32,u32);
typedef void (*set_gain)(u32,u32,u32);

static inline void notify(u32 slot)
{
    u32 fn=REG(slot);
    if (fn) ((void (*)(void))fn)();
}

/* Signed transition requests become +/-2 when acknowledged. */
AT(service_play) void service_play(u32 play,u32 levels,u32 format,u32 ops)
{
    int request=(int8_t)BYTE(play+40);
    if (request!=1 && request!=-1) return;
    if (REG(play)==2) return;
    if (REG(play)==PCM_HELD && !REG(play+44)) goto resume;
    unsigned wait=2;
    CALL(ops+32,1);
    CALL(ops+12,1);
    delay_ms(wait);
    CALL(ops+12,0);
    delay_ms(wait);
    for (unsigned ch=0;ch<2;ch++) {
        int trim=(int16_t)HALF(format+194+2*ch);
        int value=(int16_t)HALF(format+50+2*ch);
        REG(levels+36+4*ch)=volume_code(value,-30720,0,ch,trim);
    }
    ((set_output)REG(ops+20))(REG(format),BYTE(play+44),BYTE(levels+36),BYTE(levels+40));
resume:
    select_clock(REG(format));
    unsigned alternate=0;
    if (request==1) {
        alternate=REG(play+44)-1u<2;
        select_clock(REG(format));
    }
    u32 mode=REG(play+44);
    configure_tx(REG(format),REG(format+4),128,alternate,0,mode);
    configure_rx(REG(format),REG(format+4),128,0,0);
    if ((!alternate || REG(play+44)==1) && !BYTE(GP(0x15f51))) REG(0x20110058)=0;
    if ((int8_t)BYTE(play+40)!=request) {
        REG(play)=2;
        return;
    }
    CALL(ops+16,0);
    if (request==1) {
        BYTE(play+40)=2;
        REG(play)=1;
    } else {
        REG(play)=1;
        BYTE(play+40)=0xfe;
        notify(GP(-0x740));
    }
}

AT(check_play) void check_play(u32 play,u32 levels,u32 ops)
{
    if (!BYTE(levels+32)) return;
    BYTE(levels+32)=0;
    if (REG(play)==PCM_HELD) REG(play)=2;
    if (REG(play)==1) {
        u32 slot=ops+(REG(play+44) ? 28 : 24);
        unsigned dual=REG(ops+4)!=0;
        for (unsigned dac=0;dac<=dual;dac++)
            for (unsigned side=0;side<2;side++)
                ((set_gain)REG(slot))(dac,BYTE(levels+36+4*(dual ? dac : side)),side);
    }
    schedule_gain(2000);
    if (REG(play)!=1) {
        REG(0x20003000)&=~0x1000u;
        CALL(GP(-0x558),0);
    }
    notify(GP(-0x760));
}

AT(service_bus) void service_bus(u32 bus,u32 play,u32 unused,u32 profile)
{
    (void)unused;
    u32 event=REG(bus+8);
    if (event!=1 && event!=2) return;
    if (REG(play)==PCM_HELD) REG(play)=2;
    REG(bus+12)=REG(0x20002000);
    reset_play(play);
    if (REG(profile)!=3) {
        adc_port(0,0);
        adc_run(0);
        disable_capture(0);
    }
    if (event==2) REG(0x21001010)&=~1u;
    CALL(0x80080,0x4800d80c);
    enter_sleep(BYTE(bus+8));
    leave_sleep(REG(bus+12),BYTE(bus+8));
    if (event==1) {
        if (REG(bus+4)) REG(bus+4)=0;
        else pulse_resume(1);
        REG(bus+8)=3;
        BYTE(play+64)=0;
    } else {
        REG(0x21001010)|=1;
        REG(bus+8)=0;
    }
    CALL(0x80080,0x4800d818);
}
