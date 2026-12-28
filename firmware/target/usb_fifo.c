#include "device.h"
#define USB 0x200d0000u
AT(power_status) u32 power_status(void) { return BYTE(USB+1); }
AT(tx_interrupts) u32 tx_interrupts(void) { return HALF(USB+2); }
AT(selected_ep) u32 selected_ep(void) { return BYTE(USB+14); }
AT(test_mode) void test_mode(u32 mode) { REG(USB+12)=(REG(USB+12)&0xffffff)|(mode<<24); }
AT(rx_target) u32 rx_target(void) { return BYTE(USB+24); }
AT(tx_max) void tx_max(u32 bytes) { REG(USB+16)=(REG(USB+16)&0xffff0000u)|bytes; }
AT(rx_max) void rx_max(u32 bytes)
{
    if (bytes>1024) HALF(USB+20)=0x13c0;
    else REG(USB+20)=(REG(USB+20)&0xffff0000u)|bytes;
}

/* Non-DMA receive path. Pack samples into the most significant bytes of a
   32-bit word. Read FIFO bytes in order and zero all unused low bits. */
#define FIFO (USB+32+4*BYTE(endpoint+12))
AT(receive_samples) void receive_samples(u32 endpoint,u32 buffer,u32 bytes,u32 stream,u32 width)
{
    if (!width) return;
    u32 dst=buffer+4*(REG(stream+24)/width);
    for (u32 i=0;i<bytes/width;i++,dst+=4) {
        if (width==2) REG(dst)=(u32)HALF(FIFO)<<16;
        else if (width==4) REG(dst)=REG(FIFO);
        else if (width==3) {
            u32 word=(u32)BYTE(FIFO)<<8;
            word|=(u32)BYTE(FIFO)<<16;
            REG(dst)=word|((u32)BYTE(FIFO)<<24);
        }
        if (REG(stream+44)-1<=1 && (i&1)) {
            u32 current=REG(dst), previous=REG(dst-4);
            REG(dst)=previous;
            REG(dst-4)=current;
        }
    }
}
AT(record_body) static void record_body(u32 table,u32 ep,u32 size,u32 start,u32 flags)
{
    u32 p=table+8*ep;
    BYTE(p)=ep;
    HALF(p+2)=size;
    HALF(p+4)=start;
    BYTE(p+6)=flags;
}
AT(size_code) int size_code(u32 bytes)
{
    for (int i=0;i<=9;i++) if (bytes==(8u<<i)) return i;
    return -1;
}
AT(buffer_body) static void buffer_body(u32 p,u32 buffer)
{
    REG(p)=1;
    REG(p+4)=buffer;
    for (u32 i=0;i<64;i++) BYTE(buffer+i)=0;
}
AT(clear_state_four) void clear_state_four(u32 p)
{
    if (REG(p)==4) REG(p)=0;
}

AT(endpoint_record) void endpoint_record(u32 table,u32 ep,u32 size,u32 start,u32 flags)
{
    record_body(table,ep,size,start,flags);
}
AT(clear_control_buffer) void clear_control_buffer(u32 p,u32 buffer)
{
    buffer_body(p,buffer);
}
