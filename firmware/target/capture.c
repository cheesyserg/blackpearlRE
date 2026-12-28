#include "device.h"
extern void delay_ms(u32);
extern u32 disable_capture(u32);
extern void prepare_capture(u32,u32), configure_capture(u32,u32,u32);
extern void capture_reset_hw(u32);
extern u32 load_capture_hw(const u32 *);
extern void queue_capture(u32,u32,u32,u32), dma_mask(u32,u32,u32);
#define CAPTURE GP(0x15430)
#define TX GP(0x1b2f0)
#define ADC 0x20120000u

/* Preserve the ordering of the state change relative to the pending flags. */
#define CLEAR_COUNTERS(p) do { \
    for (u32 i=32;i<=48;i+=4) REG((p)+i)=0; \
    BYTE((p)+52)=0; BYTE((p)+53)=0; \
} while (0)
AT(init_capture) void init_capture(u32 p)
{
    REG(p)=0;
    for (u32 i=12;i<=24;i+=4) REG(p+i)=0;
    CLEAR_COUNTERS(p);
}
AT(clear_capture) void clear_capture(u32 p)
{
    for (u32 i=12;i<=24;i+=4) REG(p+i)=0;
    REG(p)=0;
    CLEAR_COUNTERS(p);
}
AT(capture_on) void capture_on(void) { REG(ADC+20)|=1; }
AT(capture_off) void capture_off(u32 p)
{
    REG(ADC+20)&=~1u;
    clear_capture(p);
}
AT(prepare_body) static void prepare_body(u32 hz,u32 bits)
{
    prepare_capture(GP(0x17200),hz==192000 ? 11 : 22);
    configure_capture(GP(0x17200),hz,bits);
}
AT(capture_setup) void capture_setup(u32 hz,u32 bits) { prepare_body(hz,bits); }
AT(service_body) static void service_body(u32 p,u32 format)
{
    u32 state=REG(p+12), callback;
    if (state==1) {
        delay_ms(20);
        if (REG(p+12)==1) {
            REG(p+12)=2;
            capture_setup(REG(format+8),REG(format+12));
        }
        return;
    }
    if (state==4) {
        capture_off(p);
        disable_capture(0);
        callback=REG(GP(-0x74c));
    } else if (state==3) {
        REG(p+12)=5;
        capture_on();
        callback=REG(GP(-0x748));
    } else return;
    if (callback) ((void (*)(void))callback)();
}

AT(service_capture) void service_capture(u32 p,u32 f) { service_body(p,f); }

/* DMA6 callback. Original stack block consists of 29 initialized words. */
AT(capture_event) void capture_event(u32 channel,u32 p,u32 buffer,u32 unused,u32 hz,u32 bits)
{
    (void)buffer; (void)unused;
    capture_reset_hw(channel);
    u32 cfg[29];
    for (u32 i=0;i<29;i++) ((volatile u32 *)cfg)[i]=0;
    cfg[0]=1; cfg[1]=6; cfg[2]=6;
    cfg[5]=bits==16;
    cfg[6]=8;
    cfg[8]=1; cfg[9]=1;
    cfg[10]=hz<=48000 ? 2 : hz==96000 ? 3 : hz==192000 ? 4 : 0;
    cfg[14]=6; cfg[15]=3; cfg[16]=1;
    cfg[22]=5; cfg[23]=1;
    load_capture_hw(cfg);
    REG(p)=1;
    if (REG(p+12)==2) REG(p+12)=3;
}

AT(prime_capture) void prime_capture(u32 buffer,u32 hz,u32 bits)
{
    u32 speed=REG(GP(-0x78c)),frames=0;
    if (speed==0) frames=hz<=44100 ? 44 : hz/1000;
    if (speed==1) frames=hz<=44100 ? 5 : hz/8000;
    queue_capture(BYTE(TX+8),TX,buffer,((frames*bits)>>3)&255);
}

/* Source and destination use the same nine-word layout. */
AT(dma_control) static u32 dma_control(const u32 *d)
{
    return (d[3]<<10)|(d[4]<<9)|d[8]|(d[5]<<4)|(d[6]<<2)|(d[7]<<1)|
        (d[21]<<15)|(d[20]<<12)|(d[12]<<26)|(d[13]<<25)|(d[14]<<20)|
        (d[15]<<18)|(d[16]<<17)|(d[17]<<16);
}

AT(program_dma) void program_dma(u32 channel,const u32 *d)
{
    u32 base=0x20020000+(channel<<8);
    u32 src=d[0]>>28,dst=d[9]>>28;
    REG(base)=d[0];
    REG(base+4)=((d[1]-1)<<16)|(d[2]-1);
    REG(base+8)=d[9];
    REG(base+12)=((d[10]-1)<<16)|(d[11]-1);
    REG(base+20)=dma_control(d);
    REG(base+16)=((d[18]-1)<<16)|(d[19]-1);
    if (src-4<=1) __asm__ volatile("csrwi 0x7cc,7" ::: "memory");
    if (dst-4<=1) __asm__ volatile("csrwi 0x7cc,23" ::: "memory");
}

AT(capture_dma) void capture_dma(u32 t)
{
    REG(0x20003000)|=1;
    REG(0x20002000)|=1;
    u32 wide=BYTE(t+16)==24;
    u32 config[22]={
        0x20170128,1,4,wide ? 2 : 1,0,13,0,0,1,
        REG(t+12),1,wide ? 3 : 4,!wide,0,BYTE(t)+15,0,0,1,
        1,REG(t+4),7,0
    };
    program_dma(1,config);
    dma_mask(1,1,1);
    u32 hart;
    __asm__ volatile("csrr %0,mhartid" : "=r"(hart));
    REG(0x10002000+128*hart)|=1u<<24;
}

AT(queue_body) static void queue_body(u32 ep,u32 tx,u32 data,u32 length)
{
    extern void submit_packet(u32,u32);
    u32 saved=BYTE(0x200d000e);
    select_endpoint(ep&255);
    if (!(HALF(0x200d0012)&1)) {
        REG(tx)=data;
        REG(tx+4)=length;
        submit_packet(tx,0);
    }
    select_endpoint(saved);
}

AT(queue_capture) void queue_capture(u32 ep,u32 tx,u32 data,u32 n) { queue_body(ep,tx,data,n); }

extern void dma_channel(u32,u32);
AT(arm_record) static void arm_record(u32 channel,const u32 *config)
{
    program_dma(channel,config);
    dma_mask(channel,1,1);
    u32 hart;
    __asm__ volatile("csrr %0,mhartid" : "=r"(hart));
    REG(0x10002000+128*hart)|=1u<<24;
}
AT(record_dma) void record_dma(u32 dest,u32 bytes)
{
    REG(0x20003000)|=1;
    REG(0x20002000)|=1;
    u32 config[22]={0x20170128,1,4,3,1,13,1,0,1,
                    dest,1,4,3,0,10,1,1,0,1,bytes,7,0};
    arm_record(4,config);
}
AT(copy_dma) void copy_dma(u32 channel,u32 src,u32 dest)
{
    REG(0x20003000)|=1;
    REG(0x20002000)|=1;
    u32 request=channel==5 ? 12 : channel==6 ? 13 : 0;
    u32 config[22]={src,1,4,3,0,request,3,1,0,
                    dest,1,4,3,0,request,3,0,1,1,8192,7,0};
    arm_record(channel,config);
    dma_channel(channel,1);
}
