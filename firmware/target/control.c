#include "device.h"
#define USB 0x200d0000u
#define CONTROL GP(0x1b228)
#define SETUP GP(-0x704)
#define STATE REG(GP(-0x6f0))
extern void ep0_command(u32), test_mode(u32), submit_packet(u32,u32);
extern void standard_setup(u32,u32), class_v1(u32,u32), class_v2(u32,u32);


/* Endpoint zero uses 0x40 for acknowledgement and 0x60 for stall.
   Reset runs from the application loop after completion of the status stage. */
AT(vendor_request) static void vendor_request(u32 setup)
{
    switch (BYTE(setup+1)) {
    case 0x0f:
        REG(GP(0x153e4))=1;
        break;
    case 2: case 8:
        ep0_command(0x60);
        return;
    }
    ep0_command(0x40);
}

/* FIFO addresses do not advance. Preserve access widths for odd tails. */
AT(fifo_read) void fifo_read(u32 ep,u32 n,uintptr_t dst)
{
    uintptr_t fifo=USB+32+4*ep;
    if (!(dst&3)) {
        while (n>=4) {
            REG(dst)=REG(fifo);
            dst+=4;
            n-=4;
        }
        if (n>=2) {
            HALF(dst)=HALF(fifo);
            dst+=2;
            n-=2;
        }
    }
    while (n--) BYTE(dst++)=BYTE(fifo);
}

AT(fifo_write) void fifo_write(u32 ep,u32 n,uintptr_t src)
{
    uintptr_t fifo=USB+32+4*ep;
    if (!(src&3)) {
        while (n>=4) {
            REG(fifo)=REG(src);
            src+=4;
            n-=4;
        }
        if (n>=2) {
            HALF(fifo)=HALF(src);
            src+=2;
            n-=2;
        }
    }
    while (n--) BYTE(fifo)=BYTE(src++);
}

AT(ep0_next) void ep0_next(u32 ctx)
{
    u32 count=REG(ctx+12);
    if (count>64) count=64;
    REG(ctx+12)-=count;
    fifo_write(0,count,REG(ctx+16));
    REG(ctx+16)+=count;
    /* Exactly 64 bytes leaves a possible zero-length packet outstanding. */
    if (count<64) REG(ctx)=0;
    ep0_command(count<64 ? 10 : 2);
}

AT(dispatch_setup) void dispatch_setup(u32 ctx,u32 setup)
{
    switch (BYTE(setup)&0x60) {
    case 0: standard_setup(ctx,setup); break;
    case 0x20: {
        u32 profile=REG(GP(-0x78c));
        if (profile==0) class_v1(ctx,setup);
        if (profile==1) class_v2(ctx,setup);
        break;
    }
    case 0x40: vendor_request(setup); break;
    default: ep0_command(0x60);
    }
}

AT(usb_helpers) static void setup_request(void)
{
    fifo_read(0,8,SETUP);
    dispatch_setup(CONTROL,SETUP);
}

AT(address_stage) static int finish_control(u32 status)
{
    if (!(status&1)) {
        u32 address=BYTE(CONTROL+25);
        if (address!=255) {
            usb_address(address);
            u32 state=STATE;
            if (!state && BYTE(CONTROL+25)) STATE=1;
            else if (state==1 && !BYTE(CONTROL+25)) STATE=0;
        }
        u32 test=BYTE(CONTROL+24);
        if (test) {
            if (test==8) {
                fifo_write(0,53,GP(-0x69c0));
                ep0_command(status|2);
            }
            test_mode(BYTE(CONTROL+24));
            return 1;
        }
    }
    return 0;
}

AT(ep0_idle) void ep0_idle(u32 reset)
{
    pcm_pending=0;
    if (reset==1) {
        REG(CONTROL)=0;
        REG(CONTROL+4)=0;
        BYTE(CONTROL+8)=0;
        BYTE(CONTROL+24)=0;
        REG(GP(-0x6f4))=0;
        return;
    }
    select_endpoint(0);
    u32 status=BYTE(USB+18);
    if (finish_control(status)) return;
    BYTE(CONTROL+25)=255;
    BYTE(CONTROL+24)=0;
    if (status&4) {
        ep0_command(status&0xdf);
        REG(CONTROL)=0;
    }
    if (status&16) {
        ep0_command(status|128);
        REG(CONTROL)=0;
    }
    if ((status&20) || REG(CONTROL)==0) {
        if (!(status&1)) return;
        setup_request();
    }
    if (REG(CONTROL)==2) ep0_next(CONTROL);
}

AT(feedback_stage) static void queue_feedback(u32 data)
{
    REG(GP(0x1b2fc))=data;
    REG(GP(0x1b300))=4;
    submit_packet(GP(0x1b2fc),0);
}

AT(send_feedback) void send_feedback(u32 data)
{
    u32 saved=BYTE(USB+14);
    select_endpoint(3);
    if (!(HALF(USB+18)&1)) {
        queue_feedback(data);
    }
    select_endpoint(saved);
}
