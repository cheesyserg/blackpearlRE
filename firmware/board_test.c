#include "board.h"
#include <assert.h>
#include <stdio.h>

static uint32_t regs[0x160000/4], analog[0x11000/4];
static volatile uint32_t *map(uint32_t addr)
{
    assert(!(addr & 3));
    if (addr >= 0x21000000 && addr < 0x21011000) return &analog[(addr-0x21000000)/4];
    assert(addr >= 0x20000000 && addr < 0x20160000);
    return &regs[(addr-0x20000000)/4];
}
static uint16_t read16(uint32_t addr)
{
    return *map(addr & ~3u) >> ((addr & 2)*8);
}
static uint16_t packet;
static void fifo(uint32_t addr,uint16_t word)
{
    assert(addr == 0x200d0038);
    packet = word;
}
static unsigned scans;
static void wait_ms(unsigned n) { (void)n; }
static void wait_us(unsigned n)
{
    if (n != 130) return;
    unsigned trim = (*map(0x21000010)>>16)&15;
    *map(0x20010028) = 1000;
    *map(0x20010048) = trim >= 4 && trim <= 10 ? 2048 : 1800;
    ++scans;
}
static void write_dac(uint8_t d,const uint8_t p[5]) { assert((d==49 || d==51) && p[3]==1); }
static uint8_t read_dac(uint8_t d,uint32_t r) { (void)d; (void)r; return 0; }
int main(void)
{
    Board board = {map,fifo,wait_ms,-1,9,wait_us,read16};
    Panel panel;
    Keys keys = {0};
    AudioHooks hooks;
    board_init(&board,&panel);
    bind_board(&board,&keys,&hooks);
    assert(!key_low(&board,&panel,40));
    *map(0x20110110) = 1<<15;
    assert(!key_low(&board,&panel,15));
    *map(0x20110110) = 0;
    assert(key_low(&board,&panel,15));
    for (int n=0; n<1024; ++n) {
        *map(0x2101004c) = 1;
        *map(0x21010050) = n;
        sample_keys(&board,&panel);
        *map(0x2101004c) = 2;
        *map(0x21010054) = n;
        sample_keys(&board,&panel);
        unsigned a = n<34 ? 40 : n>=52 && n<119 ? 41 : n>=120 && n<279 ? 42 : 0;
        unsigned b = n>=11 && n<100 ? 45 : n>=101 && n<194 ? 43 : n>=195 && n<279 ? 44 : 0;
        for (unsigned k=40; k<46; ++k)
            assert(key_low(&board,&panel,k) == (k==a || k==b));
    }
    key_event(&keys,41,true,1);
    assert(packet == 0x0103 && (*map(0x200d000c)>>16)==6);
    key_event(&keys,41,false,1);
    *map(0x200d0000) = 1<<22;
    hid_interrupt(&board,&keys);
    poll_releases(&keys);
    assert(packet == 3);
    for (unsigned state=0; state<=2; ++state)
        for (unsigned mode=0; mode<=2; ++mode) {
            panel_led(&board,&panel,true,state,mode);
            assert((*map(0x20110014)==16) == (state!=1));
            assert((*map(0x20110084)==16) == (state==1 && !mode));
            assert((*map(0x2011000c)==16) == (state==1 && mode!=0));
        }
    panel.effect=7;
    panel_led(&board,&panel,false,1,0);
    assert(*map(0x20110014)==0x210 && *map(0x2011000c)==0x210 && *map(0x20110084)==0x210);
    assert(panel.effect==7);
    for (unsigned i=8;i<=10;++i) {
        panel.tick=0;
        panel_led(&board,&panel,true,1,0);
        assert(panel.effect == i%10);
    }
    assert(panel.restore);
    assert(dac_volume(-256,-128,0,0)==3 && dac_volume(-32768,0,0,0)==240);
    hooks.set_rate(48000);
    assert(scans==16 && *map(0x21000010)==0x70000);
    *map(0x20000000) = 0x49104480;
    Bus bus = {write_dac,read_dac,wait_ms};
    Stream stream = {.hz=44100};
    Transition t = {.request=1,.format=24};
    assert(switch_rate(&bus,&stream,&t,&hooks,map));
    assert(*map(0x21001014)==0xc3611 && *map(0x21000010)==0x90000);
    assert(*map(0x20002078)==0xf3 && *map(0x2000207c)==0x73);
    assert(*map(0x20140000)==0x08082994 && *map(0x20150000)==0x08080c92);
    assert(*map(0x20110088)==0x2d0 && *map(0x2011008c)==0x210);
    puts("PASS: ADC sweeps, GPIO15, USB EP6, panel states, trim sweep, dual ports");
}
