#include "device.h"

#define PLL REG(0x21001010)
#define TRIM REG(0x21000010)
#define FIRST REG(0x20008004)
#define LAST REG(0x20008008)
#define PORT(n) (0x20140000u+((n)<<16))
#define UPDATE(r,mask,value) ((r)=((r)&~(u32)(mask))|(value))
extern void delay_ms(u32),select_pad(u32,u32),bias_pad(u32,u32),port_gate(u32,u32,u32);
extern int port_off(u32);
extern double count_to_double(u32),multiply_double(double,double);
extern u32 double_to_count(double);

AT(trim_code) static void set_trim(u32 code)
{
    UPDATE(TRIM,0xf0000,(code&15)<<16);
}
AT(calibration) static void calibrate(double ratio)
{
    u32 phase=0;
    for (u32 code=0;code<16;code++) {
        set_trim(code);
        delay_ms(1);
        PLL|=1;
        REG(0x20002000)|=32;
        REG(0x20003000)|=32;
        REG(0x20002060)=5;
        REG(0x20002064)=11;
        delay_ms(2);
        REG(0x20010020)=3;
        REG(0x20010040)=3;
        delay_ticks(130);
        u32 reference=REG(0x20010028),measured=REG(0x20010048);
        double expected=multiply_double(count_to_double(reference),ratio);
        if (measured>=double_to_count(multiply_double(expected,0.9958339929580688)) &&
            measured<=double_to_count(multiply_double(expected,1.0041660070419312))) {
            if (!phase) { FIRST=code; phase=1; }
        } else if (phase==1) { LAST=code-1; phase=2; }
        PLL&=~1u;
        delay_ticks(60);
        REG(0x20010020)=0;
        REG(0x20010040)=0;
        REG(0x20002000)&=~32u;
        REG(0x20003000)&=~32u;
    }
    int last=LAST&255,first=FIRST&255;
    set_trim(FIRST+(last-first)/2);
}
AT(level_value) u32 level_value(u32 unused,u32 profile,u32 trim)
{
    (void)unused;
    static const u32 div[]={6,4,5,3};
    static const u32 fraction[]={0x24dd3,0x18937,0xa511a,0xc3611};
    static const double ratio[]={3.072000026702881,2.0480000972747803,
                                 2.8224000930786133,1.881600022315979};
    if (profile>3) profile=1;
    UPDATE(PLL,0x1f00,0x200);
    UPDATE(PLL,0x1f0000,div[profile]<<16);
    REG(0x21001014)=fraction[profile];
    UPDATE(PLL,12,4);
    UPDATE(PLL,0xf0,0x40);
    PLL|=2;
    if (trim==~0u) calibrate(ratio[profile]);
    else set_trim(trim);
    FIRST=0;
    LAST=0;
    UPDATE(PLL,0xf0,0x10);
    PLL|=1;
    return (TRIM>>16)&15;
}
AT(select_clock) void select_clock(u32 hz)
{
    if (hz%44100) level_value(0,1,REG(GP(-0x774)));
    else level_value(0,3,REG(GP(-0x770)));
}

AT(port_on) int port_on(u32 port)
{
    if (port<2) {
        u32 mask=0x4000u<<port;
        REG(0x20003000)|=mask;
        REG(0x20002000)|=mask;
    }
    return 0;
}
int serial_divider(u32,u32,u32,u32,u32 *);
AT(serial_divider_impl) static int serial_divider_impl(u32 source,u32 rate,u32 channels,u32 bits,u32 *out)
{
    u32 target=rate*(channels+(channels&1))*bits;
    if (source<target) { *out=0; return 1; }
    /* Retain the RV32 zero-divisor result of DIVU plus nonzero REMU. */
    *out=target ? source/target+!!(source%target) : ~0u+!!source;
    return 0;
}
AT(write_divider) int write_divider(u32 port,const u32 *config)
{
    if (config[0]>255) return 1;
    REG(0x20002078+4*port)=((config[0]-1)<<4)|config[1];
    return 0;
}
AT(port_pads) void port_pads(const u32 *pins)
{
    for (u32 i=0;i<4;i++) select_pad(pins[i],6);
}
AT(port_format) void port_format(u32 port,const u32 *f)
{
    REG(PORT(port))=0x08080000|f[0]|f[1]|f[2]|f[3]|f[4]|f[5]|f[6];
}
AT(port_flags) void port_flags(u32 port,const u32 *f)
{
    REG(PORT(port)+8)=f[0]|f[1]|f[2]|f[3]|f[4]|f[5]|f[6]|f[7];
}
AT(port_route) void port_route(u32 port,const u32 *f)
{
    REG(PORT(port)+12)=f[0]|f[1]<<1|f[2]<<2|f[3]<<4|f[4]<<5|f[5]<<6;
}
AT(open_port) int open_port(u32 port,const u32 *format,const u32 *pads,const u32 *flags,const u32 *route)
{
    if (port>1) return 1;
    port_on(port);
    port_pads(pads);
    port_format(port,format);
    port_flags(port,flags);
    port_route(port,route);
    return 0;
}
AT(port_setup) static void finish_port(u32 port,u32 format,u32 block)
{
    static const u32 pins[2][4]={{0,1,2,2},{40,40,22,40}};
    static const u32 flags[8]={0,0,4,0,0,0,0x300,0x30000};
    static const u32 route[2][6]={{0,1,1,0,0,0},{0}};
    u32 fields[7]={format,block,16,0,0,0,0};
    open_port(port,fields,pins[port],flags,route[port]);
    port_gate(port,1,1);
    if (!port) UPDATE(REG(PORT(0)+8),0x30000,0x10000);
}
AT(configure_tx) void configure_tx(u32 rate,u32 bits,u32 block,u32 special,u32 alternate,u32 mode)
{
    port_off(0);
    port_on(0);
    for (u32 i=0;i<3;i++) bias_pad(i,2);
    u32 id=REG(0x20000000)&~0x10000u;
    if (id==0x49004480 || id==0x49004080) {
        if (rate>384000) return;
    } else if (id==0x49104480) {
        if (rate>768000) return;
    } else if (id!=0x49204480) return;

    u32 divider[2]={0,alternate ? 4 : 3};
    if (block!=128) {
        divider[1]=1;
        serial_divider(24000000,48000,2,32,divider);
    } else if (!special) {
        serial_divider(rate%44100 ? 49152000 : 45158400,rate,2,32,divider);
    } else if (mode==1 || mode==2)
        serial_divider(45158400,mode==1 ? rate/2 : rate,2,16,divider);
    write_divider(0,divider);
    u32 fmt=0x104|(bits==24 ? 0x2800 : bits==32 ? 0xc00 : 0);
    if (special) fmt=0xc00|(mode==1 ? 0x800204 : mode==2 ? 0xc00304 : 0);
    finish_port(0,fmt,block);
}
AT(configure_rx) void configure_rx(u32 rate,u32 bits,u32 block,u32 unused,u32 alternate)
{
    (void)bits; (void)unused; (void)alternate;
    port_off(1);
    port_on(1);
    u32 divider[2]={0,3};
    if (block==128) serial_divider(rate%44100 ? 49152000 : 45158400,2*rate,2,32,divider);
    else {
        divider[1]=1;
        serial_divider(24000000,48000,2,32,divider);
    }
    write_divider(1,divider);
    finish_port(1,0xc02,block);
}

AT(serial_divider) int serial_divider(u32 source,u32 rate,u32 channels,u32 bits,u32 *out) { return serial_divider_impl(source,rate,channels,bits,out); }
