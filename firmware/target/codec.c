#include "device.h"

/* The controller uses different command flags on I2C1. Keep the original
   blocking completion protocol and acknowledge only the bit we waited for. */
static inline u32 base(u32 port) { return 0x20070000u+(port<<16); }

AT(i2c_clock) void i2c_clock(u32 port,u32 source)
{
    if (port>1) return;
    u32 gate=0x1000u<<port, mux=0x20002028+4*port;
    REG(0x20002000)|=gate;
    REG(0x20003000)|=gate;
    REG(mux)&=~3u;
    REG(mux)=source;
}

AT(i2c_rate) void i2c_rate(u32 port,u32 clock,u32 rate)
{
    if (port<=1) {
        u32 divisor=rate ? (clock>>1)/rate : ~0u;
        REG(base(port))=0x10000|(divisor<<8);
    }
}

AT(pad_config) static void configure_pads(void)
{
    extern void select_pad(u32,u32), bias_pad(u32,u32);
    select_pad(6,4);
    select_pad(7,4);
    bias_pad(6,1);
    bias_pad(7,1);
}

AT(i2c_prepare) void i2c_prepare(void)
{
    REG(0x20003000)&=~0x1000u;
    configure_pads();
    i2c_clock(0,1);
    i2c_rate(0,24000000,100000);
}

AT(bus_command) static int command(u32 port,u32 word,u32 done)
{
    if (port>1) return -1;
    u32 address=base(port);
    REG(address+4)=word;
    while (!(REG(address+12)&done)) {}
    REG(address+12)=done;
    return 0;
}

AT(i2c_byte) int i2c_byte(u32 port,u32 byte)
{
    return command(port,byte|(port ? 0 : 0x100),2);
}
AT(i2c_data) u32 i2c_data(u32 port)
{
    return port<=1 ? REG(base(port)+20)&255 : 0;
}
AT(i2c_start) int i2c_start(u32 port,u32 dev)
{
    return command(port,(port ? 0x1000 : 0x1100)|(dev<<1),2);
}
AT(i2c_read) int i2c_read(u32 port,u32 dev,u32 flags)
{
    return command(port,(port ? 0x3001 : 0x1001)|(dev<<1)|(flags<<8),2);
}
AT(i2c_send) int i2c_send(u32 port,const u8 *bytes,u32 length)
{
    while (length--) if (i2c_byte(port,*bytes++)) return -1;
    return 0;
}
AT(i2c_receive) int i2c_receive(u32 port,u32 flags)
{
    return command(port,flags<<8,2);
}
AT(i2c_stop) int i2c_stop(u32 port) { return command(port,0x21ff,1); }

/* Executable SRAM address zero is the write entry used by the flash code. */
AT(packet) static void send_packet(u32 dev,u32 reg,u32 value,u32 count)
{
    u8 packet[]={reg>>16,reg>>8,reg,1,value};
    i2c_start(0,(uint16_t)dev);
    i2c_send(0,packet,count);
}

AT(dac_write) int dac_write(u32 dev,u32 reg,u32 value)
{
    i2c_prepare();
    send_packet(dev,reg,value,5);
    return i2c_stop(0);
}
AT(dac_read) int dac_read(u32 dev,u32 reg,u8 *dest)
{
    i2c_prepare();
    if (!dest) return 0;
    dev=(uint16_t)dev;
    send_packet(dev,reg,0,4);
    i2c_stop(0);
    i2c_read(0,dev,0);
    i2c_receive(0,1);
    *dest=i2c_data(0);
    return i2c_stop(0);
}

AT(dac_clock) int dac_clock(u32 chip,const u32 *cfg)
{
    u32 dev=chip ? 0x33 : 0x31;
    u32 mode=cfg[0], source=cfg[1];
    if (mode>1) return 1;
    dac_write(dev,0x20052,4);
    if (!mode) dac_write(dev,0xf0000,255);
    dac_write(dev,0xf0010,0xe7);
    dac_write(dev,0x20000,mode ? 0xf2 : 0xf6);
    if (mode) {
        u32 profile=cfg[2];
        if (!((profile==1 && source<=1) || (profile==2 && source==1) ||
              (profile==3 && source==0))) return 1;
        dac_write(dev,0x40002,3);
        dac_write(dev,0x30005,source ? 0x49 : profile==3 ? 0x44 : 0x40);
        /* The alternate source path really does use the longer address. */
        dac_write(dev,source && profile==1 ? 0x300023 : 0x30002,0);
        dac_write(dev,0x30003,profile==3 ? 0xf7 : 0);
        dac_write(dev,0x30004,source ? 0x80 : profile==3 ? 6 : 0);
        dac_write(dev,0x3001b,1);
        dac_write(dev,0x30008,!source && profile==1 ? 8 : 10);
        dac_write(dev,0x3000a,profile==1 ? (source ? 0x78 : 0x83) : 0x76);
        dac_write(dev,0xf0010,0xe1);
        dac_write(dev,0x30001,1);
    }
    dac_write(dev,0x10006,source ? 4 : 0);
    extern void delay_ms(u32);
    if (chip) delay_ms(15); /* Both clocks settle together. */
    return 0;
}

extern int pcm_format(u32,const u32 *), pcm_gain(u32,u32), filter_load(u32);
extern int output_mode(u32,const u32 *);
extern int output_setup(u32), pcm_finish(u32,u32);
extern int dsd_setup(u32), dsd_format(u32,u32,u32), dsd_gain(u32,u32);

AT(codec_helpers) static void start_pair(void)
{
    const u32 clock[]={1,0,1};
    dac_clock(0,clock);
    dac_clock(1,clock);
}

AT(codec_helpers) static void route_pair(u32 dsd)
{
    u32 route=BYTE(GP(0x1541c)) ? 3 : 1;
    const u32 cfg[]={1,0,1,route,dsd,!!playback_option(1)};
    output_mode(0,cfg);
    output_mode(1,cfg);
}

extern void dre_after_pcm(void),dre_suspend(void);

AT(pcm_init) void pcm_init(u32 hz,u32 left,u32 right)
{
    start_pair();
    /* Unrecognized rates leave an unwritten stack slot in the original.
       Use the 48 kHz code as a deterministic fallback. */
    u32 code=2;
    if (hz==44100) code=1;
    if (hz==88200) code=3;
    if (hz==96000) code=4;
    if (hz==176400) code=5;
    if (hz==192000) code=6;
    if (hz==352800 || hz==705600) code=7;
    if (hz==384000 || hz==768000) code=8;
    const u32 cfg[]={0,1,1,2,code,0};
    pcm_format(0,cfg);
    pcm_format(1,cfg);
    pcm_gain(0,left);
    pcm_gain(1,right);
    filter_load(0);
    filter_load(1);
    output_setup(0);
    output_setup(1);
    route_pair(0);
    pcm_finish(0,0);
    pcm_finish(1,0);
    dre_after_pcm();
    extern void effects_restart(void);
    effects_restart();
}

AT(dsd_init) void dsd_init(u32 hz,u32 mode,u32 left,u32 right)
{
    start_pair();
    dre_suspend();
    u32 extra=mode==2;
    u32 code=hz==176400 ? extra : hz==352800 ? 1+extra : hz==705600 ? 2+extra : 0;
    dsd_setup(0);
    dsd_setup(1);
    output_setup(0);
    output_setup(1);
    dsd_format(0,1,code);
    dsd_format(1,1,code);
    dsd_gain(0,left);
    dsd_gain(1,right);
    route_pair(1);
}

AT(dac_init) void dac_init(u32 hz,u32 mode,u32 left,u32 right)
{
    if (!mode) pcm_init(hz,left,right);
    else if (mode<=2) dsd_init(hz,mode,left,right);
}
