#include "device.h"

#define SPI(n) (0x200a0000u+((n)<<16))
AT(spi_clock) void spi_clock(u32 n,u32 source,u32 divider)
{
    if (n>1) return;
    u32 bit=128u<<n;
    REG(0x20002000)|=bit;
    REG(0x20003000)|=bit;
    u32 select=0x20002020+4*n;
    REG(select)&=~7u;
    REG(select)&=~0x70u;
    REG(select)=(divider<<4)|source;
}
AT(spi_bit_helper) static void set_bit(u32 p,u32 mask,u32 on)
{
    if (on) REG(p)|=mask;
    else REG(p)&=~mask;
}
AT(spi_enable) void spi_enable(u32 n,u32 on) { if (n<2) set_bit(SPI(n),1,on); }
AT(spi_bit2) void spi_bit2(u32 n,u32 on) { if (n<2) set_bit(SPI(n),4,on); }
AT(spi_bit3) void spi_bit3(u32 n,u32 on) { if (n<2) set_bit(SPI(n),8,on); }
AT(spi_bit4) void spi_bit4(u32 n,u32 v)
{
    if (n>1) return;
    REG(SPI(n))&=~16u;
    REG(SPI(n))|=v<<4;
}
AT(spi_width) void spi_width(u32 n,u32 v)
{
    if (n>1) return;
    REG(SPI(n))&=0xff07ffffu;
    REG(SPI(n))|=v<<19;
}
AT(spi_transfer_gate) void spi_transfer_gate(u32 n,u32 on)
{
    if (n<2) set_bit(SPI(n)+36,65536,on);
}

extern void capture_reset_hw(u32);
extern int program_serial(const u32 *);
AT(stream_event) void stream_event(u32 channel,u32 stream)
{
    capture_reset_hw(channel);
    u32 config[20];
    for (u32 i=0;i<20;i++) ((volatile u32 *)config)[i]=0;
    config[0]=1;
    config[1]=96000;
    config[2]=8u<<16;
    config[3]=3;
    config[4]=config[9]=config[14]=config[16]=1;
    program_serial(config);
    if (REG(stream)==4) REG(stream)=0;
}
AT(serial_ack) void serial_ack(void)
{
    if (REG(0x20170018)&32) REG(0x20170018)&=32;
}

AT(port_ack) static void clear_port(void)
{
    u32 status=REG(0x20140010);
    if (status&4) {
        for (u32 n=0;n<12;n++) REG(0x20140020)=0;
        REG(0x20140010)=4;
    }
    if (status&2) REG(0x20140010)=2;
    if (status&1) REG(0x20140010)=1;
}
AT(port_b_irq) void port_b_irq(void)
{
    if (REG(0x20150010)&1) REG(0x20150010)=1;
}

AT(port_a_irq) void port_a_irq(void) { clear_port(); }

AT(capture_reset_hw) void capture_reset_hw(u32 channel)
{
    REG(0x20170010+256*channel)&=~4u;
}
AT(spi_status8) u32 spi_status8(u32 n) { return n<2 ? (REG(SPI(n)+4)>>8)&1 : 0; }
AT(spi_ready) u32 spi_ready(u32 n) { return n<2 ? (REG(SPI(n)+4)>>22)&1 : 0; }
AT(spi_send) void spi_send(u32 n,u32 v)
{
    if (n>1) return;
    while (REG(SPI(n)+4)&(1u<<21)) {}
    REG(SPI(n)+16)=v;
}
