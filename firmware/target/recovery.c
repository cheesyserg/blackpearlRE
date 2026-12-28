/* Temporary HID-only updater connection. USB IRQs run throughout this
   mode. Skip the DSP settings, audio streaming and normal application loop. */
#include "device.h"
#define PAD15 REG(0x2011003c)
#define PLAY_RELEASED (REG(0x20110110)&(1u<<15))
#define REPORT GP(-0x6d8)
extern void delay_ms(u32),usb_start(u32);
extern void request_reset(void) __attribute__((noreturn));

/* Pack the two 10-bit ADC channels and the active-low Play contact.
   This snapshot lasts for the current connection only. */
static volatile u32 samples[3] __attribute__((section(".vip_ram"),aligned(4)));
AT(recovery_key) static u32 buttons(void)
{
    return (REG(0x21010050)&1023) | ((REG(0x21010054)&1023)<<10)
           | ((!PLAY_RELEASED)<<20);
}

AT(key_report) void key_report(u32 packet,u32 p)
{
    extern void send_block(u32,u32,u32);
    REG(p+4)=0x0d59454b;
    REG(p+8)=samples[0];
    REG(p+12)=samples[1];
    REG(p+16)=samples[2];
    REG(p+20)=buttons();
    send_block(packet,p,64);
}

AT(recovery_identity) static void identity(void)
{
    static const char name[] __attribute__((section(".recovery_name")))="Black Pearl Recovery";
    u32 product=GP(-0x6928),serial=GP(-0x696c);
    HALF(serial+30)='R';
    HALF(serial)=0x0320;
    for(u32 i=0;i<sizeof(name)-1;i++) HALF(product+2+2*i)=name[i];
    HALF(product)=0x0300+2*sizeof(name);
    REG(GP(-0x68a0))=0x04090304;
}

AT(recovery_attach) static void attach_recovery(void)
{
    REG(GP(-0x78c))=0;
    REG(GP(0x153c4))=REG(GP(0x153c8))=REG(GP(0x153dc))=0;
    REG(GP(0x1547c))=REG(GP(0x153e8))=0;
    REG(GP(0x153e4))=REG(REPORT)=0;
    identity();
    usb_start(0);
}

/* EP5 already handles the updater reset directly in receive5. Preserve
   the other two routes (vendor request and HID SET_REPORT on EP0). */
AT(recovery_run) static __attribute__((noreturn)) void updater(void)
{
    attach_recovery();
    for(;;){
        if(REG(GP(0x153e4))==1) break;
        if(REG(REPORT)==2){
            u32 p=REG(REPORT+4);
            if(BYTE(p)==0x4b && BYTE(p+1)==1 && BYTE(p+2)==255) break;
        }
    }
    delay_ticks(10);
    request_reset();
}

/* Wait only for stable overlapping samples, never for button release.
   Id 43 is local volume up. Ignore transient readings on power-up. */
AT(key_match) static int match(void)
{
    u32 hits=0;
    for(u32 i=0;i<24;i++){
        u32 v=buttons();
        samples[1]=v;
        samples[2]=i+1;
        if(!(v>>20)) return 0;
        u32 adc=(v>>10)&1023;
        hits=adc-101<93 ? hits+1 : 0;
        if(hits==3) return 1;
        delay_ms(4);
    }
    return 0;
}

AT(recovery_check) void check_recovery(void)
{
    u32 old=PAD15;
    PAD15=0xe0;
    delay_ms(3);
    samples[0]=buttons();
    if(match()){
        extern int codec_power(u32);
        codec_power(0);
        updater();
    }
    PAD15=old;
}
