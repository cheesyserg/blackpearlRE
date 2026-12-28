#include "device.h"
#define USB 0x200d0000u
#define FORMAT GP(0x15f64)
#define PLAY GP(0x15468)
extern void dma_mask(u32,u32,u32), dma_channel(u32,u32);
extern void begin_play(u32,u32);
extern void program_dma(u32,const u32 *);

typedef struct {
    u8 endpoint, in;
    uint16_t reserved;
    u32 bytes, source, destination;
    u8 bits;
} Transfer;
_Static_assert(offsetof(Transfer,bits)==16,"endpoint DMA ABI");

/* Channels 0 and 1 bridge the endpoint FIFO and the expanded word ring.
   The two nine-word halves are consumed by the common DMA driver. */
AT(endpoint_dma) void endpoint_dma(const Transfer *t)
{
    REG(0x20003000)|=1;
    REG(0x20002000)|=1;
    u32 in=!!t->in, request=t->endpoint+15, bits=t->bits;
    u32 width=bits==16 ? 1 : bits==24 ? 2 : 3;
    u32 config[22]={
        t->source,1,4,width,0,request,0,in,!in,
        t->destination,1,4,width,0,request,0,!in,in,
        1,t->bytes,7,0
    };
    if (in && bits==24) {
        config[11]=3;
        config[12]=0;
    } else if (!in && bits==24) {
        config[1]=3;
        config[2]=1;
        config[3]=0;
        config[13]=1;
    } else if (!in && bits==16) config[9]+=2;
    program_dma(in,config);
    dma_mask(in,1,1);
    u32 hart;
    __asm__ volatile("csrr %0,mhartid" : "=r"(hart));
    REG(0x10002000+128*hart)|=1u<<24;
}

AT(in_helper) static void commit_in(u32 ep)
{
    u32 saved=BYTE(USB+14);
    select_endpoint(ep&255);
    u32 status=HALF(USB+18);
    if (!(status&1)) REG(USB+16)=HALF(USB+16)|((status|1)<<16);
    select_endpoint(saved);
}

AT(finish_in) void finish_in(u32 ep) { commit_in(ep); }

AT(finish_out) void finish_out(u32 ep,u32 stream,u32 control,u32 hz,u32 bits,
                               u32 buffer,u32 unused)
{
    (void)control;
    (void)unused;
    u32 saved=BYTE(USB+14);
    select_endpoint(ep&255);
    if (!REG(PLAY)) begin_play(PLAY,FORMAT);
    u32 state=REG(PLAY);
    if (state==2 || state==3) REG(PLAY)=4;
    else if (state==4) REG(PLAY)=0;

    u32 limit=REG(GP(-0x78c))==1 ? 8000 : 1000;
    u32 ticks=REG(GP(-0x714));
    REG(GP(-0x714))=ticks>=limit ? 0 : ticks+1;

    /* DMA has completed a fixed block. Drain any residual FIFO words
       before acknowledging the packet and moving the producer cursor. */
    u32 block=hz==1411200 ? 0x580 : 0xb00;
    u32 fifo=USB+32+4*ep;
    u32 start=REG(stream+24);
    REG(stream+24)=start+block;
    u32 tail=HALF(USB+24);
    u32 stride=REG(FORMAT+4)>>3;
    if (tail && stride) {
        for (u32 i=0;i<tail/stride;i++) {
            u32 sample=REG(fifo);
            REG(buffer+4*(REG(stream+24)/stride+i))=sample;
        }
        REG(stream+24)+=tail;
    }
    u32 status=HALF(USB+22);
    REG(USB+20)=HALF(USB+20)|((status&~1u)<<16);
    /* The producer cursor now points past the block. Convert the completed
       32-bit DSD words, including the tail, before copying wrapped samples. */
    if (stride==4 && REG(PLAY+44)==2)
        convert_payload(buffer+start,32,(block+tail)/sizeof(u32));
    stride=REG(FORMAT+4)>>3;
    if (stride) {
        u32 cursor=REG(stream+24)/stride, words=REG(stream+12);
        if (cursor>=words) {
            for (u32 i=0;i<cursor-words;i++)
                REG(buffer+4*i)=REG(buffer+4*(words+i));
            REG(stream+24)-=words*stride;
        }
        ring_update((volatile Ring *)stream,(const volatile AudioFormat *)FORMAT,buffer);
        stride=REG(FORMAT+4)>>3;
        if (stride) {
            Transfer t={ep,0,0,block,fifo,buffer+4*(REG(stream+24)/stride),bits};
            endpoint_dma(&t);
            dma_channel(0,1);
        }
    }
    select_endpoint(saved);
}

extern void fifo_write(u32,u32,uintptr_t), fifo_size(u32), fifo_address(u32), tx_max(u32);
extern int size_code(u32);
static inline __attribute__((always_inline)) void tx_status(u32 status)
{
    REG(USB+16)=HALF(USB+16)|(status<<16);
}

/* Feedback and HID share a single pending packet slot per endpoint.
   An all-ones count is the idle sentinel. */
AT(submit_packet) void submit_packet(u32 packet,u32 initialize)
{
    if (initialize!=1) {
        u32 n=REG(packet+4);
        if (n==~0u) return;
        REG(packet+4)=~0u;
        fifo_write(BYTE(packet+8),n,REG(packet));
        select_endpoint(BYTE(packet+8));
        tx_status((HALF(USB+18)&0xff00)|1);
        return;
    }
    REG(packet+4)=~0u;
    select_endpoint(BYTE(packet+8));
    tx_status((HALF(USB+18)&0xff00)|0x48);
    u32 enabled=HALF(USB+6);
    enabled|=1u<<(BYTE(packet+8)&31);
    REG(USB+4)=HALF(USB+4)|(enabled<<16);
    u32 ep=BYTE(packet+8);
    if (ep!=3 && ep!=6) return;
    u32 cfg=GP(0x1b284)+(ep==3 ? 0x1a : 0x32);
    int code=size_code(HALF(cfg));
    if (code>=0) {
        fifo_size((code|(BYTE(cfg+4)<<4))&255);
        fifo_address(HALF(cfg+2)>>3);
    }
    tx_max(HALF(cfg));
    u32 flags=HALF(USB+18)>>8;
    flags=ep==3 ? flags|0x60 : (flags&0xbf)|0x20;
    tx_status((flags<<8)|(HALF(USB+18)&255));
}

AT(arm_playback) void arm_playback(u32 ep,u32 bytes)
{
    Transfer t={7,0,0,bytes,USB+32+4*BYTE(ep+12),GP(-0x54c),REG(FORMAT+4)};
    REG(PLAY+12)=4800;
    REG(PLAY+16)=1;
    endpoint_dma(&t);
    dma_channel(0,1);
    REG(USB+20)=HALF(USB+20)|((HALF(USB+22)|0x2000u)<<16);
}

/* IN channel 1 moves the current capture packet into its endpoint FIFO. */
AT(capture_transfer) static void transfer_capture(u32 packet,u32 init)
{
    u32 saved=BYTE(USB+14), ep=BYTE(packet+8);
    if (init!=1) {
        if (REG(packet+4)==~0u) return;
        select_endpoint(ep);
        Transfer t={ep,1,0,REG(packet+4),REG(packet),USB+32+4*ep,REG(FORMAT+12)};
        endpoint_dma(&t);
        dma_channel(1,1);
        tx_status(HALF(USB+18)|0x1000);
        select_endpoint(saved);
        return;
    }
    REG(packet+4)=~0u;
    select_endpoint(ep);
    tx_status((HALF(USB+18)&0xff00)|0x48);
    u32 mask=HALF(USB+6)|(1u<<(ep&31));
    REG(USB+4)=HALF(USB+4)|(mask<<16);
    if (ep!=1) return;
    u32 cfg=GP(0x1b28e);
    int code=size_code(HALF(cfg));
    if (code>=0) {
        fifo_size((u8)(code|(BYTE(cfg+4)<<4)));
        fifo_address(HALF(cfg+2)>>3);
    }
    tx_max(HALF(cfg));
    u32 flags=(HALF(USB+18)&0xff00)|0x6000;
    tx_status(flags|(HALF(USB+18)&255));
}

AT(capture_packet) void capture_packet(u32 p,u32 init) { transfer_capture(p,init); }
