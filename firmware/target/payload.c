#include "device.h"
#define USB 0x200d0000u
#define SIGNED_HALF(p) ((int16_t)HALF(p))
extern void fifo_read(u32,u32,uintptr_t), ep0_command(u32), send_feedback(u32);
extern void capture_level(int,int,int,u32);

AT(volume_helper) static int attenuation(int value,int minimum,int maximum,u32 channel,int trim)
{
    (void)channel;
    if(dac_level || host_mute) return direct_code(trim);
    int adjusted=value+SIGNED_HALF(GP(0x16656))+SIGNED_HALF(GP(0x16018))+trim;
    if (adjusted>=maximum) adjusted=maximum;
    else if (adjusted<=minimum) adjusted=minimum;
    return -(adjusted/128);
}

AT(volume_code) int volume_code(int value,int minimum,int maximum,u32 channel,int trim)
{
    return attenuation(value,minimum,maximum,channel,trim);
}

AT(refresh_body) static void update_feedback(u32 ep,u32 data)
{
    u32 saved=BYTE(USB+14);
    select_endpoint(ep&255);
    if (HALF(USB+18)&1) HALF(USB+18)=(HALF(USB+18)&~15u)|8;
    else send_feedback(data);
    select_endpoint(saved);
}

AT(refresh_feedback) void refresh_feedback(u32 ep,u32 data) { update_feedback(ep,data); }

/* Called from both profiles' data stages. The RAM format record keeps
   signed USB levels, while the codec control record uses attenuation steps. */
extern int playback_rate_ok(u32,u32);
AT(pm_rate) static void change_rate(u32 play,u32 format,u32 selector,u32 hz)
{
    u32 field=format+(selector==1 ? 0 : 8);
    if (REG(field)==hz) return;
    if (selector==1 && REG(play)==PCM_HELD) REG(play)=2;
    REG(field)=hz;
    REG(selector==1 ? play+4 : GP(0x15434))=1;
}
AT(audio_payload) void audio_payload(u32 play,u32 format,u32 unused,u32 control,
                                     u32 high,u32 selector)
{
    (void)unused;
    u32 length=BYTE(USB+24);
    u32 dst=high ? GP(0x1629c) : GP(0x16038);
    if (selector==10) {
        fifo_read(0,length,REG(GP(-0x6d4)));
        REG(GP(-0x6d8))=2;
    } else {
        fifo_read(0,length,dst);
        u32 low=HALF(dst);
        if (selector==1 || selector==2) {
            u32 hz=low|((u32)BYTE(dst+2)<<16);
            if(selector==1 && (length<3 || length>4 || (length==4 && BYTE(dst+3)) ||
                              !playback_rate_ok(hz,high))) {
                REG(play+20)=0;
                ep0_command(0x60);
                return;
            }
            change_rate(play,format,selector,hz);
            if (high && selector==1)
                REG(GP(-0x710))=(u32)((float)REG(format)*1.024f*8.0f);
        } else if (selector==3 || selector==7) {
            u32 right=selector==7;
            HALF(format+0x32+right*2)=low;
            u32 code=volume_code((int16_t)low,SIGNED_HALF(format+0x22),
                SIGNED_HALF(format+0x24),right,SIGNED_HALF(format+0xc2+right*2));
            u32 field=control+0x24+right*4;
            if (!high || REG(field)!=code) {
                REG(field)=code;
                BYTE(control+0x20)=1;
            }
        } else if (selector==4) {
            HALF(format+0x30)=low;
            capture_level((int16_t)low,SIGNED_HALF(format+0x1c),
                          SIGNED_HALF(format+0x1a),REG(format+0x10));
        } else if (selector==5) HALF(format+0x36)=low;
        else if (selector==8) HALF(format+0x1e)=low;
        else if (selector==9) HALF(format+0x26)=low;
    }
    REG(play+0x14)=0;
    if (BYTE(USB+18)&1) ep0_command(BYTE(USB+18)|0x40);
    if (high && selector==1) refresh_feedback(3,GP(-0x710));
}

/* UAC1 checks the pending block before handling selectors 8 through 10.
   UAC2 gives selector 10 priority over a queued block. */
AT(vol_mute) static void receive_mute(u32 high)
{
    u32 dst=high ? GP(0x1629c) : GP(0x16038);
    if (BYTE(USB+24)==1) {
        fifo_read(0,1,dst);
        host_mute=!!BYTE(dst);
        refresh_volume();
    }
}
AT(data_dispatch) static void dispatch_data(u32 play,u32 format,u32 request,u32 ctrl,u32 high)
{
    u32 selector=REG(play+20);
    if (selector==12) {
        receive_mute(high);
        REG(play+20)=0;
        if (BYTE(USB+18)&1) ep0_command(BYTE(USB+18)|0x40);
        return;
    }
    if ((selector>=1 && selector<=5) || selector==7 || (high && selector==10)) {
        audio_payload(play,format,request,ctrl,high,selector);
        return;
    }
    if (REG(request+4)==1) {
        u32 bytes=BYTE(USB+24);
        if (!bytes) return;
        u32 scratch=high ? GP(0x1629c) : GP(0x16038);
        fifo_read(0,bytes,scratch);
        for (u32 i=0;i<bytes/4;i++) REG(REG(request+8)+4*i)=REG(scratch+4*i);
        REG(request+4)=0;
        if (BYTE(USB+18)&1) ep0_command(BYTE(USB+18)|0x40);
    } else if (!high && selector>=8 && selector<=10) {
        audio_payload(play,format,request,ctrl,0,selector);
    }
}
AT(control_a) void control_a(u32 play,u32 format,u32 request,u32 ctrl)
{
    dispatch_data(play,format,request,ctrl,0);
}
AT(control_b) void control_b(u32 play,u32 format,u32 request,u32 ctrl)
{
    dispatch_data(play,format,request,ctrl,1);
}
