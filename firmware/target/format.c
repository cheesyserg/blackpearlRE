#include "device.h"
extern int dac_write(u32,u32,u32), dac_read(u32,u32,u8 *);
static inline u32 device(u32 chip) { return chip ? 0x33 : 0x31; }

AT(pcm_format) int pcm_format(u32 chip,const u32 *cfg)
{
    static const u32 rates[] __attribute__((section(".format_data"))) =
        {32000,44100,48000,88200,96000,176400,192000,352800,384000};
    u32 dev=device(chip), rate=cfg[4], width=cfg[2], mode=cfg[3];
    if (rate>10) return 1;
    if (rate>8) rate-=2;
    dac_write(dev,0x1000b,rate);
    if (mode<=2) dac_write(dev,0x1000c,2-mode);
    if (cfg[0]>1 || width>1) return 1;
    u32 n=rates[rate]*(32u<<width)/100;
    u32 d=cfg[0] ? 225792 : 245760;
    /* Preserve the stock stop condition, including its equal-ratio case. */
    for (u32 f=2; n>f || d>f;) {
        if (n%f || d%f) ++f;
        else { n/=f; d/=f; }
    }
    dac_write(dev,0x40010,n&255);
    dac_write(dev,0x40011,(n>>8)&255);
    dac_write(dev,0x40012,d&255);
    dac_write(dev,0x40013,(d>>8)&255);
    dac_write(dev,0x40014,(16u<<width)-1);
    dac_write(dev,0x40015,0);
    dac_write(dev,0x40016,(32u<<width)-1);
    dac_write(dev,0x40017,0);
    if (cfg[1]>1) return 1;
    dac_write(dev,0x40018,cfg[1] ? 12 : 28);
    dac_write(dev,0x40019,cfg[5] ? 8 : 10);
    dac_write(dev,0x50000,0);
    dac_write(dev,0x50001,0);
    if (mode>2) return 1;
    dac_write(dev,0x5000a,5+mode);
    dac_write(dev,0x5000b,13+mode);
    u8 old=0;
    dac_read(dev,0x90000,&old);
    u32 filter=playback_option(0);
    if (filter<=4)
        dac_write(dev,0x90000,(old&31)|(filter==4 ? 32 : filter<<6));
    dac_write(dev,0x90003,0xa0);
    dac_write(dev,0x90004,0);
    return 0;
}

AT(dsd_format) int dsd_format(u32 chip,u32 mode,u32 code)
{
    u32 dev=device(chip);
    dac_write(dev,0x70002,0xe0);
    if (mode>1) return 1;
    dac_write(dev,0x70003,mode ? 0 : 4);
    if (code>3) return 1;
    dac_write(dev,0x70004,code==0 ? 0x13 : code==1 ? 0x17 : 0x1b);
    return 0;
}

AT(filter_load) int filter_load(u32 chip)
{
    /* Four banks, six writes each. Leave the two intervening bytes alone. */
    static const u8 tail[4][2] __attribute__((section(".filter_data"))) =
        {{9,251},{147,253},{124,253},{65,254}};
    u32 dev=device(chip);
    for (u32 i=0;i<4;i++) {
        u32 reg=0x180009+16*i;
        dac_write(dev,reg,47);
        dac_write(dev,reg+1,180);
        dac_write(dev,reg+2,37);
        dac_write(dev,reg+3,128);
        dac_write(dev,reg+6,tail[i][0]);
        dac_write(dev,reg+7,tail[i][1]);
    }
    return 0;
}

AT(dsd_setup) int dsd_setup(u32 chip)
{
    dac_write(device(chip),0x70006,chip ? 0xc7 : 0xc5);
    return 0;
}
AT(output_setup) int output_setup(u32 chip)
{
    u32 value=chip ? 15 : 7;
    dac_write(device(chip),0x5000a,value);
    dac_write(device(chip),0x5000b,value);
    return 0;
}

AT(gain_write) static int gain_write(u32 chip,u32 value,u32 reg)
{
    dac_write(device(chip),reg,value);
    return 0;
}
AT(pcm_a) int pcm_a(u32 chip,u32 v) { return gain_write(chip,v,0x90001); }
AT(pcm_b) int pcm_b(u32 chip,u32 v) { return gain_write(chip,v,0x90002); }
AT(dsd_a) int dsd_a(u32 chip,u32 v) { return gain_write(chip,v,0x70000); }
AT(dsd_b) int dsd_b(u32 chip,u32 v) { return gain_write(chip,v,0x70001); }
AT(pcm_gain) int pcm_gain(u32 chip,u32 v) { return pcm_a(chip,v) || pcm_b(chip,v); }
AT(dsd_gain) int dsd_gain(u32 chip,u32 v) { return dsd_a(chip,v) || dsd_b(chip,v); }

AT(pcm_finish) int pcm_finish(u32 chip,u32 alternate)
{
    u32 dev=device(chip);
    dac_write(dev,0x10010,0x99);
    dac_write(dev,alternate ? 0xc0001 : 0xc0056,alternate ? 1 : 0x2f);
    dac_write(dev,0x10010,0);
    return 0;
}

/* Runtime gain callbacks use 0xff for values above the normal 0..119 range. */
AT(set_pcm_gain) int set_pcm_gain(u32 chip,u32 value,u32 second)
{
    if (value>119) value=255;
    return second ? pcm_b(chip,value) : pcm_a(chip,value);
}
AT(set_dsd_gain) int set_dsd_gain(u32 chip,u32 value,u32 second)
{
    if (value>119) value=255;
    return second ? dsd_b(chip,value) : dsd_a(chip,value);
}

AT(change_filter) int change_filter(u32 chip,u32 filter)
{
    extern void delay_ms(u32);
    u32 dev=device(chip);
    u8 v=0;
    dac_read(dev,0x90003,&v);
    dac_write(dev,0x90003,v&0xef);
    dac_write(dev,0x90003,v|0x20);
    dac_read(dev,0x90003,&v);
    dac_write(dev,0x90003,v|3);
    delay_ms(150);
    dac_write(dev,0x90003,v&0x3f);
    dac_read(dev,0x90000,&v);
    if (filter<=4)
        dac_write(dev,0x90000,(v&31)|(filter==4 ? 32 : filter<<6));
    dac_write(dev,0x90003,0xa0);
    return 0;
}
