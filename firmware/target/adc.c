#include "device.h"
#define ADC 0x20120000u
#define PORT(n) REG(ADC+4*(n))
#define CFG REG(ADC+0x10)
#define RUN REG(ADC+0x14)
#define PATH REG(ADC+0x80)
#define ROUTE REG(ADC+0x88)
#define ENABLE REG(ADC+0x94)
#define UPDATE(r,mask,value) ((r)=((r)&~(u32)(mask))|(value))

/* Preserve the Andes BFOZ encoding for reversed bit indices. The masks
   below are taken from the adjacent read/modify/write instructions. */
#define FIELD(v,a,b) ({ u32 result; \
    __asm__(".insn i 0x5b, 2, %0, %1, %2" : "=r"(result) \
            : "r"((u32)(v)),"i"(((a)<<6)|(b))); result; })

AT(adc_gates) void adc_gates(u32 on)
{
    if (on) {
        REG(0x20003000)|=1u<<27;
        REG(0x20002000)|=1u<<27;
    } else {
        REG(0x20003000)&=~(1u<<27);
        REG(0x20002000)&=~(1u<<27);
    }
}
AT(analog_gate) u32 analog_gate(u32 on)
{
    if (on) REG(0x21004000)|=4096;
    else REG(0x21004000)&=~4096u;
    return 0;
}
AT(adc_clock_gate) u32 adc_clock_gate(u32 on)
{
    if (on) REG(0x20003000)|=1u<<22;
    else REG(0x20003000)&=~(1u<<22);
    return 0;
}

AT(adc_divider) u32 adc_divider(const u32 *d)
{
    u32 divisor=(u8)d[0],enable=(u8)d[2];
    REG(0x20002000)|=1u<<22;
    u32 source=d[1];
    if (source>4) return 1;
    if (source==1 && !(REG(0x21000004)&1)) {
        adc_gates(1);
        analog_gate(1);
        REG(0x21000004)|=1;
    }
    REG(0x20002070)=((divisor-1)<<4)|(source<<1)|enable;
    return 0;
}

AT(adc_rates) u32 adc_rates(u32 unused,const u32 *rates)
{
    (void)unused;
    for (u32 i=0;i<4;i++) {
        u32 code=rates[i];
        if (code-1>3) continue;
        UPDATE(PORT(i),0xe00,code<=2 ? 0x400 : code==3 ? 0x200 : 0);
        UPDATE(PORT(i),16,code==3 ? 16 : 0);
    }
    u32 divider[3]={2,1,!!(rates[0]|rates[1]|rates[2]|rates[3])};
    adc_divider(divider);
    return 0;
}
AT(adc_port) u32 adc_port(u32 i,u32 on)
{
    UPDATE(PORT(i),1,on&1);
    return 0;
}
AT(adc_mask) u32 adc_mask(u32 i,u32 on)
{
    u32 current=(CFG>>24)&15;
    u32 bit=1u<<(i&31);
    current=on ? (current|bit)&15 : current&~bit;
    UPDATE(CFG,15u<<24,current<<24);
    return 0;
}
AT(adc_threshold) u32 adc_threshold(u32 level)
{
    if (level>63) return 1;
    UPDATE(CFG,0x3f00,FIELD(level,8,13));
    return 0;
}
AT(adc_run) u32 adc_run(u32 enable)
{
    UPDATE(RUN,1,enable&1);
    return 0;
}
AT(adc_options) u32 adc_options(const u32 *flags)
{
    UPDATE(REG(ADC+24),1,flags[0]==1);
    UPDATE(REG(ADC+24),4,flags[2]==1 ? 4 : 0);
    UPDATE(REG(ADC+24),2,flags[1]==1 ? 2 : 0);
    return 0;
}
AT(adc_route) u32 adc_route(u32 side,u32 mode,u32 enable)
{
    if (mode<=2) {
        u32 shift=1+mode+(side ? 8 : 0);
        UPDATE(ROUTE,1u<<shift,(enable&1)<<shift);
    } else if ((mode==3 && side==0) || (mode==4 && side==1)) {
        u32 bit=1u<<(25+side);
        UPDATE(ROUTE,bit,enable ? bit : 0);
    }
    return 0;
}

/* The capture event supplies exactly 29 words. Keep separate writes even
   where multiple fields of a single register change in succession. */
AT(load_capture_hw) u32 load_capture_hw(const u32 *d)
{
    adc_gates(1);
    analog_gate(1);
    adc_clock_gate(1);
    adc_rates(d[0],d+10);
    for (u32 i=0;i<4;i++) {
        PORT(i)&=~(1u<<30);
        UPDATE(PORT(i),3u<<28,1u<<28);
        PORT(i)&=~(1u<<21);
        if (d[10+i]) {
            UPDATE(PORT(i),7u<<17,FIELD(d[1+i],17,19));
            PORT(i)|=1u<<16;
            PORT(i)|=1;
            adc_mask(i,1);
        }
        UPDATE(PORT(i),0xf000,0x4000);
        PORT(i)&=~2u;
    }
    for (u32 i=0;i<4;i++) if (d[10+i]) {
        UPDATE(CFG,3u<<20,i<<20);
        break;
    }
    adc_threshold((u8)d[6]);
    UPDATE(CFG,64,FIELD(d[5],0,6));
    RUN|=4;
    RUN&=~2u;
    UPDATE(RUN,1,d[7]&1);
    adc_options(d+26);
    UPDATE(PATH,1,d[16]&1);
    UPDATE(PATH,0x70,FIELD(d[14],4,6));
    UPDATE(PATH,12,FIELD(d[15],2,3));
    UPDATE(PATH,256,FIELD((u8)d[19],0,8));
    UPDATE(PATH,0x7000,FIELD(d[17],12,14));
    UPDATE(PATH,0xc00,FIELD(d[18],10,11));
    REG(ADC+0x84)&=~128u;
    REG(ADC+0x84)|=1;
    REG(ADC+0x84)|=2;
    REG(ADC+0x84)&=~4u;
    REG(ADC+0x84)&=~48u;
    UPDATE(ROUTE,1,d[23]&1);
    adc_route(0,d[25],1);
    UPDATE(ROUTE,0xf0,FIELD(d[22],4,7));
    UPDATE(ROUTE,256,FIELD((u8)d[21],0,8));
    adc_route(1,d[24],1);
    UPDATE(ROUTE,0xf000,FIELD(d[20],12,15));
    REG(ADC+0x8c)|=1;
    ENABLE&=~(3u<<24);
    ENABLE&=~(3u<<26);
    ENABLE|=256;
    UPDATE(ENABLE,0xc00,0x800);
    ENABLE&=~0x4000u;
    ENABLE|=0x10000;
    if (d[10]) ENABLE|=1;
    if (d[11]) ENABLE|=2;
    REG(ADC+0x90)|=1;
    return 0;
}
AT(disable_capture) u32 disable_capture(u32 side)
{
    if (side==0 || side==4) {
        PATH&=~1u;
        ROUTE&=~1u;
        ENABLE&=~1u;
    }
    if (side==1 || side==4) {
        PATH&=~256u;
        ROUTE&=~256u;
        ENABLE&=~2u;
    }
    if (side==4) {
        RUN&=~1u;
        ENABLE&=~256u;
        REG(ADC+0x90)&=~1u;
        REG(ADC+0x8c)&=~1u;
    }
    return 0;
}
