#include "device.h"

#define SPI 0x200a0000u
#define XIP 0x20090000u
#define HEADER 0x4c000000u
#define PADS 0x20110000u
extern void rom_copy(uintptr_t,const void *,uintptr_t);
extern void enter_runtime(void);
extern void run_timing(u32,u32,u32,u32);

AT(spi_helpers) static u32 transfer_byte(u32 value)
{
    while (!(REG(SPI+4)&(1u<<22))) {}
    REG(SPI+16)=value;
    while (REG(SPI+4)&(1u<<30)) {}
    return REG(SPI+20)&255;
}
AT(spi_byte) u32 spi_byte(u32 value) { return transfer_byte(value); }
AT(spi_helpers) static void finish_command(void)
{
    while (!(REG(SPI+4)&(1u<<22))) {}
    REG(SPI)&=~2u;
}
AT(spi_helpers) static void command(u32 op)
{
    REG(SPI)|=2;
    spi_byte(op);
}

/* Two flash families use different status registers for quad enable.
   Keep the original busy polling and the second family's final WRDI. */
AT(quad_enable) void quad_enable(u32 family,const u32 *pins)
{
    REG(0x20003000)|=128;
    REG(0x20002000)|=128;
    REG(0x20002020)=32;
    for (unsigned i=0;i<6;i++) REG(PADS+4*pins[i])=i<4 ? pins[6] : 0xc0;
    REG(SPI)=0x0840000c;
    REG(SPI)|=0x60000;
    REG(SPI)&=~0x60000u;
    REG(SPI+32)=8;
    REG(SPI)|=1;
    if (family<=1) {
        if (family) { command(0x3a); finish_command(); }
        command(family ? 5 : 0x35);
        u32 status=spi_byte(255);
        finish_command();
        u32 qe=family ? 64 : 2;
        if (!(status&qe)) {
            command(6);
            finish_command();
            command(family ? 1 : 0x31);
            spi_byte(status|qe);
            finish_command();
            command(5);
            while (spi_byte(255)&1) {}
            finish_command();
        }
        if (family) { command(4); finish_command(); }
    }
    for (unsigned i=0;i<6;i++) REG(PADS+4*pins[i])=pins[7]|(i>=4 ? 0xc0 : 0);
}

/* Relocated to address zero. Only local branches and absolute addresses
   are valid while flash access is being reconfigured. */
AT(flash_timing) void flash_timing(u32 clock,u32 flag,u32 hz,u32 lanes)
{
    REG(XIP)|=1u<<24;
    __asm__ volatile("csrw mcycle,zero" ::: "memory");
    u32 elapsed;
    do { __asm__ volatile("csrr %0,mcycle" : "=r"(elapsed)); }
    while ((int32_t)elapsed<100);
    while (!(REG(XIP+8)&32)) {}
    if (lanes==1) REG(XIP)=0x0236f708;
    else if (lanes==2) REG(XIP)=0x0236f30d;
    else {
        ((void (*)(u32,u32,u32,u32))0x81a82)(clock,flag,hz,0);
        REG(XIP)=(REG(XIP)&~(1u<<24))|0x300000;
    }
}

AT(flash_start) static void configure_flash(void)
{
    if (REG(HEADER+4)==0x40565053) {
        u32 flags=REG(HEADER+12);
        u32 lanes=(flags&192)==64 ? 2 : (flags&192)==128 ? 4 : 1;
        rom_copy(0,flash_timing,168);
        __asm__ volatile("fence.i" ::: "memory");
        run_timing((REG(0x20003024)>>3)&3,(flags>>5)&1,24000000,lanes);
    }
    enter_runtime();
}

AT(flash_init) void flash_init(void) { configure_flash(); }
