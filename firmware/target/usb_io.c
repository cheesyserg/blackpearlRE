#include "device.h"
#define USB 0x200d0000u
extern void submit_packet(u32,u32), prime_capture(u32,u32,u32);
extern void usb_power(u32), delay_ms(u32);

/* Indexed endpoint registers. A word write commits both halves, so read
   only the low half when replacing the high command/status field. */
AT(ep0_command) void ep0_command(u32 v) { REG(USB+16)=HALF(USB+16)|(v<<16); }
AT(ep0_status) u32 ep0_status(void) { return BYTE(USB+18); }
AT(tx_command) void tx_command(u32 v) { REG(USB+16)=HALF(USB+16)|(v<<16); }
AT(tx_status) u32 tx_status(void) { return HALF(USB+18); }
AT(rx_command) void rx_command(u32 v) { REG(USB+20)=HALF(USB+20)|(v<<16); }
AT(rx_status) u32 rx_status(void) { return HALF(USB+22); }
AT(rx_count) u32 rx_count(void) { return HALF(USB+24); }
AT(rx_interval) u32 rx_interval(void) { return BYTE(USB+31); }
AT(fifo_size) void fifo_size(u32 v) { REG(USB+96)=(REG(USB+96)&0xff00ffffu)|(v<<16); }
AT(tx_size_read) u32 tx_size_read(void) { return BYTE(USB+98); }
AT(rx_size_set) void rx_size_set(u32 v) { REG(USB+96)=(REG(USB+96)&0xffffffu)|(v<<24); }
AT(rx_size_read) u32 rx_size_read(void) { return BYTE(USB+99); }
AT(fifo_address) void fifo_address(u32 v) { REG(USB+100)=(REG(USB+100)&0xffff0000u)|v; }
AT(tx_addr_read) u32 tx_addr_read(void) { return HALF(USB+100); }
AT(rx_addr_set) void rx_addr_set(u32 v) { REG(USB+100)=HALF(USB+100)|(v<<16); }

AT(rx_flag_body) static void rx_flag_body(u32 ep)
{
    u32 saved=BYTE(USB+14);
    select_endpoint((u8)ep);
    rx_command(rx_status()&0xdfff);
    select_endpoint(saved);
}

AT(clear_rx_flag) void clear_rx_flag(u32 ep) { rx_flag_body(ep); }

AT(reprime) static void reprime(void)
{
    prime_capture(GP(0x126b4),REG(GP(0x15f6c)),REG(GP(0x15f70)));
}
AT(stop_capture_ep) void stop_capture_ep(u32 ep)
{
    u32 saved=BYTE(USB+14);
    select_endpoint((u8)ep);
    if (tx_status()&1) HALF(USB+18)=(HALF(USB+18)&~15u)|8;
    else reprime();
    select_endpoint(saved);
}

AT(pulse_resume) void pulse_resume(u32 enabled)
{
    if (!enabled) return;
    usb_power(BYTE(USB+1)|4);
    delay_ms(10);
    usb_power(BYTE(USB+1)&0xfb);
}
AT(send_pair) void send_pair(u32 packet,u32 data,u32 value)
{
    REG(packet+4)=2;
    BYTE(data+1)=value;
    REG(packet)=data;
    submit_packet(packet,0);
}
AT(send_block) void send_block(u32 packet,u32 data,u32 length)
{
    REG(packet+4)=length;
    REG(packet)=data;
    submit_packet(packet,0);
}
AT(send_report) void send_report(u32 data,u32 value)
{
    send_pair(GP(0x1b2e4),data,value);
}

extern void endpoint_record(u32,u32,u32,u32,u32), usb_attach(u32);
AT(pm_detach) static void detach_audio(void)
{
    u32 play=GP(0x15468);
    pcm_pending=0;
    if (REG(play)==PCM_DRAINED || REG(play)==1) REG(play)=2;
    usb_power(BYTE(USB+1)&0xbf);
}
AT(usb_disconnect) void usb_disconnect(void) { detach_audio(); }
AT(usb_connect) void usb_connect(void) { usb_power(BYTE(USB+1)|64); }

AT(attach_body) static void attach_body(u32 high)
{
    u32 table=GP(0x1b284);
    endpoint_record(table,0,64,0,0);
    endpoint_record(table,1,256,64,0);
    endpoint_record(table,3,8,320,0);
    endpoint_record(table,5,128,576,0);
    endpoint_record(table,6,128,832,0);
    endpoint_record(table,7,4096,1088,0);
    usb_disconnect();
    delay_ticks(800);
    usb_attach(!!high);
}

AT(usb_start) void usb_start(u32 high) { attach_body(high); }
