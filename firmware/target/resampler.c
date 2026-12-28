#include "device.h"
extern void copy_dma(u32,u32,u32);
AT(ext_records) u32 ext_records(u32 *out)
{
    u32 p=REG(0x4c000044)+0x4000000;
    for(u32 type=1;type<=4;type++) {
        if(BYTE(p)!=type) return 0;
        out[type-1]=p+(type<=2?1:2);
        if(type!=4) p+=1+BYTE(p+1);
    }
    return 1;
}
AT(pll_wait_lock_impl) static void pll_wait_lock_impl(u32 mul)
{
    REG(0x21000004)|=1;
    REG(0x200020f0)|=2;
    while(!(REG(0x200020f4)&2)) {}
    REG(0x21001000)=(mul<<4)|3;
    while(!(REG(0x21001020)&1)) {}
}
AT(prepare_capture) void prepare_capture(u32 out,u32 bank)
{
    u32 source=bank==8?GP(-0x2850):bank==11?GP(-0x4850):bank==22?GP(-0x6850):0;
    for(u32 i=0;i<8192;i+=4) REG(out+i)=REG(source+i)<<8;
}
#define SRC(n) REG(0x20170000+(n))
static inline __attribute__((always_inline)) void clock_src(void)
{
    REG(0x20003000)|=1<<24;
    REG(0x20002000)|=1<<24;
}
AT(configure_resampler) void configure_resampler(u32 buffer,u32 rate,u32 bits)
{
    (void)bits;
    clock_src();
    SRC(8)=512;
    SRC(12)=1024;
    SRC(16)=0;
    SRC(16)=0x8000015;
    SRC(16)|=0x2000000;
    u32 ratio=0,flags=0x40000;
    switch(rate) {
    case 44100: ratio=0x786c2; break;
    case 48000: ratio=0x83126; break;
    case 96000: ratio=0x10624d; break;
    case 192000: ratio=0x20c49b; flags=0x590000; break;
    case 384000: ratio=0x418937; flags=0xad0000; break;
    }
    if(ratio) {
        SRC(0)=ratio;
        SRC(4)=0;
        SRC(16)|=flags;
    }
    copy_dma(5,buffer,0x20170020);
    SRC(20)=32;
    u32 hart;
    __asm__ volatile("csrr %0,mhartid":"=r"(hart));
    REG(0x10002000+128*hart)|=1<<23;
}
AT(configure_capture) void configure_capture(u32 buffer,u32 rate,u32 bits)
{
    clock_src();
    if(rate==44100) SRC(256)=0x1101be;
    else if(rate==48000 || rate==96000 || rate==192000) SRC(256)=0xfa000;
    SRC(260)=0;
    SRC(264)=384;
    SRC(268)=896;
    SRC(272)=0;
    SRC(272)=0x10d;
    SRC(272)|=rate==192000?0x590000:0x40000;
    if(bits==16) SRC(272)|=0x4000000;
    if(bits==24) SRC(272)|=0xe000000;
    copy_dma(6,buffer,0x20170120);
}
AT(load_resampler) void load_resampler(u32 rate,u32 bits)
{
    u32 p=GP(0x19200);
    if(rate==44100 || rate==48000 || rate==96000) prepare_capture(p,22);
    else if(rate==192000) prepare_capture(p,11);
    else if(rate==384000) prepare_capture(p,8);
    configure_resampler(p,rate,bits);
}

AT(pll_wait_lock) void pll_wait_lock(u32 mul) { pll_wait_lock_impl(mul); }
