#include "device.h"
#define PHY 0x20006000u
#define USB 0x200d0000u
extern void usb_power(u32);

AT(usb_clocks) void usb_clocks(void)
{
    REG(0x20003000)&=~(1u<<20);
    REG(0x20003000)|=1u<<20;
    REG(0x20002000)|=1u<<20;
    REG(0x20002090)=5;
}
static inline __attribute__((always_inline)) void phy_bit(u32 address,u32 mask,u32 value)
{
    u32 old=REG(address);
    if (value==0) REG(address)=old&~mask;
    if (value==1) REG(address)=old|mask;
}
AT(phy_bit0) void phy_bit0(u32 on) { phy_bit(PHY,1,on); }
AT(phy_bit1) void phy_bit1(u32 on) { phy_bit(PHY,2,on); }
AT(phy_bit2) void phy_bit2(u32 on) { phy_bit(PHY,4,on); }
AT(phy_bit3) void phy_bit3(u32 on) { phy_bit(PHY,8,on); }
AT(phy_bit7) void phy_bit7(u32 on) { phy_bit(PHY,128,on); }
AT(phy_bit28) void phy_bit28(u32 on) { phy_bit(PHY+12,1u<<28,on); }
AT(phy_field7) void phy_field7(u32 v) { REG(PHY+12)=(REG(PHY+12)&~0x7f0000u)|(v<<16); }
AT(phy_field9) void phy_field9(u32 v) { REG(PHY)=(REG(PHY)&~0x1ff0000u)|(v<<16); }
AT(phy_body) static void suspend_body(u32 suspend)
{
    phy_bit3(!suspend);
    phy_bit7(!!suspend);
    if (suspend) phy_field9(60);
}
AT(attach_phy) static void attach_phy(u32 high)
{
    usb_clocks();
    phy_bit3(1);
    phy_bit1(1);
    phy_bit2(1);
    phy_bit0(0);
    REG(PHY+12)|=1u<<24;
    usb_power(high ? 0x60 : 0x40);
    REG(PHY+12)|=7u<<24;
    u32 hart;
    __asm__ volatile("csrr %0,mhartid":"=r"(hart));
    REG(0x10002004+128*hart)|=4;
}
AT(rx_pending) u32 rx_pending(void) { return HALF(USB+4); }
AT(tx_mask_write) void tx_mask_write(u32 v) { REG(USB+4)=HALF(USB+4)|(v<<16); }
AT(tx_mask_read) u32 tx_mask_read(void) { return HALF(USB+6); }
AT(rx_mask_write) void rx_mask_write(u32 v) { REG(USB+8)=(REG(USB+8)&0xffff0000u)|v; }
AT(rx_mask_read) u32 rx_mask_read(void) { return HALF(USB+8); }
AT(bus_mask_write) void bus_mask_write(u32 v) { REG(USB+8)=(REG(USB+8)&0xffffffu)|(v<<24); }
AT(bus_mask_read) u32 bus_mask_read(void) { return BYTE(USB+11); }
AT(bus_pending) u32 bus_pending(void) { return BYTE(USB+10); }

AT(phy_suspend) void phy_suspend(u32 on) { suspend_body(on); }
AT(usb_attach) void usb_attach(u32 high) { attach_phy(high); }

extern void ep0_idle(u32),submit_packet(u32,u32),capture_packet(u32,u32);
extern void receive7(u32,u32),receive5(u32,u32);
AT(reset_bus) void reset_bus(void)
{
    REG(GP(-0x6f0))=0;
    ep0_idle(1);
    BYTE(GP(0x1b2d4)+12)=7;
    BYTE(GP(0x1b2c4)+12)=5;
    BYTE(GP(0x1b2fc)+8)=3;
    BYTE(GP(0x1b2f0)+8)=1;
    BYTE(GP(0x1b2e4)+8)=6;
    submit_packet(GP(0x1b2fc),1);
    capture_packet(GP(0x1b2f0),1);
    submit_packet(GP(0x1b2e4),1);
    receive7(GP(0x1b2d4),1);
    receive5(GP(0x1b2c4),1);
    select_endpoint(0);
}
