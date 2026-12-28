#include "pearl.h"
#include <assert.h>
#include <stdio.h>
static unsigned count, delays, last, reports;
static struct { unsigned dev, reg, data; } trace[256];
static void write_packet(uint8_t dev, const uint8_t p[5])
{
    assert(p[3] == 1 && count < 256);
    trace[count].dev = dev;
    trace[count].reg = (p[0]<<16) | (p[1]<<8) | p[2];
    trace[count++].data = p[4];
}
static unsigned value(unsigned dev, unsigned reg)
{
    for (unsigned i = count; i; --i)
        if (trace[i-1].dev == dev && trace[i-1].reg == reg) return trace[i-1].data;
    assert(0);
    return 0;
}
static uint8_t read_packet(uint8_t dev, uint32_t reg)
{
    (void)dev;
    return reg == 0x90000 ? 0xe5 : 0;
}
static void delay(unsigned t) { delays += t; }
static void report(uint8_t v) { last = v; ++reports; }
static uint32_t regs[0x120000/4];
static volatile uint32_t *map(uint32_t addr)
{
    assert(addr >= 0x20000000 && addr < 0x20120000);
    return &regs[(addr-0x20000000)/4];
}
static unsigned calls, port_mode, registrations;
static void set_rate(uint32_t hz) { assert(hz == 48000); ++calls; }
static void line(unsigned n) { assert(n <= 1); }
static void start(uint32_t hz,unsigned f,unsigned size,unsigned a,unsigned b)
{
    assert(hz == 48000 && f == 32 && size == 128 && !a && !b);
}
static void port(uint32_t hz,unsigned f,unsigned size,unsigned special,unsigned b,unsigned mode)
{
    start(hz,f,size,0,b);
    assert(mode == 1);
    port_mode = special;
}
static void add(unsigned id,uint32_t offset,unsigned config,unsigned events,unsigned option)
{
    assert(id == (registrations ? registrations + 39 : 15));
    assert(offset && config && events && !option);
    ++registrations;
}
int main(void)
{
    Bus bus = {write_packet, read_packet, delay};
    Stream s = {.volume={16,23}, .filter=2};
    assert(!configure_pair(&bus,&s) && !count);
    unsigned rates[] = {44100,48000,88200,96000,176400,192000,352800,384000,705600,768000};
    for (unsigned k = 0; k < 10; ++k) {
        count = delays = 0;
        s.hz = rates[k];
        assert(configure_pair(&bus,&s));
        assert(count == 140 && delays == 60);
        assert(trace[0].dev == 49 && trace[14].dev == 51);
        for (unsigned i = 0; i < 2; ++i) {
            unsigned dev = 49 + 2*i;
            assert(value(dev,0x1000b) == (k<8 ? k+1 : k-1));
            unsigned n = value(dev,0x40010) + 256*value(dev,0x40011);
            unsigned d = value(dev,0x40012) + 256*value(dev,0x40013);
            assert(n*384000 == d*rates[k<8 ? k : k-2]);
            assert(value(dev,0x90000) == 0x85);
            assert(value(dev,0x90002) == s.volume[i]);
            assert(value(dev,0x5000a) == (i ? 15 : 7));
            assert(value(dev,0x180040) == 254);
        }
    }
    for (s.mode=1; s.mode<=2; ++s.mode)
        for (unsigned k=0; k<3; ++k) {
            count = delays = 0;
            s.hz = 176400u << k;
            assert(configure_pair(&bus,&s));
            assert(count == 54 && delays == 60);
            unsigned idx = k+s.mode-1;
            assert(value(49,0x70004) == 19+4*(idx>2 ? 2 : idx));
            assert(value(51,0x70001) == 23);
        }
    Keys keys = {.report=report};
    unsigned codes[] = {41,42,40,15};
    for (unsigned i=0; i<4; ++i) {
        reports = 0;
        key_event(&keys,codes[i],true,0);
        assert(last == (i==3 ? 4 : 1u<<i));
        key_event(&keys,codes[i],false,0);
        assert(reports == 1);
        report_complete(&keys);
        poll_releases(&keys);
        assert(!last && reports == 2);
        key_event(&keys,codes[i],true,0);
        report_complete(&keys);
        key_event(&keys,codes[i],false,0);
        assert(!last && reports == 4);
    }
    assert(led_effect(map,1,0,100,0));
    assert(*map(0x20100004) == 0xffff01);
    led_effect(map,5,2,100,25);
    assert(*map(0x20110014) == 16);
    led_effect(map,5,2,100,26);
    assert(*map(0x2010000c) == 0x66ff01 && *map(0x20100014) == 0xffff01);
    register_keys(add,map);
    assert(registrations == 7 && *map(0x2011003c) == 192);
    AudioHooks hooks = {line,line,delay,set_rate,port,start,line,0};
    Transition t = {.request=1,.format=32};
    s.mode = 1;
    s.hz = 48000;
    count = 0;
    assert(switch_rate(&bus,&s,&t,&hooks,map));
    assert(t.request == 2 && t.state == 1 && calls == 2 && port_mode == 1);
    assert(!switch_rate(&bus,&s,&t,&hooks,map));
    t.request = 255;
    assert(switch_rate(&bus,&s,&t,&hooks,map));
    assert(t.request == 254 && calls == 3 && port_mode == 0);
    change_filter(&bus,49,4);
    assert(value(49,0x90000) == 0x25);
    power_down(&bus,49,false);
    assert(value(49,0x20000) == 64);
    puts("PASS: transitions, registrations, filter, power-down, 10 PCM rates, 6 DSD combinations, 4 key codes, LED timing");
}
