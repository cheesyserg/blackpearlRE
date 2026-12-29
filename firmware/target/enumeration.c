#include "device.h"
#define STATE REG(GP(-0x6f0))
#define CONFIG REG(GP(-0x6f4))
#define ALT GP(-0x6fc)
#define DEV GP(0x1b264)
#define PLAY GP(0x15468)
#define CAP GP(0x15430)
#define FORMAT GP(0x15f64)
#define STATUS GP(-0x708)
#define ACCEPT 0x48
#define DATA 0x40
#define STALL 0x60

extern void ep0_command(u32), stop_capture_ep(u32), prime_capture(u32,u32,u32);
extern u32 descriptors_full(void), descriptors_high(void);

AT(enum_reply) static u32 stage(u32 ctx,u32 address,u32 bytes,u32 requested)
{
    REG(ctx+12)=requested<bytes ? requested : bytes;
    REG(ctx+16)=address;
    REG(ctx)=2;
    return DATA;
}

/* The descriptor constructors populate three pointer arrays in SRAM.
   Profile groups 1/2 and 3/4 have separate duplex configurations. */
AT(cfg_table) static u32 config_table(void)
{
    if (REG(GP(0x153c8))==1) {
        u32 group=REG(GP(0x153c4));
        if (group==3 || group==4) return GP(0x1b27c);
        if (group==1 || group==2) return GP(0x1b278);
    }
    return GP(0x1b280);
}

AT(get_descriptor) static u32 get_descriptor(u32 ctx,u32 type,u32 value,u32 n)
{
    u32 index=value&255, kind=value>>8;
    if (type==0x81 && kind==0x22) return stage(ctx,GP(-0x850),74,n);
    if (type!=0x80) return STALL;
    u32 address;
    switch (kind) {
    case 1: {
        u32 speed=REG(GP(-0x78c));
        if (speed==1) BYTE(ctx+8)=descriptors_high();
        if (speed==0) BYTE(ctx+8)=descriptors_full();
        REG(ctx+4)=1;
        return stage(ctx,DEV,18,n);
    }
    case 2:
        if (index>=BYTE(DEV+17) || !REG(ctx+4)) return STALL;
        address=config_table();
        if (n==255) REG(GP(-0x6dc))=3;
        address=REG(address+4*index);
        return stage(ctx,address,HALF(address+2),n);
    case 3:
        if (!index) address=GP(-0x68a0);
        else if (index==BYTE(DEV+14)) address=GP(-0x68e4);
        else if (index==BYTE(DEV+15)) address=GP(-0x6928);
        else if (index==BYTE(DEV+16)) address=GP(-0x696c);
        else { REG(ctx+12)=0; return STALL; }
        return stage(ctx,address,BYTE(address),n);
    case 6: return stage(ctx,GP(0x1b258),10,n);
    case 7:
        if (index>=BYTE(GP(0x1b260))) return STALL;
        address=REG(GP(0x1b278)+4*index);
        return stage(ctx,address,HALF(address+2),n);
    default: return STALL;
    }
}

/* Let the host retain the first packet during cold PCM initialization.
   A new setup/reset supersedes this status stage. Bound the wait even if
   the previous stream is still shutting down. */
volatile u8 pcm_pending __attribute__((section(".pm_state")));
static volatile u32 opened __attribute__((section(".pm_state")));
extern u32 core_frequency(void);
static inline u32 ticks(void)
{
    u32 t;
    __asm__ volatile("csrr %0,mcycle":"=r"(t));
    return t;
}
AT(pm_ack) static void accept_pcm(void)
{
    u32 flags;
    __asm__ volatile("csrrci %0,mstatus,8":"=r"(flags)::"memory");
    if (pcm_pending) {
        pcm_pending=0;
        u32 saved=BYTE(0x200d000e);
        select_endpoint(0);
        if ((BYTE(0x200d0012)&21)==1) ep0_command(ACCEPT);
        select_endpoint(saved);
    }
    if (flags&8) __asm__ volatile("csrsi mstatus,8":::"memory");
}
AT(pm_status) void pcm_status(u32 ready)
{
    if (pcm_pending && (ready || ticks()-opened>=core_frequency()/1000*39)) accept_pcm();
}
AT(play_alt) void playback_alt(u32 alt)
{
    if (!alt) {
        if (REG(PLAY)==1) idle_pcm(PLAY);
        REG(PLAY+44)=0;
        BYTE(PLAY+40)=0;
        REG(PLAY+48)=0;
        ((void (*)(u32))REG(GP(-0x568)))(1);
    } else {
        if (REG(PLAY)==PCM_HELD && alt==4) REG(PLAY)=2;
        if (alt==4) REG(PLAY+44)=2;
        if (alt<=4) {
            u32 bits=alt==1 ? 16 : alt==2 ? 24 : 32;
            if (REG(FORMAT+4)!=bits) {
                if (REG(PLAY)==PCM_HELD) REG(PLAY)=2;
                REG(FORMAT+4)=bits;
                REG(PLAY+4)=1;
            }
            if (alt!=4) BYTE(PLAY+40)=255;
            else if (!BYTE(PLAY+40)) BYTE(PLAY+40)=1;
        }
    }
    if (REG(PLAY)==1) {
        REG(PLAY)=2;
        if (alt) {
            BYTE(PLAY+40)=alt==4 ? 1 : 255;
            REG(PLAY+48)=0;
            REG(PLAY+44)=alt==4 ? 2 : 0;
        }
    }
}

AT(capture_alt) static void capture_alt(u32 alt)
{
    if (!alt) {
        if (REG(CAP+12)==5) {
            REG(CAP+12)=4;
            stop_capture_ep(BYTE(GP(0x1b2f8)));
        } else REG(CAP+12)=0;
        return;
    }
    if (alt<=2) {
        u32 bits=alt==1 ? 16 : 24;
        if (REG(FORMAT+12)!=bits) {
            REG(FORMAT+12)=bits;
            REG(CAP+8)=1;
        }
    }
    if (!REG(CAP+12)) REG(CAP+12)=1;
    select_endpoint(BYTE(GP(0x1b2f8)));
    if (!(HALF(0x200d0012)&1))
        prime_capture(GP(0x126b4),REG(FORMAT+8),REG(FORMAT+12));
}

AT(standard_setup) void standard_setup(u32 ctx,u32 s)
{
    u32 type=BYTE(s),request=BYTE(s+1),value=HALF(s+2),index=HALF(s+4),n=HALF(s+6);
    u32 result=STALL;
    switch (request) {
    case 0: { /* GET_STATUS */
        u32 state=STATE;
        if (state>3) result=DATA;
        else if (!state || !index) {
            if (state>=2) BYTE(STATUS)=2;
            result=stage(ctx,STATUS,2,n);
        }
        break;
    }
    case 1: result=ACCEPT; break;
    case 3:
        if (type) break;
        if (value==1) REG(GP(0x15420))=1;
        else if (value==2 && !(index&255) && index>=256 && index<=1024) {
            BYTE(ctx+24)=index==256 ? 2 : index==512 ? 4 : index==768 ? 1 : 8;
        } else break;
        result=ACCEPT;
        break;
    case 5: /* Address takes effect after the status packet. */
        if (!type && (int32_t)STATE<=1) {
            BYTE(ctx+25)=value;
            if (BYTE(GP(-0x778))) BYTE(GP(-0x778))=value;
            result=ACCEPT;
        }
        break;
    case 6: result=get_descriptor(ctx,type,value,n); break;
    case 8:
        if (STATE==1 && !value) result=stage(ctx,s+2,1,1);
        else if ((int32_t)STATE>1) result=stage(ctx,CONFIG+5,1,1);
        break;
    case 9: {
        u32 config=value&255;
        if (!STATE || config>BYTE(DEV+17)) break;
        if (!config) STATE=1;
        else {
            CONFIG=REG(config_table()+4*(config-1));
            for (u32 i=0;i<5;i++) BYTE(ALT+i)=0;
            STATE=2+!!BYTE(ctx+8);
            select_endpoint(0);
        }
        result=ACCEPT;
        break;
    }
    case 10:
    case 11:
        if ((int32_t)STATE<=1 || index>=5 || index>=BYTE(CONFIG+4)) break;
        if (request==10) {
            result=stage(ctx,REG(GP(0x1b244)+index*4)+2,1,1);
        } else {
            BYTE(ALT+index)=value;
            if (index==REG(GP(0x153d4))) {
                playback_alt(value);
                if (value>=1 && value<=3 && STATE>1) {
                    opened=ticks();
                    pcm_pending=1;
                    return;
                }
            }
            if (index==REG(GP(0x153d8))) capture_alt(value);
            select_endpoint(0);
            result=ACCEPT;
        }
        break;
    }
    ep0_command(result);
}
