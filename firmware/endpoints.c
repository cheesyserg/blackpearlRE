#include "transport.h"

#define REG(a) (*board->reg(a))
#define USB 0x200d0000u

static void select_ep(const Board *board,unsigned n)
{
    REG(USB+12)=(REG(USB+12)&0xff00ffffu)|(n<<16);
}

static void csr0(const Board *board,unsigned command)
{
    REG(USB+16)=board->read16(USB+16)|(command<<16);
}

/* Reconstructed EP0 event adapter around 16ee4 and 16e7c.
   The supported audio OUT requests have a single short data stage. */
void ep0_service(ControlPipe *pipe,const Board *board)
{
    Usb *u=&pipe->usb;
    uint8_t packet[64];
    select_ep(board,0);
    uint8_t csr=pipe->read8(USB+18);
    if (csr & 0x14) {
        pipe->awaiting_out=false;
        u->pending=false;
        u->remaining=0;
        u->zlp=false;
        csr0(board,(csr&16) ? 0x80 : 0);
        return;
    }
    if (csr & 1) {
        unsigned length=pipe->read8(USB+24);
        bool data=pipe->awaiting_out;
        pipe->awaiting_out=false;
        if ((!data && length!=8) || length>64) {
            csr0(board,0x60);
            return;
        }
        uint8_t *dst=data ? packet : pipe->setup;
        for (unsigned i=0;i<length;++i) dst[i]=pipe->read8(USB+32);
        bool in=(pipe->setup[0]&128)!=0;
        unsigned wanted=pipe->setup[6]+256u*pipe->setup[7];
        if (!in && wanted && !data) {
            pipe->awaiting_out=wanted<=4;
            csr0(board,pipe->awaiting_out ? 0x40 : 0x60);
            return;
        }
        if (!usb_setup(u,pipe->setup,data ? packet : 0,data ? length : 0)) {
            csr0(board,0x60);
            return;
        }
        csr0(board,in && wanted ? 0x40 : 0x48);
        if (!in) return;
    } else if (u->pending) {
        usb_status_complete(u);
        REG(USB)=(REG(USB)&~255u)|u->address;
        return;
    }
    if (csr&2) return;
    int n=usb_in_packet(u,packet);
    if (n<0) return;
    for (int i=0;i<n;++i) pipe->write8(USB+32,packet[i]);
    csr0(board,u->remaining || u->zlp ? 2 : 10);
}

/* 16110/15fd8. Higher-level code owns the SRAM buffers and must wait for
   completion before reuse. Byte count is USB payload size, capacity is
   the available unpacked buffer size. */
bool arm_audio(const Board *board,const Usb *u,bool capture,uint32_t buffer,
               unsigned capacity,unsigned bytes,unsigned hart)
{
    unsigned alt=u->alt[capture ? 3 : 2];
    if (!u->configuration || !alt || alt>(capture ? 2u : 4u) || hart>1) return false;
    unsigned width=alt==1 ? 16 : alt==2 ? 24 : 32;
    unsigned limit=capture ? (width==16 ? 96 : 144) : 776;
    if (u->profile>=LEGACY_PLAYBACK) limit=(capture ? 96 : 200)*(width/8);
    if (bytes>limit || bytes/(width/8)>capacity/4 || buffer>>28) return false;
    Transfer t;
    if (!dma_plan(&t,capture,width,buffer,bytes)) return false;
    unsigned saved=(REG(USB+12)>>16)&15;
    select_ep(board,capture ? 1 : 7);
    dma_submit(board,&t,hart);
    unsigned addr=USB+(capture ? 16 : 20);
    unsigned high=board->read16(addr+2)|(capture ? 0x1000 : 0x2000);
    REG(addr)=board->read16(addr)|(high<<16);
    select_ep(board,saved);
    return true;
}

/* 15a10 deliberately samples only the first quarter. */
bool packet_silent(const uint32_t *words,unsigned samples,unsigned mode)
{
    unsigned n=samples/4;
    uint32_t marker=mode>1 ? 0x96969696u : 0;
    if (!n) return false;
    for (unsigned i=0;i<n;++i) if (words[i]!=marker) return false;
    return true;
}


/* 17b68, 8c84. Attach after the controller has been disconnected. */
void usb_attach(const Board *board,bool high_speed,unsigned hart)
{
    if (hart>1) return;
    REG(USB) &= ~0x4000u;
    board->delay_us(800);
    REG(0x20003000) &= ~0x100000u;
    REG(0x20003000) |= 0x100000;
    REG(0x20002000) |= 0x100000;
    REG(0x20002090) = 5;
    REG(0x20006000) |= 8;
    REG(0x20006000) |= 2;
    REG(0x20006000) |= 4;
    REG(0x20006000) &= ~1u;
    REG(0x2000600c) |= 0x1000000;
    REG(USB) = (REG(USB)&0xffff00ffu) | (high_speed ? 0x6000 : 0x4000);
    REG(0x2000600c) |= 0x7000000;
    REG(0x10002004+hart*128) |= 4;
}

/* Layout from 17b68. Sizes are log2(bytes/8), offsets are in 8-byte units.
   This extracts FIFO allocation only, separate from endpoint CSR setup. */
void usb_fifos(const Board *board,enum Profile profile)
{
    static const struct { unsigned ep,size,offset; bool tx; } layout[] = {
        {1,5,0x40,true},{3,0,0x140,true},{5,4,0x240,false},
        {6,4,0x340,true},{7,9,0x440,false}
    };
    unsigned saved=(REG(USB+12)>>16)&15;
    for (unsigned i=0;i<sizeof layout/sizeof layout[0];++i) {
        unsigned ep=layout[i].ep;
        if (ep==1 && profile!=DUPLEX && profile!=LEGACY_DUPLEX) continue;
        if (ep==3 && profile!=DUPLEX && profile!=PLAYBACK) continue;
        if (ep==7 && profile==HID_ONLY) continue;
        select_ep(board,ep);
        unsigned shift=layout[i].tx ? 16 : 24;
        REG(USB+0x60)=(REG(USB+0x60)&~(255u<<shift))|(layout[i].size<<shift);
        shift=layout[i].tx ? 0 : 16;
        REG(USB+0x64)=(REG(USB+0x64)&~(65535u<<shift))|((layout[i].offset/8)<<shift);
    }
    select_ep(board,saved);
}

/* 43e0 initializes nominal feedback using d934/d938. 1756c sends it
   only when EP3 is free. This does not model drift compensation. */
bool feedback_send(const Board *board,const Usb *u)
{
    if (!u->configuration || !u->alt[2] ||
        (u->profile!=PLAYBACK && u->profile!=DUPLEX)) return false;
    unsigned saved=(REG(USB+12)>>16)&15;
    select_ep(board,3);
    unsigned csr=board->read16(USB+18);
    if (!(csr&1)) {
        REG(USB+0x2c)=(uint32_t)(u->rate[0]*1.024f*8.0f);
        csr0(board,(csr&0xff00)|1);
    }
    select_ep(board,saved);
    return !(csr&1);
}

/* 10cf4 handles multiple channels. Only consume the USB bits. The
   caller owns the playback queue and schedules the next block. */
unsigned dma_complete(const Board *board)
{
    unsigned done=REG(0x20021008)&3;
    unsigned saved=(REG(USB+12)>>16)&15;
    if (done&1) {
        REG(0x20021008)=1;
        select_ep(board,7);
        unsigned csr=board->read16(USB+22);
        REG(USB+20)=board->read16(USB+20)|((csr&~1u)<<16);
    }
    if (done&2) {
        REG(0x20021008)=2;
        select_ep(board,1);
        unsigned csr=board->read16(USB+18);
        if (!(csr&1)) csr0(board,csr|1);
    }
    select_ep(board,saved);
    return done;
}

/* Portable counterpart of FIFO unpacker 8d84, using a packet captured
   by the caller. The firmware swaps adjacent channels in modes 1 and 2. */
bool unpack_pcm(const uint8_t *payload,unsigned bytes,unsigned bits,
                unsigned mode,uint32_t *words,unsigned capacity)
{
    if (bits!=16 && bits!=24 && bits!=32) return false;
    unsigned stride=bits/8;
    if (bytes%(2*stride) || bytes/stride>capacity || mode>2) return false;
    for (unsigned i=0;i<bytes/stride;++i) {
        uint32_t v=0;
        for (unsigned j=0;j<stride;++j)
            v|=(uint32_t)*payload++<<(32-bits+8*j);
        words[i^(mode!=0)]=v;
    }
    return true;
}
