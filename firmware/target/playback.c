#include "device.h"
#define PLAY GP(0x15468)
#define FORMAT GP(0x15f64)
#define CONTROL GP(0x153f0)
#define RING GP(-0x54c)
#define USB 0x200d0000u
#define MODE REG(PLAY+44)
#define START BYTE(PLAY+40)
#define SILENT REG(PLAY+56)
#define QUIET_TICKS REG(PLAY+60)
#define CURSOR REG(PLAY+24)
#define TICKS REG(GP(-0x714))
#define HIGH_SPEED (REG(GP(-0x78c))==1)
#define WIDTH (REG(FORMAT+4)>>3)
extern void receive_samples(u32,u32,u32,u32,u32);
extern void apply_levels(u32,u32,u32,u32,u32,u32),process_bands(u32,u32,u32,u32,u32);
extern void rx_command(u32),rx_size_set(u32),rx_addr_set(u32),rx_max(u32);
extern int size_code(u32);
extern void arm_playback(u32,u32);

/* DoP alternates markers on consecutive stereo frames. Raw DSD has
   already selected mode 2 and does not participate in marker detection. */
AT(begin_play) void begin_play(u32 play,u32 fmt)
{
    u32 waited=REG(play+48),width=REG(fmt+4)>>3;
    if (REG(play+44)==2 && HIGH_SPEED && waited<8) { REG(play+48)=waited+1; return; }
    if (!width) return;
    u32 p=RING+4*(REG(play+24)/width);
    u32 a=REG(p),b=REG(p+4);
    if (!(a|b) && REG(play+44)==2) { REG(play+48)=waited+1; return; }
    if (REG(play+44)==2) {
        if (!BYTE(play+40)) BYTE(play+40)=1;
        return;
    }
    u32 c=REG(p+8)>>24,d=REG(p+12)>>24;
    a>>=24;
    b>>=24;
    u32 dop=(a==5 || a==250) && a==b && c==d && c==(255-a);
    REG(play+44)=dop;
    u32 pending=BYTE(play+40);
    if (pending==254) BYTE(play+40)=dop ? 1 : 2;
    else if (!pending) BYTE(play+40)=1;
}

AT(play_helpers) static u32 check_silence(u32 p,u32 samples)
{
    if (!is_silence(p,samples*sizeof(u32),MODE)) {
        QUIET_TICKS=0;
        SILENT=0;
    } else {
        /* A resumed USB stream may start with zero packets. Use them to
           request PCM setup without spending the queue on leading zeros.
           Once any signal is buffered, retain every following pause. */
        if (!MODE && BYTE(PLAY+52) && p==RING && REG(PLAY)!=1) {
            if (!START) START=255;
            if (START==255) return 1;
        }
        u32 short_wait=START==2;
        u32 threshold=short_wait ? 250 : 3000;
        if (HIGH_SPEED) threshold*=8;
        if (QUIET_TICKS!=threshold) QUIET_TICKS++;
        else if (short_wait && !SILENT) SILENT=1;
        else if (!short_wait && SILENT==1) SILENT=2;
        return 0;
    }
    if (!START || START==254) begin_play(PLAY,FORMAT);
    return 0;
}

extern void effects_pcm(u32,u32);
AT(play_helpers) void stock_pcm(u32 p,u32 count)
{
    u32 even=count&0x1fe;
    for (u32 i=0;i<even;i++) REG(p+4*i)=(int32_t)REG(p+4*i)>>2;
    apply_levels(p,count/2,0,0,REG(CONTROL+4),REG(CONTROL+8));
    if (REG(FORMAT)<=705599)
        process_bands(p,(u8)(count/2),10,REG(FORMAT),(u8)(BYTE(GP(0x15f4c))-1));
    for (u32 i=0;i<even;i++) {
        /* Keep the Andes limiter immediately before restoring two bits. */
        register u32 sample __asm__("a5")=REG(p+4*i);
        __asm__(".4byte 0xe5d787ff" : "+r"(sample));
        REG(p+4*i)=sample<<2;
    }
}

AT(play_helpers) static void advance_playback(u32 bytes)
{
    REG(PLAY+12)=4800;
    REG(PLAY+16)=1;
    u32 limit=HIGH_SPEED ? 8000 : 1000;
    if (TICKS>=limit) {
        TICKS=0;
        if (REG(GP(-0x6e8))<limit/100) BYTE(GP(-0x6ec))=1;
    } else TICKS++;
    CURSOR+=bytes;
    u32 width=WIDTH;
    if (!width) return;
    u32 samples=CURSOR/width;
    if (samples>=4800) {
        for (u32 i=0;i<samples-4800;i++) REG(RING+4*i)=REG(RING+4*(4800+i));
        CURSOR-=width*4800;
    }
    ring_update((volatile Ring *)PLAY,(const volatile AudioFormat *)FORMAT,RING);
}

AT(play_init) static void init_rx(u32 ep)
{
    REG(ep+8)=0;
    REG(ep+4)=3072;
    select_endpoint(BYTE(ep+12));
    if (BYTE(ep+12)==7) {
        u32 cfg=GP(0x1b2be);
        int code=size_code(HALF(cfg));
        if (code>=0) {
            rx_size_set((uint16_t)(code|(BYTE(cfg+4)<<4)));
            rx_addr_set(HALF(cfg+2)>>3);
        }
        REG(ep)=RING;
        rx_max(HALF(cfg));
        u32 flags=(HALF(USB+18)&0xff00)|0x4000;
        rx_command(flags|(HALF(USB+22)&255));
    }
    rx_command(HALF(USB+22)|0x90);
}

/* The regular 4,800-word ring plus the largest expanded USB packet
   ends below 0x10d000. Use the rest of the playback allocation, stopping
   before the capture priming buffer. The second bank is linker-reserved. */
enum { BANK_WORDS=12800, SPILL=0x10d000, SPILL_WORDS=12288,
       EXTRA_WORDS=BANK_WORDS+SPILL_WORDS };
_Static_assert(RING+RING_BYTES+2*3072<=SPILL, "USB wrap overlaps queue");
_Static_assert(SPILL+4*SPILL_WORDS<=GP(0x126b4), "queue overlaps capture");
static u32 extra[BANK_WORDS] __attribute__((section(".pcm_queue")));
static u32 queued __attribute__((section(".pm_state")));
static u32 oldest __attribute__((section(".pm_state")));
static u32 lead __attribute__((section(".pm_state")));

static inline u32 *slot(u32 i)
{
    return i<BANK_WORDS ? extra+i : (u32 *)SPILL+(i-BANK_WORDS);
}

AT(pm_push) static void queue_pcm(u32 p,u32 count,u32 silence)
{
    u32 end=queued;
    for (unsigned i=0;i<count;i++) {
        *slot(end++)=REG(p+4*i);
        if (silence) REG(p+4*i)=0;
    }
    queued=end;
}
AT(pm_swap) static void exchange_pcm(u32 p,u32 count)
{
    u32 index=oldest;
    for (unsigned i=0;i<count;i++) {
        u32 *word=slot(index);
        u32 incoming=REG(p+4*i);
        REG(p+4*i)=*word;
        *word=incoming;
        if (++index==queued) index=0;
    }
    oldest=index;
}

/* Count silence actually written to the output ring, never time spent
   waiting for the codec. Keep whole stereo packets, including at 44.1k. */
AT(pcm_lead) static void prime_pcm(void)
{
    queued=oldest=0;
    lead=START ? (REG(FORMAT)*2*32)/1000 : 0;
}
AT(pm_queue) static u32 stage_pcm(u32 p,u32 count)
{
    if (BYTE(PLAY+52)) {
        if (p==RING) prime_pcm();
        if (p>=RING+2400*4 && REG(PLAY)!=1) {
            if (queued+count<=EXTRA_WORDS) queue_pcm(p,count,0);
            return 1;
        }
    }
    if (lead && queued+count<=EXTRA_WORDS) {
        queue_pcm(p,count,1);
        lead=lead>count ? lead-count : 0;
    } else {
        /* Prefer a shorter lead-in over dropping a packet on a late wake. */
        lead=0;
        if (queued) exchange_pcm(p,count);
    }
    return 0;
}

AT(receive7) void receive7(u32 ep,u32 init)
{
    if (init==1) { init_rx(ep); return; }
    u32 saved=BYTE(USB+14);
    select_endpoint(BYTE(ep+12));
    u32 n=HALF(USB+24);
    if (!n || (int32_t)REG(ep+4)<(int32_t)(REG(ep+8)+n)) {
        rx_command(HALF(USB+22)&0xff00);
        select_endpoint(saved);
        return;
    }
    if (HALF(USB+22)&1) {
        if (!SILENT) {
            u32 state=REG(PLAY);
            if (state==3) REG(PLAY)=4;
            else if (state==4) REG(PLAY)=0;
        }
        u32 width=WIDTH;
        if (REG(FORMAT)>=1411200) arm_playback(ep,n);
        else if (width) {
            if (!START && !MODE && BYTE(PLAY+52)) CURSOR=0;
            u32 p=RING+4*(CURSOR/width), samples=n/width;
            receive_samples(ep,RING,n,PLAY,width);
            if (check_silence(p,samples)) n=0;
            else if (MODE==0) {
                effects_pcm(p,samples);
                if (stage_pcm(p,samples)) n=0;
            }
            if (MODE==2) convert_payload(p,width*8,samples);
            rx_command(HALF(USB+22)&0xff00);
            advance_playback(n);
        }
    }
    select_endpoint(saved);
}
