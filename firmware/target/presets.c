#include "device.h"
extern void request_reset(void) __attribute__((noreturn));
AT(exception_handler) void exception_handler(void) { request_reset(); }

#define WAKE REG(0x21004004)
AT(wake_config) void wake_config(u32 keep0,u32 a,u32 keep1,u32 b,u32 keep2,u32 c,
    u32 keep3,u32 d,u32 keep4,u32 e,u32 keep5,u32 f,u32 keep6,u32 g)
{
    u32 v=WAKE;
    if(!keep0) v=(v&0xfcffffff)|a;
    if(!keep1) v=(v&0xffcfffff)|b;
    if(!keep2) v=(v&0xfff0ffff)|c;
    if(!keep3) v=(v&0xffff8fff)|d;
    if(!keep4) v=(v&~0x700u)|e;
    if(!keep5) v=(v&~0x30u)|f;
    if(!keep6) v=(v&~7u)|g;
    WAKE=v;
}
AT(init_aux) void init_aux(u32 index)
{
    WAKE=(WAKE&0xfff0ffff)|((index<16 ? index : 0)<<16);
}

#define EQ REG(0x20131000)
AT(eq_enable) void eq_enable(u32 mask)
{
    EQ&=65535;
    EQ|=mask<<16;
}
AT(eq_upload_impl) static void eq_upload_impl(u32 p,u32 preset)
{
    eq_enable(0);
    u32 band=p+40+200*preset;
    for(u32 channel=0;channel<2;channel++)
        for(u32 i=0;i<8;i++)
            for(u32 j=0;j<20;j+=4)
                REG(0x20130000+channel*2048+i*256+j)=REG(band+i*20+j);
    eq_enable(REG(p+4*preset));
}
AT(eq_defaults_impl) static void eq_defaults_impl(u32 p)
{
    for(u32 bank=0;bank<10;bank++) {
        REG(p+4*bank)=65535;
        for(u32 i=0;i<10;i++) {
            u32 n=bank*10+i;
            for(u32 j=0;j<20;j+=4)
                REG(p+40+20*n+j)=REG(0x4800d2c8+20*i+j);
            HALF(p+0x7f8+2*n)=HALF(0x4800d200+2*n);
            HALF(p+0x8c0+2*n)=HALF(0x4800d138+2*n);
            HALF(p+0x988+2*n)=HALF(0x4800d070+2*n);
            BYTE(p+0xa50+n)=BYTE(0x4800d00c+n);
        }
        BYTE(p+0xab4+bank)=BYTE(0x4800d000+bank);
    }
}

AT(eq_defaults) void eq_defaults(u32 p) { eq_defaults_impl(p); }

AT(eq_upload) void eq_upload(u32 p,u32 preset) { eq_upload_impl(p,preset); }
