#include "transport.h"

/* 176f4 builds the 22 fields packed at 67d8. Each entry describes the
   memory and FIFO strides and the two transfer width encodings. */
bool dma_plan(Transfer *t, bool capture, unsigned bits, uint32_t memory, unsigned bytes)
{
    if (!bytes || bytes>0xc00 || (memory & 3) ||
        (bits!=16 && bits!=24 && bits!=32) || (capture && bits==32)) return false;
    unsigned sample = bits/8;
    if (bytes % (capture ? sample : 2*sample)) return false;
    unsigned ep = capture ? 1 : 7;
    unsigned request = ep+15;
    unsigned fifo = 0x200d0020 + 4*ep;
    unsigned width = sample-1;
    unsigned span = bytes/sample*4;
    if (memory > UINT32_MAX-span) return false;
    t->channel = capture;
    t->source = capture ? memory : fifo;
    t->destination = capture ? fifo : memory + (bits==16 ? 2 : 0);
    t->source_stride = !capture && bits==24 ? 2u<<16 : 3;
    t->destination_stride = capture && bits==24 ? 2u<<16 : 3;
    t->count = bytes-1;
    t->control = (request<<4) | (request<<20) | (7u<<12)
        | ((bits==24 && !capture ? 0 : width)<<10)
        | ((bits==24 && capture ? 0 : width)<<26)
        | (capture ? (1u<<16)|2 : (1u<<17)|1)
        | (!capture && bits==24 ? 1u<<25 : 0);
    return true;
}

/* For the internal SRAM path only. Buffers must remain owned by the DMA
   engine through completion. The interrupt routing is per hart. */
void dma_submit(const Board *board, const Transfer *t, unsigned hart)
{
    unsigned ch=t->channel;
    if (ch>1 || hart>1 || ((ch ? t->source : t->destination)>>28)) return;
    uint32_t base=0x20020000 + ch*256;
#define REG(a) (*board->reg(a))
    REG(0x20003000) |= 1;
    REG(0x20002000) |= 1;
    REG(base) = t->source;
    REG(base+4) = t->source_stride;
    REG(base+8) = t->destination;
    REG(base+12) = t->destination_stride;
    REG(base+20) = t->control;
    REG(base+16) = t->count;
    REG(0x2000801c) |= 1u<<ch;
    REG(0x20021004) = REG(0x2000801c);
    REG(0x10002000 + hart*128) |= 1u<<24;
    REG(0x20021000) = 0x10001u<<ch;
#undef REG
}
