#include "device.h"
extern void default_bands(u32),default_controls(u32),eq_defaults(u32);
void event_defaults(u32);
#define SETTINGS 0x38000u
#define BOARD 0x393b4u
#define SIZE 0xbb4u
typedef void (*Rom1)(u32);
typedef void (*Rom2)(u32,u32);
typedef void (*Rom3)(u32,u32,u32);

/* Execute from SRAM while the flash controller is owned by the ROM. */
AT(flash_begin) static void flash_begin(u32 mode)
{
    REG(0x20090000)|=1<<24;
    while(!(REG(0x20090008)&32)) {}
    REG(0x20002020)=mode;
    REG(0x20002000)|=128;
    for(u32 n=100;n;n--) __asm__ volatile("nop");
    ((Rom1)0x82356)(0);
}
AT(flash_end) static void flash_end(void)
{
    ((Rom1)0x8236e)(0);
    REG(0x20090000)&=~(1u<<24);
}
AT(save_record) void save_record(u32 mode,u32 offset,u32 p,u32 n)
{
    flash_begin(mode);
    ((Rom2)0x8213c)(offset,n);
    ((Rom3)0x82200)(offset,p,n);
    flash_end();
}
AT(dispatch_event) int dispatch_event(u32 p)
{
    save_record(1,SETTINGS,p,SIZE);
    return 0;
}
AT(read_chunk) int read_chunk(u32 offset,u32 n,u32 p)
{
    flash_begin(0);
    ((Rom3)0x8225e)(offset,p,n);
    flash_end();
    return 0;
}
AT(event_defaults_impl) static void event_defaults_impl(u32 p)
{
    for(u32 i=0;i<SIZE;i++) BYTE(p+i)=0;
    REG(p)=1;
    REG(p+4)=1;
    HALF(p+12)=1;
    eq_defaults(p+16);
    HALF(p+0xad0)=2;
    default_bands(p+0xad2);
}
AT(init_events) int init_events(u32 p)
{
    u32 words[SIZE/4],q=(u32)words;
    event_defaults(p);
    read_chunk(SETTINGS,SIZE,q);
    for(u32 i=0;i<2;i++)
        if(REG(q+4*i)==2) {
            REG(p+4*i)=2;
            HALF(p+8+2*i)=HALF(q+8+2*i);
        }
    if(HALF(q+12)==2)
        for(u32 i=12;i<0xad0;i+=4) REG(p+i)=REG(q+i);
    /* Bound the final bank to the record. The observed end calculation
       extends past the ROM read, so do not copy unrelated stack bytes. */
    if(HALF(q+0xad0)==2)
        for(u32 i=0xad0;i<0xbb2;i+=2) HALF(p+i)=HALF(q+i);
    return 0;
}
/* Board record bytes 37..39 were reserved. Require a tag on older images. */
volatile u8 power_policy __attribute__((section(".pm_state")))=0;
AT(restore_controls) void restore_controls(u32 p,u32 q)
{
    for(u32 i=5;i<=32;i++) if(i!=8 && (i<20 || i>=24)) BYTE(p+i)=BYTE(q+4+i);
    unsigned policy=BYTE(q+37)-0xa0u;
    power_policy=policy<=2 ? policy : 0;
}
AT(store_controls) void store_controls(u32 p,u32 q)
{
    for(u32 i=5;i<=32;i++) if(i!=8 && (i<20 || i>=24)) BYTE(q+4+i)=BYTE(p+i);
    BYTE(q+37)=0xa0+power_policy;
}
AT(save_board) void save_board(u32 p) { save_record(1,BOARD,p,40); }
AT(load_board) void load_board(u32 p)
{
    u32 record[10],q=(u32)record;
    flash_begin(1);
    ((Rom3)0x8225e)(BOARD,q,40);
    flash_end();
    default_controls(p);
    if(REG(q)==2) restore_controls(p,q);
    else {
        REG(q)=2;
        store_controls(p,q);
        save_board(q);
    }
}
AT(poll_end_impl) static void poll_end_impl(void)
{
    if(!BYTE(GP(-0x71f))) return;
    ((Rom1)REG(0x80080))(0x4800db98);
    BYTE(GP(-0x71f))=0;
    REG(GP(0x16624))=2;
    store_controls(GP(0x15f40),GP(0x16624));
    save_board(GP(0x16624));
}

AT(event_defaults) void event_defaults(u32 p) { event_defaults_impl(p); }

AT(poll_end) void poll_end(void) { poll_end_impl(); }
