#include "device.h"

/* Polling observes both streams before requesting a bus transition. */
AT(pm_sync) static void check_idle(u32 play,u32 capture,u32 bus)
{
    if (REG(play)==1 || REG(play)==PCM_HELD || REG(capture+12)==5) return;
    if (BYTE(GP(0x15f40))) BYTE(play+64)=0;
    else if (BYTE(play+64)>3) {
        BYTE(play+64)=0;
        REG(bus+8)=2;
    }
}

AT(sync_streams) void sync_streams(u32 play,u32 capture,u32 bus,u32 settings,u32 trim)
{
    (void)settings;
    (void)trim;
    check_idle(play,capture,bus);
}

AT(pm_idle) static void output_idle(u32 play)
{
    if (REG(play+56)!=2) return;
    idle_pcm(play);
    REG(play+56)=3;
    if (REG(play+44)!=2) REG(play+44)=0;
    BYTE(play+40)=0;
    REG(play+48)=0;
    REG(play+60)=0;
}

AT(check_output) void check_output(u32 play) { output_idle(play); }

/* Clear the pending word after callback return, including a null callback. */
AT(event_dispatch) static void dispatch_pending(u32 stream,u32 offset,u32 slot)
{
    if (REG(stream+offset)) {
        u32 callback=REG(slot);
        if (callback) ((void (*)(u32))callback)(stream);
        REG(stream+offset)=0;
    }
}
AT(capture_event4) void capture_event4(u32 p) { dispatch_pending(p,4,GP(-0x758)); }
AT(capture_event8) void capture_event8(u32 p) { dispatch_pending(p,8,GP(-0x75c)); }
AT(play_event4) void play_event4(u32 p) { dispatch_pending(p,4,GP(-0x750)); }
AT(play_event8) void play_event8(u32 p) { dispatch_pending(p,8,GP(-0x754)); }
