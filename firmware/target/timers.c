#include "device.h"
#define TIMER 0x20010000u
#define CLOCK 0x20002000u
#define PLAY GP(0x15468)
#define KEYS REG(GP(-0x728))
extern void port_gate(u32,u32,u32),dma_channel(u32,u32);
extern u32 clear_key(u32,u32,u32);
extern int port_off(u32);

AT(pll_gates) static void pll_gates(void)
{
    REG(0x20003000)|=1u<<27;
    REG(CLOCK)|=1u<<27;
}
AT(pll_rate) int pll_rate(u32 source,u32 mhz)
{
    pll_gates();
    if (source<2 || source>4) return -1;
    u32 ready=source==4 ? REG(0x2000600c)&(1u<<25) :
                           REG(0x21000000+4*(source-2))&1;
    if (!ready) return -2;
    REG(0x21001000)=((mhz/6)<<4)|(source*2-3);
    return 0;
}
AT(pll_frequency) u32 pll_frequency(void)
{
    pll_gates();
    u32 cfg=REG(0x21001000);
    if (!(cfg&1)) return 0;
    if (!(cfg&8)) return ((cfg>>4)&127)*6000000;
    u32 ref=(cfg&6)==4 ? 32000000 : (cfg&6)==6 ? 0 : 24000000;
    u32 pre=(cfg>>25)&31,post=(cfg>>12)&15,mul=(cfg>>16)&511;
    if (!pre || !post) return 0;
    return (mul*ref)/pre/post;
}
AT(core_frequency) u32 core_frequency(void)
{
    u32 cfg=REG(CLOCK+16);
    static const u8 dividers[]={1,2,4,8,12,16,24,32};
    u32 source=cfg&7;
    u32 hz=source==0 ? 512000 : source<=2 ? 24000000 : source==3 ? 32000000 :
           source==4 ? pll_frequency() : source==5 ? 480000000 : 0;
    return hz/dividers[(cfg>>4)&7];
}
static inline u32 cycles(void)
{
    u32 value;
    __asm__ volatile("csrr %0,mcycle":"=r"(value));
    return value;
}
static inline void delay(u32 n,u32 units)
{
    u32 ticks=(core_frequency()/units)*n;
    u32 t=cycles();
    while ((cycles()-t)<ticks) if (units==1000 && pcm_pending) pcm_status(0);
}
AT(pm_delay) static void wait_ms(u32 ms) { delay(ms,1000); }
AT(delay_ms) void delay_ms(u32 ms) { wait_ms(ms); }
AT(delay_ticks) void delay_ticks(u32 us) { delay(us,1000000); }

AT(route_key) void route_key(u32 pin,u32 input)
{
    if (input!=1 && input!=2) return;
    REG(0x20110000+4*pin)=32;
    u32 route=0x20110124+4*input;
    REG(route)=(REG(route)&~63u)|(pin&63);
    REG(route)|=256;
}
AT(key_ack) void key_ack(void)
{
    if (REG(0x20110228)&2) REG(0x20110228)=2;
    if (REG(0x20110228)&4) REG(0x20110228)=4;
}
AT(key_init) void key_init(u32 p,u32 reader,u32 active,u32 id)
{
    clear_key(p,0,44);
    REG(p+8)=reader;
    HALF(p+2)=128|(active ? 0x4000 : 0x8000);
    BYTE(p+4)=id;
}
AT(key_bind_impl) static void key_bind_impl(u32 p,u32 index,u32 callback) { REG(p+12+4*index)=callback; }
AT(key_event) u32 key_event(u32 p) { return (REG(p)>>20)&15; }
AT(key_add) int key_add(u32 p)
{
    u32 head=KEYS;
    for (u32 k=head;k;k=REG(k+40)) if (k==p) return -1;
    REG(p+40)=head;
    KEYS=p;
    return 0;
}
AT(key_remove) void key_remove(u32 p)
{
    u32 link=GP(-0x728);
    while (REG(link)) {
        u32 item=REG(link);
        if (item==p) { REG(link)=REG(p+40); break; }
        link=item+40;
    }
}

/* The upper halfword packs count, event, phase, debounce and two levels. */
#define FLAGS HALF(p+2)
#define AGE HALF(p)
#define PHASE(n) (FLAGS=(FLAGS&~0x700u)|((n)<<8))
AT(key_emit) static void emit_key(u32 p,u32 event)
{
    FLAGS=(FLAGS&~0xf0u)|(event<<4);
    u32 fn=REG(p+12+event*4);
    if (fn) ((void (*)(u32))fn)(p);
}
AT(key_scan) void key_scan(u32 p)
{
    u32 sample=((u32 (*)(u32))REG(p+8))(BYTE(p+4));
    if (FLAGS&0x700) AGE++;
    u32 changes=(FLAGS>>11)&7;
    if (sample==(FLAGS>>15)) changes=0;
    else changes=(changes+1)&7;
    FLAGS=(FLAGS&~0x3800u)|(changes<<11);
    if (changes>=2) FLAGS=(FLAGS&0x47ffu)|(sample<<15);
    u32 flags=FLAGS;
    int down=((flags>>14)&1)==(flags>>15);
    switch ((flags>>8)&7) {
    case 0:
        if (!down) { FLAGS=(FLAGS&~0xf0u)|128; break; }
        emit_key(p,0);
        AGE=0;
        FLAGS=(FLAGS&~0x70fu)|0x101;
        break;
    case 1:
        if (!down) {
            emit_key(p,1);
            AGE=0;
            PHASE(2);
        } else if (AGE>100) {
            emit_key(p,5);
            PHASE(5);
        }
        break;
    case 2:
        if (down) {
            emit_key(p,0);
            if ((FLAGS&15)!=15) FLAGS++;
            u32 repeat=REG(p+20);
            if (repeat) ((void (*)(u32))repeat)(p);
            AGE=0;
            PHASE(3);
        } else if (AGE>30) {
            u32 count=FLAGS&15;
            if (count==1 || count==2) emit_key(p,count+2);
            PHASE(0);
        }
        break;
    case 3:
        if (!down) {
            emit_key(p,1);
            if (AGE<30) { AGE=0; PHASE(2); }
            else PHASE(0);
        } else if (AGE>30) PHASE(1);
        break;
    case 5:
        if (down) emit_key(p,6);
        else { emit_key(p,1); PHASE(0); }
        break;
    default: PHASE(0); break;
    }
}
AT(scan_list_impl) static void scan_list_impl(void)
{
    for (u32 k=KEYS;k;k=REG(k+40)) key_scan(k);
}
void scan_list(void);
AT(scan_tick) void scan_tick(void) { scan_list(); }
AT(key_timer_impl) static void key_timer_impl(u32 ticks,u32 periodic)
{
    REG(CLOCK)|=32;
    REG(0x20003000)|=32;
    REG(CLOCK+96)=1;
    REG(TIMER+36)=ticks<<9;
    REG(TIMER+32)=periodic==1 ? 3 : 1;
    REG(TIMER+4)|=1;
}
AT(body8_impl) static void body8_impl(void)
{
    scan_tick();
    REG(TIMER+8)&=1;
    if (REG(PLAY)==1) {
        u32 tick=REG(GP(-0x714));
        if (REG(GP(-0x71c))!=tick) REG(GP(-0x71c))=tick;
        else {
            port_gate(0,1,0); port_off(0);
            port_gate(1,1,0); port_off(1);
            dma_channel(2,0); dma_channel(7,0);
            BYTE(PLAY+52)=1;
            REG(PLAY+56)=2;
        }
    }
    if (HALF(GP(-0x766))) HALF(GP(-0x766))--;
}
AT(body11_impl) static void body11_impl(void)
{
    BYTE(GP(-0x720)+(BYTE(GP(0x15f5c))==0))=1;
    if (BYTE(GP(-0x72c))==1) BYTE(GP(-0x72c))=2;
    REG(TIMER+8)&=8;
}
AT(body10) void body10(void) { REG(TIMER+8)=4; }

AT(body9) void body9(void)
{
    if (REG(GP(-0x78c))) {
        BYTE(GP(-0x724))++;
        if (BYTE(GP(-0x724))&7) goto acknowledge;
    } else BYTE(GP(-0x724))=0;
    if (REG(PLAY)!=1 && REG(GP(0x1543c))!=5) BYTE(PLAY+64)++;
    HALF(GP(-0x722))++;
    if (REG(GP(0x1543c))==5) {
        u32 pending=0;
        if ((uint16_t)REG(0x20020418)!=65535 && (REG(0x20021000)&16))
            pending=(uint16_t)REG(0x20020418)>>2;
        int level=REG(0x2017011c)&4095;
        int a=REG(0x20170108)&4095;
        int b=REG(0x2017010c)&4095;
        int error=2048-level-((a+b)>>1)+(int)pending;
        if (error) {
            u32 hz=REG(GP(0x15f6c));
            if (hz==44100 || hz==48000 || hz==96000 || hz==192000) {
                u32 nominal=hz==44100 ? 0x1101be : 0xfa000;
                REG(0x20170100)=nominal+(int)((float)error/(float)hz*1048576.0f);
            }
        }
    }
    REG(GP(-0x6e4))=REG(GP(-0x6e0));
acknowledge:
    REG(TIMER+8)&=2;
}

AT(key_bind) void key_bind(u32 p,u32 index,u32 callback) { key_bind_impl(p,index,callback); }

AT(scan_list) void scan_list(void) { scan_list_impl(); }

AT(key_timer) void key_timer(u32 ticks,u32 periodic) { key_timer_impl(ticks,periodic); }

AT(body8) void body8(void) { body8_impl(); }

AT(body11) void body11(void) { body11_impl(); }
