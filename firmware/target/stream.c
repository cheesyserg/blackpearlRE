#include "stream.h"

/* 10c34 + 67d8. Both serial ports read from the same interleaved ring.
   DMA request 5 feeds port 0 and request 6 feeds port 1. */
__attribute__((section(".output_dma")))
void output_dma(uint32_t buffer,unsigned bytes,unsigned channel,unsigned port)
{
    REG(0x20003000)|=1;
    REG(0x20002000)|=1;
    unsigned base=0x20020000u+channel*256;
    REG(base)=buffer;
    REG(base+4)=3;
    REG(base+8)=port ? 0x20150020 : 0x20140020;
    REG(base+12)=3;
    REG(base+20)=(3u<<26)|((5u+port)<<20)|(1u<<18)|(1u<<16)|
                 (1u<<15)|(7u<<12)|(3u<<10)|6;
    REG(base+16)=bytes-1;
    REG(0x2000801c)|=1u<<channel;
    REG(0x20021004)=REG(0x2000801c);
    unsigned hart=0;
#ifndef HOST_TEST
    __asm__ volatile("csrr %0,mhartid" : "=r"(hart));
#endif
    REG(0x10002000+128*hart)|=1u<<24;
}

static inline void start_channel(unsigned channel)
{
    REG(0x20021000)=0x10001u<<channel;
}

/* RAM 611c. Invoked by EP7 receive and the DMA0 completion path. The
   USB producer counts packed bytes. DMA2 counts bytes of expanded words. */
__attribute__((section(".ring_update")))
void ring_update(volatile Ring *r,const volatile AudioFormat *format,uint32_t buffer)
{
    if (r->state!=1) return;
    unsigned stride=format->bits>>3;
    if (!stride) return;
    unsigned producer=r->write_bytes/stride;
    if (r->waiting) {
        if (producer<=2400 || producer>=3600) return;
        output_dma(buffer,RING_BYTES,2,0);
        output_dma(buffer,RING_BYTES,7,1);
        start_channel(2);
        start_channel(7);
        r->waiting=0;
    }
    unsigned period=REG(0x10648c)==1 ? 80 : 10;
    if (REG(0x106504)%period) return;
    unsigned remaining=REG(0x20020218)&65535;
    unsigned limit=REG(0x20020210)&65535;
    unsigned reader=RING_WORDS;
    if (remaining<limit && (REG(0x20021000)&4)) reader-=remaining/4;
    REG(0x10650c)=reader;
    producer=r->write_bytes/stride;
    if (producer<reader) producer+=r->words;
    unsigned fill=producer-reader;
    int direction=fill<1200 ? 1 : fill>3600 ? -1 : 0;
    unsigned hz=format->hz;
    if (BYTE(0x10652c)) {
        /* Alternate correction changes the PLL instead of USB feedback. */
        if (direction) REG(0x21001014)-=direction;
        else REG(0x21001014)=hz%44100 ? 0x18937 : 0xc3611;
        return;
    }
    /* The fused Andes operations at 15ba2/15bfa are interpreted as
       multiply-add/subtract. Convert to integer BEFORE the shift. */
    if (direction>0) {
        r->low_count++;
        r->high_count=0;
        hz+=r->low_count*40;
    } else if (direction<0) {
        r->high_count++;
        r->low_count=0;
        hz-=r->high_count*40;
    } else {
        r->low_count=0;
        r->high_count=0;
    }
    REG(0x106508)=((uint32_t)((float)hz*1.024f))<<3;
}
