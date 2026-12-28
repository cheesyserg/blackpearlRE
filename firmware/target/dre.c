/* Experimental PCM DRE on the Black Pearl. The CS43131 data sheet does
   not specify a DRE register. The bit assignment is inferred from related
   CS43198 implementations and the alternate Black Pearl pcm_finish path.
   A register match does not establish the analog effect. */
#include "device.h"
extern int dac_read(u32,u32,u8 *),dac_write(u32,u32,u32);
extern void send_block(u32,u32,u32);
enum { STOCK, DISABLED, ENABLED };
enum { DEFAULTS, PENDING, MATCH, NO_ID, UNREADABLE, ROLLED_BACK, RESTORE_FAILED };
enum { KEY=0x10010, CONTROL=0xc0001, PATCH=0xc0056 };
#define PLAY GP(0x15468)

/* Loaded from the zeroed initial image in writable instruction SRAM.
   Restore only the choice. Recheck chip identities and register state on PCM start. */
static volatile struct {
    u8 choice, status, mask, saved, before[2];
} dre __attribute__((section(".dre_state")))={0};

AT(dre_bus) static int is_cs43131(u32 dev)
{
    u8 a=0,b=0,c=0;
    return !dac_read(dev,0x10000,&a) && a==0x43 &&
           !dac_read(dev,0x10001,&b) && b==0x13 &&
           !dac_read(dev,0x10002,&c) && (c>>4)==1;
}

/* The normal PCM setup just wrote PATCH=0x2f. Require it as an independent
   check that test-page reads actually work, even when CONTROL reads zero. */
AT(dre_bus) static int access_control(u32 dev,int write,u8 *value)
{
    u8 patch=0,readback=255;
    int error=dac_write(dev,KEY,0x99);
    if (!error) error=dac_read(dev,PATCH,&patch) || patch!=0x2f;
    if (!error && write) error=dac_write(dev,CONTROL,*value);
    if (!error) error=dac_read(dev,CONTROL,&readback);
    if (dac_write(dev,KEY,0)) error=1;
    if (error || readback==255 || (write && readback!=*value)) return 0;
    *value=readback;
    return 1;
}

AT(dre_apply) void dre_after_pcm(void)
{
    if (!dre.choice && !dre.saved) return;
    u8 old[2],next[2];
    dre.mask=0;
    for (u32 i=0;i<2;i++) {
        u32 dev=0x31+2*i;
        if (!is_cs43131(dev)) { dre.status=NO_ID; return; }
        if (!access_control(dev,0,&old[i])) { dre.status=UNREADABLE; return; }
        if (!dre.saved) dre.before[i]=old[i]&1;
        u32 bit=dre.choice ? dre.choice==ENABLED : dre.before[i];
        next[i]=(old[i]&0xfe)|bit;
    }
    dre.saved=1;
    for (u32 i=0;i<2;i++) {
        if (access_control(0x31+2*i,1,&next[i])) dre.mask|=1u<<i;
    }
    if (dre.mask==3) {
        dre.status=dre.choice ? MATCH : DEFAULTS;
        if (!dre.choice) dre.saved=0;
    } else {
        /* Even a failed readback may follow a successful write. */
        int a=access_control(0x31,1,&old[0]);
        int b=access_control(0x33,1,&old[1]);
        dre.status=a && b ? ROLLED_BACK : RESTORE_FAILED;
    }
}

AT(dre_report) void dre_suspend(void)
{
    if (dre.choice || dre.saved) {
        dre.mask=0;
        dre.status=PENDING;
    }
}

AT(dre_report) void dre_report(u32 packet,u32 p,u32 direction)
{
    if (direction==1) {
        u32 request=BYTE(p+4);
        if (request>ENABLED || REG(p+12)!=0x01455244) return;
        dre.choice=request;
        dre.mask=0;
        dre.status=(request || dre.saved) ? PENDING : DEFAULTS;
        /* Use the normal PCM restart. Never transact with a sleeping DAC
           from the report handler or disturb raw DSD / DoP playback. */
        if (dre.status==PENDING && REG(PLAY)==1 && !REG(PLAY+44)) {
            REG(PLAY)=2;
            BYTE(PLAY+40)=0;
            REG(PLAY+48)=0;
        }
    } else if (direction==128) {
        BYTE(p+3)=3;
        BYTE(p+4)=dre.choice;
        BYTE(p+5)=dre.status;
        BYTE(p+6)=dre.mask;
        REG(p+16)=0x01455244;
        send_block(packet,p,64);
    }
}

AT(dre_prefs) u32 dre_choice(void) { return dre.choice; }
AT(dre_prefs) void dre_restore(u32 choice)
{
    dre.choice=choice;
    dre.status=choice?PENDING:DEFAULTS;
    dre.saved=dre.mask=0;
}
