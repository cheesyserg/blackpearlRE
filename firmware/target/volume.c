#include "device.h"

#define FMT GP(0x15f64)
#define CFG GP(0x1664c)
#define FIELD(n) ((int16_t)HALF(FMT+(n)))
extern void send_block(u32,u32,u32);

/* This initialized SRAM is copied at boot. A mute is session-only. */
volatile u8 dac_level __attribute__((section(".vol_state")))=0;
volatile u8 host_mute __attribute__((section(".vol_state")))=0;

AT(vol_refresh) void refresh_volume(void)
{
    set_levels(0,1);
}

static volatile u8 level_override __attribute__((section(".preview_state")))=0;
AT(level_live) int live_level(void)
{
    return level_override ? level_override : dac_level;
}
AT(level_preview) void preview_level(u32 value)
{
    if(dac_level && value<=120) {
        value++;
        level_override=value==dac_level ? 0 : value;
        u32 pending=GP(0x15410);
        u8 previous=BYTE(pending);
        refresh_volume();
        if(previous!=1) BYTE(pending)=2; /* Don't schedule a board write. */
    }
}

/* The runtime driver uses 0xff at the bottom step. Use the same code
   at startup. Each converter retains its own trim in either stream mode. */
AT(vol_code) int direct_code(int trim)
{
    int steps=live_level()-1;
    if(steps>=120) return 255;
    steps-=trim/128;
    return steps>=120 || host_mute ? 255 : steps<0 ? 0 : steps;
}

AT(vol_step) void volume_step(int direction)
{
    int next=live_level()-direction;
    if(next>=1 && next<=121) {
        level_override=0;
        dac_level=next;
        refresh_volume();
    }
}

/* Limit the linked offset to avoid raising either channel on relink. */
AT(vol_relink) static void link_host(int bias,int offset,int louder)
{
    int limit=-(live_level()-1)*128-louder-bias;
    if(offset>limit) HALF(CFG+10)=limit;
    level_override=0;
    dac_level=0;
}
/* Begin at -50 dB or the quieter linked level, whichever is lower. */
AT(vol_switch) static void select_volume(u32 on)
{
    if(on==!!dac_level) return;
    int l=FIELD(50),r=FIELD(52),bias=FIELD(180);
    int offset=(int16_t)HALF(CFG+10);
    if(on) {
        int level=(l<r?l:r)+bias+offset;
        int steps=(-level+127)/128;
        dac_level=1+(steps>120 ? 120 : steps<100 ? 100 : steps);
    } else {
        link_host(bias,offset,l>r?l:r);
    }
    refresh_volume();
}

/* A distinct, negotiated HID command prevents a legacy offset write
   from turning into an absolute hardware level. */
AT(vol_read) static void read_volume(u32 packet,u32 p,u32 sub)
{
    BYTE(p+4)=sub ? (dac_level ? dac_level-1 : 100) : !!dac_level;
    REG(p+52)=VOL_TAG;
    send_block(packet,p,64);
}
AT(vol_report) void volume_report(u32 packet,u32 p,u32 direction)
{
    u32 sub=BYTE(p+5),v=BYTE(p+4);
    if(REG(p+48)!=VOL_TAG || sub>1) return;
    if(direction==128) {
        read_volume(packet,p,sub);
    } else if(direction==1) {
        if(!sub && v<=1) select_volume(v);
        if(sub && dac_level && v<=120) {
            level_override=0;
            dac_level=v+1;
            refresh_volume();
        }
    }
}
