#include "device.h"
void input_level(int,int,int,u32);
#define EQ(n) REG(0x20131000+(n))
#define IN(n) REG(0x20138000+(n))
extern void sense_gates(u32);
extern u32 sense_power(u32),sense_bias(u32),sense_gate(u32);
extern int sense_rate(u32,u32,u32);
AT(eq_mode) int eq_mode(u32 mode,u32 on)
{
    if(!(mode&~192u)) EQ(0)|=mode;
    if(on) EQ(0)|=32; else EQ(0)&=~32u;
    return 0;
}
AT(eq_depth) int eq_depth(u32 n)
{
    EQ(0)=(EQ(0)&~0x3f00u)|((n<64?n:63)<<8);
    return 0;
}
AT(eq_bit4) int eq_bit4(u32 mode)
{
    if(mode==16) EQ(0)|=16;
    else if(!mode) EQ(0)&=~16u;
    return 0;
}
AT(eq_gain) int eq_gain(u32 ch,int gain,u32 mute)
{
    if((u32)gain+41>63) return 1;
    u32 shift=ch?24:16;
    EQ(4)=(EQ(4)&~(63u<<shift))|((mute?0u:(u32)gain+41)<<shift);
    return 0;
}
AT(eq_source) int eq_source(u32 ch,u32 source)
{
    u32 shift=ch?4:0;
    EQ(4)=(EQ(4)&~(15u<<shift))|((source<4?1u<<source:0)<<shift);
    return 0;
}
#define SWITCH(name,reg,bit) AT(name) int name(u32 on) \
    { if(on) reg|=bit; else reg&=~(u32)bit; return 0; }
SWITCH(eq_high,EQ(28),8192)
SWITCH(eq_low,EQ(28),4096)
SWITCH(eq_join,EQ(28),16)
SWITCH(eq_b,EQ(8),2)
SWITCH(eq_a,EQ(8),1)
SWITCH(input_gate,IN(0),4)
SWITCH(input_run,IN(4),1)
AT(eq_left) int eq_left(u32 v) { EQ(28)=(EQ(28)&~12u)|((v&~12u)?0:v); return 0; }
AT(eq_right) int eq_right(u32 v) { EQ(28)=(EQ(28)&~3u)|(v<4?v:0); return 0; }
AT(eq_option) int eq_option(u32 index,u32 on)
{
    if(index<3) {
        if(on==1) EQ(12)|=1u<<index;
        else EQ(12)&=~(1u<<index);
    }
    return 0;
}
AT(input_channels) int input_channels(u32 v)
{
    u32 old=IN(0);
    if(v==0) IN(0)&=~3u;
    else if(v==3) IN(0)|=3;
    else if(v<3) IN(0)=(old&~3u)|v;
    return 0;
}
AT(input_width) int input_width(u32 v)
{
    IN(8)=(IN(8)&~0x30000u)|((v&~0x30000u)?0:v);
    return 0;
}
AT(input_field) int input_field(u32 n,u32 v)
{
    u32 r=IN(8);
    if(n<3) {
        u32 shift=10+2*n;
        r=(r&~(3u<<shift))|(v<<shift);
    }
    IN(8)=r;
    return 0;
}
AT(input_switches) int input_switches(const u32 *a,const u32 *b)
{
    for(u32 i=0;i<8;i++) {
        u32 bit=4u<<i;
        if((i<4?a[i]:b[i-4])==1) IN(8)|=bit;
        else IN(8)&=~bit;
    }
    return 0;
}
AT(eq_write) int eq_write(u32 p)
{
    for(u32 ch=0;ch<2;ch++)
        for(u32 band=0;band<8;band++)
            for(u32 j=0;j<20;j+=4)
                REG(0x20130000+2048*ch+256*band+j)=REG(p+20*band+j);
    EQ(8)|=8;
    return 0;
}
AT(input_level_impl) static void input_level_impl(int base,int low,int high,u32 ch)
{
    if(dac_level) { eq_gain(ch,0,0); return; }
    int level=(int16_t)(base+HALF(GP(0x16656))+HALF(GP(0x16018)));
    if(level>high) level=high;
    if(level<low) level=low;
    int gain=level/256;
    eq_gain(ch,gain>22?22:gain < -41?-41:gain,0);
}
AT(program_serial) int program_serial(const u32 *cfg)
{
    u32 mode=cfg[3],fmt=GP(0x15f64);
    sense_gates(1);
    sense_power(1);
    sense_bias(1);
    sense_gate(1);
    if(sense_rate(cfg[0],cfg[1],1)) return 1;
    eq_mode(192,1);
    eq_depth(((const u8*)cfg)[10]);
    eq_bit4(cfg[16]?16:0);
    if(mode==1 || mode==3) eq_source(0,0);
    if(mode==2 || mode==3) eq_source(1,1);
    if(mode>=1 && mode<=3) input_channels(mode);
    for(u32 ch=0;ch<2;ch++)
        input_level((int16_t)HALF(fmt+50),(int16_t)HALF(fmt+34),(int16_t)HALF(fmt+36),ch);
    input_switches(cfg+4,cfg+8);
    eq_high(0);
    eq_low(0);
    eq_join(mode!=3);
    eq_left(4);
    eq_right(1);
    eq_a(cfg[14]);
    eq_b(cfg[15]);
    input_gate(1);
    input_run(1);
    input_width(0x20000);
    input_field(0,3);
    IN(24)=255;
    for(u32 i=0;i<3;i++) eq_option(i,cfg[19-i]);
    eq_write(GP(-0x6a60));
    return 0;
}

AT(input_level) void input_level(int base,int low,int high,u32 ch) { input_level_impl(base,low,high,ch); }
