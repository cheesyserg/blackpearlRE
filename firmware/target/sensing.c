#include "device.h"
#define CLOCK 0x20002000u
#define RESET 0x20003000u
#define PADS 0x20110000u
#define SENSE 0x21010000u
#define STATUS REG(SENSE+76)
#define BANK(i) REG(0x2012009c+4*!!(i))
#define TIMING REG(0x201200a4)
#define INPUT GP(0x153c4)
#define FLAG (1u<<23)
extern void adc_gates(u32),aux_route(u32,u32),delay_ms(u32),pad_direction(u32,u32);
extern u32 analog_gate(u32),adc_clock_gate(u32),adc_divider(const u32 *);
extern void select_pad(u32,u32),spi_clock(u32,u32,u32),spi_enable(u32,u32);
extern void spi_bit2(u32,u32),spi_bit3(u32,u32),spi_bit4(u32,u32),spi_width(u32,u32),spi_transfer_gate(u32,u32);

void adc_setup(u32,u32,u32),pad_bit9(u32,u32);
AT(pad_bit9_impl) static void pad_bit9_impl(u32 pin,u32 on)
{
    if (on) REG(PADS+4*pin)|=512;
    else REG(PADS+4*pin)&=~512u;
}
AT(pad_irq) void pad_irq(int pin,int line)
{
    REG(CLOCK)|=16;
    if (pin<32) REG(PADS+4u*pin)=224;
    if (line>=0) REG(PADS+512+4u*line)=pin|192;
    delay_ms(1);
    while (REG(PADS+552)) REG(PADS+552)=15;
    REG(PADS+544)|=1u<<(line&31);
}
AT(pad_sleep) void pad_sleep(u32 pin,u32 on)
{
    if (on) REG(0x21005000+4*pin)|=528;
    else REG(0x21005000+4*pin)&=~512u;
}
AT(spi_start_impl) static void spi_start_impl(void)
{
    select_pad(32,1); select_pad(34,1);
    spi_clock(0,1,0); spi_enable(0,1);
    spi_bit2(0,1); spi_bit3(0,1); spi_bit4(0,0);
    spi_transfer_gate(0,1); spi_width(0,1);
}
AT(sense_gates) void sense_gates(u32 on) { adc_gates(on); }
AT(sense_power) u32 sense_power(u32 on) { return analog_gate(on); }
AT(sense_bias) u32 sense_bias(u32 on)
{
    if (on) REG(0x21004000)|=8192;
    else REG(0x21004000)&=~8192u;
    return 0;
}
AT(sense_gate) u32 sense_gate(u32 on)
{
    if (on) REG(RESET)|=FLAG;
    else REG(RESET)&=~FLAG;
    return 0;
}
AT(sense_divider) int sense_divider(const u32 *d)
{
    u32 enable=(u8)d[2];
    if (!enable) { REG(CLOCK)&=~FLAG; return 0; }
    REG(CLOCK)|=FLAG;
    u32 src=d[1];
    if (src>5) return 1;
    if (src==5) return 0;
    if (src==1 && !(REG(0x21000004)&1)) {
        adc_gates(1); analog_gate(1);
        REG(0x21000004)|=1;
    }
    REG(CLOCK+116)=(((u8)d[0]-1u)<<4)|(src<<1)|enable;
    return 0;
}
AT(sense_rate) int sense_rate(u32 src,u32 rate,u32 enable)
{
    u32 d[]={rate==48000 ? 2 : rate==96000 || !rate,src,!!enable};
    return sense_divider(d);
}
AT(adc_active) u32 adc_active(void) { return (REG(RESET)&(1u<<22)) && (REG(CLOCK+112)&1); }
AT(sense_active) u32 sense_active(void) { return (REG(RESET)&FLAG) && (REG(CLOCK+116)&1); }

AT(sense_filter) void sense_filter(u32 i,u32 v)
{
    if (v) BANK(i)|=8; else BANK(i)&=~8u;
}
AT(sense_option) void sense_option(u32 i,u32 v)
{
    if (v==1) BANK(i)|=2; else BANK(i)&=~2u;
}
AT(sense_source) void sense_source(u32 i,u32 v)
{
    BANK(i)&=~0xf0u;
    BANK(i)|=v<<4;
}
AT(sense_timing) void sense_timing(const u32 *d,u32 on)
{
    TIMING|=(u32)HALF((u32)d+28)<<16;
    REG(0x201200a8)=((u32)HALF((u32)d+32)<<16)|HALF((u32)d+30);
    u32 bit=d[0] ? 4 : 1;
    u32 active=on==1 ? bit : 2*bit;
    u32 pulse=d[on==1 ? 4 : 5];
    if (pulse && on==1) TIMING&=~(bit*2);
    TIMING&=~active;
    if (pulse) TIMING|=active;
}
AT(sense_run) void sense_run(const u32 *d,u32 on)
{
    u32 channel=d[0];
    sense_filter(channel,d[2]);
    sense_option(channel,d[3]);
    sense_source(channel,d[1]);
    sense_timing(d,on==1);
    if (on==1) {
        REG(0x20120084)|=d[6] ? 256 : 0;
        delay_ticks(1000);
        BANK(channel)|=1;
    } else {
        delay_ticks(20000);
        BANK(channel)&=~1u;
    }
}
AT(setup_sense) int setup_sense(const u32 *d,u32 on)
{
    static const u32 div[]={2,1,1};
    aux_route(1,3);
    if (!sense_active()) { sense_gate(1); sense_divider(div); }
    if (!adc_active()) { adc_clock_gate(1); adc_divider(div); }
    sense_run(d,!!on);
    if (on) { delay_ms(15); REG(0x20120084)&=~256u; }
    return 0;
}
AT(adc_setup_impl) static void adc_setup_impl(u32 channel,u32 source,u32 on)
{
    u32 d[]={channel,source,1,0,1,1,1,4999|(20u<<16),244};
    if (on) {
        sense_gates(1); sense_power(1); sense_gate(1);
        REG(CLOCK)|=FLAG;
        REG(CLOCK+116)|=1;
    } else {
        REG(CLOCK)&=~FLAG;
        REG(CLOCK+116)&=~1u;
    }
    setup_sense(d,!!on);
}

AT(idle_input) void idle_input(void) {}
AT(input_timer) void input_timer(u32 channel,u32 ticks)
{
    REG(SENSE+4*channel)&=0xfffc00ff;
    REG(SENSE+4*channel)|=ticks<<8;
}
AT(resume_input) void resume_input(void)
{
    if (REG(INPUT+4)==1) {
        u32 mode=REG(INPUT);
        if (mode==1 || mode==2) {
            adc_setup(mode-1,0,1);
            pad_direction(4,1);
            pad_bit9(4,0);
        }
        if (REG(INPUT+4)==1 && REG(INPUT)==1) input_timer(0,300);
    }
    delay_ms(15);
    if (REG(INPUT)!=3) REG(0x20120084)&=~256u;
}
AT(pause_input) void pause_input(void)
{
    u32 enabled=REG(INPUT+4);
    u32 mode=REG(INPUT);
    if (!enabled || (enabled==1 && (mode==1 || mode==2))) {
        pad_direction(4,1);
        pad_bit9(4,1);
        if (enabled && mode==1) input_timer(0,100);
    }
    if (BANK(0)&1) BANK(0)&=~1u;
    if (BANK(1)&1) BANK(1)&=~1u;
}
AT(poll_input) void poll_input(u32 index,u32 out)
{
    if (index>3) return;
    u32 bit=index<2 ? 8-index : index-2;
    if (STATUS&(1u<<bit)) {
        REG(out)=REG(SENSE+80+4*bit);
        STATUS=1u<<bit;
    }
}
/* Logical keys 40..45 share two ADC ladders. Return the idle level
   outside each window, including the gaps between adjacent keys. */
AT(sample_key) int sample_key(u32 id)
{
    if (id<40 || id>45) return 1;
    u32 sample=REG(id<43 ? GP(-0x77c) : GP(-0x780));
    switch (id) {
    case 40: return (int)sample>=34;
    case 41: return sample-52>=67;
    case 42: return sample-120>=159;
    case 43: return sample-101>=93;
    case 44: return sample-195>=84;
    default: return sample-11>=89;
    }
}
AT(sense_irq) static void ack_sense(u32 bit,u32 ready)
{
    if ((STATUS&bit) && (REG(SENSE+68)&bit)) {
        if (bit==(1u<<19)) STATUS=bit;
        else STATUS&=bit;
    }
    if (STATUS&ready) STATUS&=ready;
}
AT(body3) void body3(void)
{
    ack_sense(1u<<19,128);
    ack_sense(1u<<20,256);
    ack_sense(1u<<12,1);
    ack_sense(1u<<13,2);
}

AT(adc_setup) void adc_setup(u32 channel,u32 source,u32 on) { adc_setup_impl(channel,source,on); }

AT(pad_bit9) void pad_bit9(u32 pin,u32 on) { pad_bit9_impl(pin,on); }

AT(spi_start) void spi_start(void) { spi_start_impl(); }
