#include "device.h"
#define USB 0x200d0000u
#define REPORT GP(-0x6d8)
#define EP5 GP(0x1b2ac)
extern u32 selected_ep(void),rx_count(void),rx_status(void),tx_status(void);
extern void rx_command(u32),tx_command(u32),rx_max(u32),rx_size_set(u32),rx_addr_set(u32);
extern int size_code(u32);
extern void fifo_read(u32,u32,uintptr_t),clear_control_buffer(u32,u32);
extern void request_reset(void) __attribute__((noreturn));

AT(report_init) static void prepare_report(u32 ep)
{
    REG(ep+8)=0;
    REG(ep+4)=3072;
    select_endpoint(BYTE(ep+12));
    if (BYTE(ep+12)==5) {
        int code=size_code(HALF(EP5+2));
        if (code>=0) {
            rx_size_set((uint16_t)(code|(BYTE(EP5+6)<<4)));
            rx_addr_set(HALF(EP5+4)>>3);
        }
        clear_control_buffer(REPORT,GP(0x1b308));
        REG(ep)=REG(REPORT+4);
        rx_max(HALF(EP5+2));
        u32 mode=((tx_status()>>8)&0xbf)|16;
        tx_command((mode<<8)|(rx_status()&255));
    }
    rx_command(rx_status()|0x1090);
}
AT(receive5) void receive5(u32 ep,u32 init)
{
    if (init==1) { prepare_report(ep); return; }
    u32 saved=selected_ep();
    select_endpoint(BYTE(ep+12));
    select_endpoint(BYTE(ep+12));
    u32 n=rx_count();
    if ((int32_t)(REG(ep+8)+n)>(int32_t)REG(ep+4)) {
        rx_command(rx_status()&0xff00);
        return;
    }
    fifo_read(BYTE(ep+12),n,REG(ep));
    rx_command(rx_status()&~1u);
    select_endpoint(saved);
    REG(REPORT)=2;
    u32 packet=REG(REPORT+4);
    if (BYTE(packet)==0x4b && BYTE(packet+1)==1 && BYTE(packet+2)==255) {
        delay_ticks(10);
        request_reset();
    }
}
