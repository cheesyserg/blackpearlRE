#include "device.h"
extern int pll_rate(u32,u32);
extern void delay_ms(u32);
extern void wake_config(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32);
#define CLOCK 0x20002000u
#define AUX 0x21004000u
#define GATE(name,addr) AT(name) void name(u32 enable,u32 mask) \
    { if (enable) REG(addr)|=mask; else REG(addr)&=~mask; }
GATE(clock_mask,CLOCK)
GATE(reset_mask,0x20003000)
GATE(wake_mask,0x20005000)

AT(wake_line) void wake_line(int line)
{
    REG(line>31 ? 0x20005014 : 0x20005010)|=1u<<(line&31);
}
AT(aux_route) void aux_route(u32 enable,u32 route)
{
    REG(AUX+4)&=~0x7000u;
    REG(AUX+4)|=route<<12;
    if (enable==1) REG(AUX)|=4096;
    else REG(AUX)&=~4096u;
}
AT(aux_a) void aux_a(u32 enable)
{
    if (enable) {
        REG(AUX)|=1u<<25;
        REG(AUX)&=~1024u;
    }
    REG(AUX+4)=(REG(AUX+4)&~0x700u)|0x600;
}
AT(aux_b) void aux_b(u32 enable)
{
    if (enable) {
        REG(AUX)|=1u<<24;
        REG(AUX)&=~512u;
    }
    REG(AUX+4)|=0xf0000;
}
AT(enable_pll) void enable_pll(void) { REG(0x21000004)|=3; }
AT(bypass_clock) void bypass_clock(void) { REG(CLOCK+16)=0; }
AT(core_divider) void core_divider(u32 hz)
{
    REG(CLOCK+16)=hz<=60000000 ? 4 : hz<=240000000 ? 0x104 : 0x204;
}
AT(clear_divider) void clear_divider(void) { REG(CLOCK+4)&=~0xff0u; }
AT(power_a) void power_a(u32 on) { if (on) REG(0x21000000)|=1; else REG(0x21000000)&=~1u; }
AT(power_b) void power_b(u32 on) { if (on) REG(0x21000004)|=1; else REG(0x21000004)&=~1u; }
AT(power_c) void power_c(u32 on) { if (on) REG(0x21001000)|=1; else REG(0x21001000)&=~1u; }
AT(power_all) void power_all(u32 on) { power_a(on); power_b(on); power_c(on); }
AT(sleep_gates) void sleep_gates(void)
{
    (void)REG(CLOCK);
    REG(CLOCK)=0;
    REG(CLOCK)|=0x08100012;
}
static inline void route_clock(void)
{
    REG(0x20090000)=(REG(0x20090000)&~0x1f000u)|0xa000;
}
AT(bus_divider) void bus_divider(u32 hz)
{
    route_clock();
    REG(CLOCK+60)=hz<=90000000 ? 0 : hz<=240000000 ? 16 : 32;
}
AT(clock_body) static void tune_clock(u32 mhz)
{
    pll_rate(3,mhz);
    core_divider(mhz*1000000);
}
AT(wake_body) static void wake_mode(u32 value,u32 last)
{
    wake_config(1,0,1,0,1,0,1,0,0,value,1,0,0,last);
}
AT(early_board) void early_board(void)
{
    clock_mask(1,1u<<27);
    reset_mask(1,1u<<27);
    enable_pll();
    aux_a(1);
    tune_clock(360);
    bus_divider(0);
}
AT(prepare_sleep) void prepare_sleep(void)
{
    clock_mask(1,16);
    reset_mask(1,16);
    wake_line(3);
    wake_line(34);
    wake_line(36);
    wake_mask(0,0x8ffc);
    wake_mode(512,0);
}
AT(enter_body) static void enter_body(u32 mode)
{
    prepare_sleep();
    ((void (*)(u32))REG(GP(-0x558)))(0);
    if (mode==1) {
        bypass_clock();
        power_all(0);
    } else {
        tune_clock(60);
        bus_divider(60000000);
    }
    sleep_gates();
    __asm__ volatile("wfi" ::: "memory");
}
AT(leave_sleep) void leave_sleep(u32 mask,u32 mode)
{
    if (mode==2) delay_ms(10);
    else power_all(1);
    clock_mask(1,mask);
    wake_mode(1024,6);
    early_board();
}
AT(gain_timer) static void gain_timer(u32 ms)
{
    REG(CLOCK)|=32;
    REG(0x20003000)|=32;
    REG(0x20010080)&=~1u;
    REG(CLOCK+108)=5;
    REG(0x20010084)=24000*ms;
    REG(0x20010080)=1;
    REG(0x20010004)|=8;
}


AT(enter_sleep) void enter_sleep(u32 mode) { enter_body(mode); }

AT(schedule_gain) void schedule_gain(u32 ms) { gain_timer(ms); }
