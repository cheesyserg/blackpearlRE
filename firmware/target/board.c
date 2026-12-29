#include "device.h"
extern int dac_write(u32,u32,u32), dac_read(u32,u32,u8 *);
extern void delay_ms(u32);

AT(output_mode) int output_mode(u32 chip,const u32 *cfg)
{
    u32 dev=chip ? 0x33 : 0x31;
    u32 clock=cfg[0],source=cfg[1],stereo=cfg[2],mode=cfg[4];
    dac_write(dev,0xb0000,cfg[5] ? 0x1e : 6);
    u32 route=cfg[3];
    if (route<=3) dac_write(dev,0x80000,(route<<4)|(route==3));
    if (clock>1) return 1;
    dac_write(dev,0xf0010,clock ? 0x11 : 0x18);
    if (source>1) return 1;
    dac_write(dev,0x10006,clock|(source<<2));
    /* route_pair always programs 0 then 1. Finish both only after the
       second device has also had its full settling interval. */
    if (!chip) return 0;
    delay_ms(15);
    for (dev=0x31;dev<=0x33;dev+=2) {
        if (mode==0 || mode==2) {
            dac_write(dev,0xf0011,7);
            if (!stereo) dac_write(dev,0x1000d,2);
        } else if (mode==1 && !stereo) dac_write(dev,0x1000d,1);
        dac_write(dev,0x20000,1);
    }
    return 0;
}

AT(power_sequence) static void power_sequence(u32 chip,u32 mask)
{
    u32 dev=chip ? 0x33 : 0x31;
    u8 value=0;
    dac_read(dev,0xf0010,&value);
    dac_write(dev,0xf0010,value&0xfe);
    dac_read(dev,0x20000,&value);
    dac_write(dev,0x20000,value|16);
    delay_ms(10);
    dac_read(dev,0x20000,&value);
    dac_write(dev,0x20000,value|mask);
}
AT(power_down) void power_down(u32 chip) { power_sequence(chip,0x40); }
AT(deep_power_down) void deep_power_down(u32 chip) { power_sequence(chip,0xe0); }

#define PADS 0x20110000u
AT(codec_power) int codec_power(u32 on)
{
    if (on) {
        REG(0x200020f8)=0x106;
        REG(PADS+0x300)=1;
        REG(PADS+0x310)=1024;
    } else REG(PADS+0x300)=0;
    return 0;
}
AT(codec_pin35) void codec_pin35(u32 on) { REG(PADS+140)=on ? 16 : 0x210; }
AT(codec_pin34) void codec_pin34(u32 on)
{
    REG(PADS+136)=on ? 16 : 0x210;
    REG(PADS+136)|=0xc0;
}
AT(select_pad) void select_pad(u32 pin,u32 function)
{
    if (pin<40) REG(PADS+4*pin)=(REG(PADS+4*pin)&~15u)|function;
}
AT(bias_pad) void bias_pad(u32 pin,u32 mode)
{
    u32 addr=PADS+4*pin;
    u32 data=REG(addr)&~0xc0u;
    REG(addr)=data|(mode==1 ? 0xc0 : mode==2 ? 0x40 : 0);
}
AT(pad_direction) void pad_direction(u32 pin,u32 mode)
{
    u32 addr=PADS+4*pin;
    u32 data=REG(addr)&~0x30u;
    REG(addr)=data|(mode==0 ? 32 : mode==1 ? 16 : 0);
}
AT(pin_enable) void pin_enable(u32 pin,u32 on)
{
    u32 addr=0x20100000+4*pin;
    if (on) REG(addr)|=1;
    else REG(addr)&=~1u;
}
AT(read_adc) u32 read_adc(u32 channel)
{
    if (channel>3) return 0;
    u32 bit=channel<2 ? 8-channel : channel-2;
    u32 ready=1u<<bit;
    while (!(REG(0x2101004c)&ready)) {}
    REG(0x2101004c)=ready;
    return REG(0x21010050+4*bit);
}

AT(init_bus) void init_bus(u32 p)
{
    REG(p)=0;
    REG(p+8)=0;
    REG(p+12)=0;
}
AT(init_control) void init_control(u32 p)
{
    REG(p)=255;
    for (u32 i=4;i<=20;i+=4) REG(p+i)=0;
    BYTE(p+32)=0;
    REG(p+36)=0;
    REG(p+40)=0;
}
AT(activate_input) int activate_input(u32 p)
{
    REG(p)=1;
    REG(p+4)=1;
    REG(p+12)=1;
    REG(p+20)=3;
    REG(p+16)=2;
    REG(p+24)=0;
    return 1;
}

/* Sample high twice around low. Read low again on a rollover. */
AT(schedule_timer) void schedule_timer(u32 delay)
{
    const u32 timer=0x12000000;
    u32 before=REG(timer+4);
    u32 low=REG(timer);
    u32 high=REG(timer+4);
    if (before!=high) low=REG(timer);
    u32 deadline=low+delay;
    REG(timer+8)=deadline;
    REG(timer+12)=high+(deadline<low);
}

/* Eight-band template. Initialized SRAM contains a second copy of the
   coefficients and frequencies from factory.filters.other. */
AT(default_bands_body) static void default_bands_body(u32 out)
{
    REG(out)=65535;
    for (u32 i=0;i<8;i++) {
        for (u32 j=0;j<20;j+=4) REG(out+4+20*i+j)=REG(GP(-0x6b00)+20*i+j);
        HALF(out+164+2*i)=HALF(GP(-0x6b10)+2*i);
        HALF(out+180+2*i)=HALF(GP(-0x6b20)+2*i);
        HALF(out+196+2*i)=HALF(GP(-0x6c8)+2*i);
        BYTE(out+212+i)=BYTE(GP(-0x794)+i);
    }
    BYTE(out+220)=0;
}

AT(codec_status) u32 codec_status(void) { return 0; }
AT(shutdown_pair_body) static void shutdown_pair_body(u32 deep)
{
    if (deep) { deep_power_down(0); deep_power_down(1); }
    else { power_down(0); power_down(1); }
}

AT(bind_codec) void bind_codec(u32 p,u32 first,u32 second,u32 power,u32 pin35,u32 pin34,
                              u32 mode,u32 pcm,u32 dsd,u32 status,u32 shutdown,u32 filter)
{
    REG(p)=first; REG(p+4)=second;
    REG(p+8)=power; REG(p+12)=pin35; REG(p+16)=pin34;
    REG(p+20)=mode; REG(p+24)=pcm; REG(p+28)=dsd;
    REG(p+32)=status; REG(p+36)=shutdown; REG(p+40)=filter;
    ((void (*)(u32))pin34)(1);
    ((void (*)(u32))REG(p+8))(1);
    ((void (*)(u32))REG(p+12))(1);
    REG(0x20110010)=0x210;
}

extern u32 level_value(u32,u32,u32);
AT(load_levels_body) static void load_levels_body(u32 right,u32 left)
{
    REG(left)=level_value(0,1,REG(GP(-0x774)));
    REG(right)=level_value(0,3,REG(GP(-0x770)));
}

extern void input_mode(u32), input_enable(u32,u32);
extern void input_parameters(u32,u32,u32,u32,u32,u32);
AT(setup_input15) void setup_input15(void)
{
    REG(0x2011003c)=16;
    input_mode(BYTE(GP(0x15f4e)));
    input_enable(15,1);
    input_parameters(0,0,160,90,0,BYTE(GP(0x15f4e)));
    delay_ms(10);
}

AT(default_bands) void default_bands(u32 out) { default_bands_body(out); }

AT(shutdown_pair) void shutdown_pair(u32 deep) { shutdown_pair_body(deep); }

AT(load_levels) void load_levels(u32 right,u32 left) { load_levels_body(right,left); }

#define LED33 REG(0x20110084)
#define LED3 REG(0x2011000c)
#define LED5 REG(0x20110014)
#define PAD_LOW 0x10
#define PAD_HIGH  0x210
extern void rgb_write(u32,u32,u32,u32,u32);

AT(idle_audio) void idle_audio(u32 color,u32 state,u32 invert)
{
    u32 a=invert ? PAD_LOW : PAD_HIGH,b=invert ? PAD_HIGH : PAD_LOW;
    if (color>6) return;
    if (state==1) { u32 swap=a; a=b; b=swap; }
    else if (state) b=a;
    if (!color) {
        LED5=a;
        LED3=a;
        LED33=a;
        return;
    }
    u32 first=(color==1 || color==4 || color==6) ? a : b;
    u32 second=(color==2 || color==4 || color==5) ? a : b;
    if (color==5) { LED3=second; LED33=first; }
    else { LED33=first; LED3=second; }
    LED5=(color==3 || color>=5) ? a : b;
}

/* RV32 DIV by zero returns -1 and REM by zero returns its dividend. */
AT(blink_led) u32 blink_led(u32 color,int pulses,int duration,int left)
{
    if (color<6 && color!=4) {
        int period=pulses ? duration/pulses : -1;
        int phase=period ? left%period : left;
        int half=pulses ? duration/(2*pulses) : -1;
        int steady=!pulses && color>=1 && color<=3;
        if (steady || phase>half) {
            u32 red=color==5 ? 102 : (color==0 || color==2)*255;
            u32 green=(color==0 || color==1)*255;
            u32 blue=(color==0 || color==3 || color==5)*255;
            rgb_write(red,green,blue,1,255);
        } else {
            LED5=PAD_LOW;
            LED3=PAD_LOW;
            LED33=PAD_LOW;
        }
    }
    return left==0;
}

AT(process_audio) void process_audio(u32 play,u32 format,u32 event,u32 playing)
{
    (void)format;
    u32 code=BYTE(event);
    if (!code) {
        u32 mode=REG(play+44);
        if (mode>2) return;
        LED33=(playing==1 && !mode) ? PAD_LOW : PAD_HIGH;
        LED3=(playing==1 && mode) ? PAD_LOW : PAD_HIGH;
        LED5=playing==1 ? PAD_HIGH : PAD_LOW;
        return;
    }
    if (code<=9) {
        u32 color=code<=2 ? 0 : code<=5 ? 5 : code<=7 ? 2 : code==8 ? 1 : 3;
        if (blink_led(color,BYTE(GP(-0x767)),HALF(GP(-0x764)),HALF(GP(-0x766)))) {
            if (code==7 || code==8) {
                BYTE(GP(-0x767))=0;
                HALF(GP(-0x764))=100;
                HALF(GP(-0x766))=50;
                BYTE(event)=code+1;
                return;
            }
            BYTE(event)=0;
        }
    }
    if (!BYTE(event)) BYTE(GP(-0x788))=1;
}

AT(config_body) static void config_body(u32 play)
{
    (void)play;
    REG(0x20003000)|=0x08000004;
    REG(0x20002000)|=0x08000004;
    REG(0x21004000)|=0x800;
    delay_ms(1);
    REG(0x20160008)=17;
    while (REG(0x20160008)&1) {}
    for (unsigned i=0;i<2;i++) {
        (void)REG(0x20160028);
        (void)REG(0x2016002c);
    }
    REG(0x21004000)&=~0x800u;
}
AT(request_reset) __attribute__((noreturn)) void request_reset(void)
{
    REG(0x2100801c)|=1u<<31;
    REG(0x20003024)|=2;
    for (;;) {}
}
#define INPUT_STATE(name,mode) AT(name) u32 name(u32 p) { \
    REG(p)=mode; REG(p+4)=1; REG(p+12)=1; REG(p+20)=~0u; \
    REG(p+16)=2; REG(p+24)=0; return 2; }
INPUT_STATE(init_input,3)
INPUT_STATE(input_alt,4)
AT(input_clear) u32 input_clear(u32 p)
{
    REG(p)=0; REG(p+4)=0; REG(p+12)=0;
    REG(p+20)=0; REG(p+16)=0; REG(p+24)=0;
    return 2;
}

AT(configure_play) void configure_play(u32 play) { config_body(play); }

AT(pwm_pin) void pwm_pin(u32 pin,u32 on,u32 duty)
{
    REG(0x20002000)|=0x08040000;
    REG(0x20003000)|=0x08040000;
    REG(0x20110000+4*pin)=9;
    if (pin>=20 && pin<30) return;
    u32 channel=pin<20 ? pin&7 : pin<=33 ? pin&1 : pin-32;
    REG(0x20002040+4*channel)=117;
    REG(0x20100000+4*channel)=(duty<<16)|0xff00;
    pin_enable((u8)channel,on);
}
AT(rgb_body) static void rgb_body(u32 red,u32 green,u32 blue,u32 on,u32 brightness)
{
    float scale=(float)brightness/255.0f;
    pwm_pin(5,!!on,on ? (uint16_t)((int32_t)blue*scale) : 0);
    pwm_pin(3,!!on,on ? (uint16_t)((int32_t)red*scale) : 0);
    pwm_pin(33,!!on,on ? (uint16_t)((int32_t)green*scale) : 0);
}
AT(pwm7) void pwm7(u32 on)
{
    if (on) REG(0x2010001c)|=1;
    else REG(0x2010001c)&=~1u;
}
AT(input_enable) void input_enable(u32 pin,u32 on)
{
    REG(0x20003000)|=0x08040000;
    REG(0x20002000)|=0x08040000;
    REG(0x2000205c)=117;
    REG(0x20110000+4*pin)=9;
    u32 duty=BYTE(GP(-0x6988)+BYTE(GP(0x15f4b))-1);
    REG(0x2010001c)=(duty<<16)|0xfe00;
    pwm7(on);
}
/* These fields are packed in the factory RAM layout. */
typedef struct __attribute__((packed)) { uint16_t value; } PackedHalf;
typedef struct __attribute__((packed)) { u32 value; } PackedWord;
AT(control_defaults) static void control_defaults(u32 p)
{
    BYTE(p)=1;
    BYTE(p+1)=0;
    BYTE(p+2)=0;
    BYTE(p+3)=0;
    BYTE(p+4)=2;
    BYTE(p+5)=0;
    BYTE(p+6)=0;
    BYTE(p+7)=0;
    BYTE(p+8)=0;
    BYTE(p+9)=1;
    /* Byte 10 is left untouched. */
    BYTE(p+13)=0;
    BYTE(p+11)=5;
    BYTE(p+12)=1;
    BYTE(p+14)=2;
    BYTE(p+15)=1;
    BYTE(p+16)=60;
    BYTE(p+17)=0;
    BYTE(p+18)=1;
    BYTE(p+19)=0;
    REG(p+20)=REG(0x4800d900);
    BYTE(p+24)=1;
    ((volatile PackedHalf *)(p+25))->value=0;
    BYTE(p+27)=1;
    BYTE(p+28)=0;
    BYTE(p+29)=1;
    BYTE(p+30)=1;
    ((volatile PackedHalf *)(p+31))->value=0;
}

extern void init_multiplier(int,int,int,u32);
AT(port_defaults) static void port_defaults(void)
{
    u32 p=GP(0x15f64);
    REG(p)=48000;
    REG(p+8)=48000;
    HALF(p+24)=1; HALF(p+26)=0xe800; HALF(p+28)=0; HALF(p+30)=384;
    HALF(p+32)=1; HALF(p+34)=0xc400; HALF(p+36)=0; HALF(p+38)=128;
    HALF(p+40)=1; HALF(p+42)=0xd180; HALF(p+44)=0; HALF(p+46)=384;
    HALF(p+50)=0; HALF(p+52)=0; HALF(p+48)=0; HALF(p+54)=0;
    HALF(p+180)=0xe700; HALF(p+184)=0x900; HALF(p+182)=0;
    init_multiplier(0,-15360,0,GP(0x153f4));
    init_multiplier(0,(int16_t)HALF(p+34),(int16_t)HALF(p+36),GP(0x153f8));
    REG(GP(-0x710))=(u32)((float)REG(p)*1.024f*8.0f);
    REG(p+16)=0;
    REG(p+20)=0;
    HALF(p+56)=2;
    ((volatile PackedWord *)(p+58))->value=44100; ((volatile PackedWord *)(p+62))->value=44100; ((volatile PackedWord *)(p+66))->value=0;
    ((volatile PackedWord *)(p+70))->value=48000; ((volatile PackedWord *)(p+74))->value=48000; ((volatile PackedWord *)(p+78))->value=0;
    HALF(p+82)=6; /* default UAC2 playback ceiling is 192 kHz */
    for (u32 i=0;i<8;i++) {
        u32 rate=REG(0x4800d904+4*i);
        REG(p+84+i*12)=rate;
        REG(p+88+i*12)=rate;
        REG(p+92+i*12)=0;
    }
}

AT(init_ports) void init_ports(void) { port_defaults(); }
AT(rgb_write) void rgb_write(u32 r,u32 g,u32 b,u32 on,u32 level) { rgb_body(r,g,b,on,level); }

AT(default_controls) void default_controls(u32 p) { control_defaults(p); }
