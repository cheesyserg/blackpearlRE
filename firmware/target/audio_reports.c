#include "device.h"
#define CFG GP(0x1664c)
#define FMT GP(0x15f64)
#define BOARD GP(0x15f40)
#define PLAY GP(0x15468)
#define FIELD(n) ((int16_t)HALF(FMT+(n)))
extern void capture_level(int,int,int,u32),schedule_gain(u32),send_block(u32,u32,u32);
extern void default_bands(u32),eq_defaults(u32),eq_upload(u32,u32),design_band(u32,u32,u32,u32);
extern int dispatch_event(u32),volume_code(int,int,int,u32,int);
AT(set_levels) void set_levels(u32 first,u32 last)
{
    for(u32 ch=first;ch<=last;ch++)
        REG(GP(0x15414)+4*ch)=volume_code(FIELD(50+2*ch),FIELD(34),FIELD(36),ch,FIELD(194+2*ch));
    BYTE(GP(0x15410))=1;
}
AT(adjust_levels) static void adjust_levels(void)
{
    capture_level(FIELD(48),FIELD(28),FIELD(26),REG(FMT+16));
}
AT(restart_audio) static void restart_audio(void)
{
    REG(PLAY)=2;
    BYTE(PLAY+40)=0;
    REG(PLAY+48)=0;
}
/* Preview never modifies BOARD. A pending LED/trim save therefore cannot
   accidentally persist a filter or amplifier preview. Zero means no override. */
#define PREVIEW_TAG 0x01565250u
static volatile u8 preview[2] __attribute__((section(".preview_state")))={0,0};
AT(preview_value) u32 playback_option(u32 i)
{
    u32 value=preview[i];
    return value?value-1:BYTE(BOARD+(i?18:10));
}
AT(preview_change) static void playback_change(u32 i,u32 value,u32 commit)
{
    u32 previous=playback_option(i);
    volatile u8 *saved=(volatile u8 *)(BOARD+(i?18:10));
    if(commit) *saved=value;
    preview[i]=value==*saved?0:value+1;
    if(previous!=value) restart_audio();
}
AT(preview_read) static void preview_read(u32 packet,u32 p,u32 i)
{
    BYTE(p+4)=playback_option(i);
    REG(p+32)=PREVIEW_TAG;
    send_block(packet,p,64);
}
volatile u8 led_override __attribute__((section(".preview_state")))=0;
extern u32 bypass_live(void);
extern void bypass_preview(u32 value);
extern int live_level(void);
extern void preview_level(u32);
AT(toggle_write) static void preview_write(u32 i,u32 value)
{
    if(i==4) return preview_level(value);
    if(value>1) return;
    if(i==3) return bypass_preview(value);
    led_override=value==BYTE(BOARD+15) ? 0 : value+1;
}
AT(toggle_read) static u32 preview_value(u32 i)
{
    if(i==4) return live_level()-1;
    if(i==3) return bypass_live();
    return led_override ? led_override-1 : BYTE(BOARD+15);
}
AT(led_preview) static void preview_toggle(u32 packet,u32 p,u32 direction)
{
    u32 i=BYTE(p+5);
    if(direction==1) return preview_write(i,BYTE(p+4));
    if(direction!=128) return;
    BYTE(p+4)=preview_value(i);
    REG(p+32)=PREVIEW_TAG;
    send_block(packet,p,64);
}
AT(preview_report) static void preview_report(u32 packet,u32 p,u32 direction)
{
    u32 i=BYTE(p+5),value=BYTE(p+4);
    if(REG(p+28)!=PREVIEW_TAG) return;
    if(i>=2 && i<=4) return preview_toggle(packet,p,direction);
    if(i>1) return;
    if(direction==128) preview_read(packet,p,i);
    else if(direction==1 && value<=(i?1:4)) playback_change(i,value,0);
}

static inline __attribute__((always_inline)) u32 band_address(u32 bank,u32 band,u32 small)
{
    return CFG+(small?0xad6+160*bank:56+200*bank)+20*band;
}
AT(update_band) void update_band(u32 p,u32 small)
{
    u32 bank=BYTE(p+4),band=BYTE(p+5);
    if(bank>=10 || band>=(small?8:10) || (small && bank)) return;
    u32 dst=band_address(bank,band,small);
    for(u32 i=0;i<20;i+=4) REG(dst+i)=REG(p+8+i);
    u32 index=bank*10+band;
    u32 param=CFG+(small?0xb76:0x808)+2*index,stride=small?16:200;
    for(u32 i=0;i<3;i++) HALF(param+i*stride)=HALF(p+28+2*i);
    BYTE(CFG+(small?0xba6:0xa60)+index)=BYTE(p+34);
    BYTE(CFG+(small?0xbae:0xac4)+bank)=BYTE(p+35);
    if(!small) {
        HALF(CFG+14)=BYTE(p+36);
        if(!HALF(param+stride)) HALF(param+stride)=192;
        design_band(band,CFG+16,0,bank);
    }
}
AT(read_band) void read_band(u32 p,u32 small)
{
    u32 bank=BYTE(p+4),band=BYTE(p+5);
    if(bank>=10 || band>=(small?8:10) || (small && bank)) return;
    u32 src=band_address(bank,band,small);
    for(u32 i=0;i<20;i+=4) REG(p+8+i)=REG(src+i);
    u32 index=bank*10+band;
    u32 param=CFG+(small?0xb76:0x808)+2*index,stride=small?16:200;
    for(u32 i=0;i<3;i++) HALF(p+28+2*i)=HALF(param+i*stride);
    BYTE(p+34)=BYTE(CFG+(small?0xba6:0xa60)+index);
    BYTE(p+35)=BYTE(CFG+(small?0xbae:0xac4)+bank);
    if(!small) REG(p+36)=HALF(CFG+14);
}
AT(set_audio) void set_audio(u32 p)
{
    u32 v=BYTE(p+4);
    switch(BYTE(p+2)) {
    case 1: case 4:
        HALF(CFG+12)=2;
        dispatch_event(CFG);
        return;
    case 2: {
        int n=(int16_t)HALF(p+4);
        n=(int16_t)(n+(n>0?192:-192));
        HALF(p+4)=n;
        HALF(CFG+8)=n/384*384;
        REG(CFG)=2;
        adjust_levels();
        return;
    }
    case 3:
        if(dac_level) return;
        HALF(CFG+10)=(HALF(p+4)+128)&~255u;
        set_levels(0,1);
        REG(CFG+4)=2;
        return;
    case 5:
        if(v==1 || v==4) { REG(CFG)=1; HALF(CFG+8)=0; adjust_levels(); }
        if(v==2 || v==4) { REG(CFG+4)=1; HALF(CFG+10)=0; set_levels(0,1); }
        if(v==3 || v==4) {
            HALF(CFG+12)=1;
            eq_defaults(CFG+16);
            apply_setting(1);
            default_bands(CFG+0xad2);
        }
        dispatch_event(CFG);
        return;
    case 9: update_band(p,0); return;
    case 10:
        if(v<10) { REG(CFG+16+4*v)=HALF(p+6); eq_upload(CFG+16,v); }
        return;
    case 17: if(v<1 || v>5) return; playback_change(0,v-1,1); break;
    case 22: {
        u32 ch=!!v;
        u32 trim=BYTE(p+6)*256+BYTE(p+7);
        HALF(FMT+194+2*ch)=trim;
        HALF(BOARD+(ch?25:31))=trim;
        set_levels(ch,ch);
        break;
    }
    case 23:
        led_override=preview[0]=preview[1]=0;
        BYTE(BOARD+30)=1; BYTE(BOARD+29)=1; BYTE(BOARD+10)=0;
        restart_audio();
        HALF(FMT+196)=0; HALF(FMT+194)=0;
        BYTE(BOARD+15)=1; BYTE(BOARD+18)=1;
        HALF(BOARD+31)=0; HALF(BOARD+25)=0;
        BYTE(GP(0x1541c))=1; BYTE(BOARD+24)=1;
        break;
    case 24: if(v>1) return; BYTE(BOARD+15)=v; led_override=0; break;
    case 25:
        BYTE(GP(0x1541c))=v;
        REG(PLAY)=2; BYTE(PLAY+40)=0;
        if(REG(PLAY+44)!=2) REG(PLAY+44)=0;
        REG(PLAY+48)=0;
        BYTE(BOARD+24)=v;
        break;
    case 26: update_band(p,1); return;
    case 29: if(v>1) return; playback_change(1,v,1); break;
    default: return;
    }
    schedule_gain(2000);
}
extern void fx_report(u32,u32,u32);
extern void dre_report(u32 packet,u32 report,u32 direction);
AT(get_audio) void get_audio(u32 packet,u32 p)
{
    u32 cmd=BYTE(p+2);
    switch(cmd) {
    case 2: case 3: BYTE(p+3)=2; REG(p+4)=(int16_t)HALF(CFG+4+2*cmd); break;
    case 9: case 26: read_band(p,cmd==26); break;
    case 12: {
        if (REG(p+12)==0x3f455244) REG(p+16)=0x01455244; /* DRE protocol version 1 */
        if (REG(p+40)==0x3f505344) REG(p+44)=0x07505344;
        u32 n=BYTE(0x4800d828);
        if(n<=10) for(u32 j=0;j<n;j++) BYTE(p+4+j)=BYTE(0x4800d829+j);
        break;
    }
    case 14: REG(p+4)=REG(GP(-0x73c)); break;
    case 17: BYTE(p+4)=BYTE(BOARD+10)+1; break;
    case 22: {
        u32 trim=HALF(FMT+(BYTE(p+4)?196:194));
        BYTE(p+6)=trim>>8;
        BYTE(p+7)=trim;
        break;
    }
    case 24: BYTE(p+4)=BYTE(BOARD+15); break;
    case 25: BYTE(p+4)=BYTE(GP(0x1541c)); break;
    case 29: BYTE(p+4)=BYTE(BOARD+18); break;
    default: return;
    }
    send_block(packet,p,64);
}

AT(device_report) static void device_report(u32 packet,u32 p,u32 direction)
{
    if(BYTE(p+2)==35) preview_report(packet,p,direction);
    else volume_report(packet,p,direction);
}

extern void request_reset(void) __attribute__((noreturn));

/* Only the 0x4b report belongs to this service. Consume recognized reports
   once, including unsupported commands, without touching any other report. */
AT(profile_caps) static void profile_capabilities(u32 report)
{
    if (REG(report+28)==0x3f565250) { REG(report+32)=PREVIEW_TAG; REG(report+36)=0x0144454c; } /* PRV? */
    if (REG(report+56)==0x3f385042) REG(report+60)=0x01385042; /* BP8? */
    if (REG(report+48)==0x3f4c4f56) REG(report+52)=VOL_TAG;
    if (REG(report+20)==0x3f514550) REG(report+24)=0x01514550; /* PEQ? */
}
AT(process_audio_report) u32 process_audio_report(u32 packet,u32 context)
{
    enum { COMPLETE=1, READY=2, SET=1, GET=0x80 };
    u32 report=REG(context+4);
    if (BYTE(report)!=0x4b) return 0;
    if (REG(context)==READY) {
        u32 direction=BYTE(report+1);
        u32 command=BYTE(report+2);
        if (direction==SET && command==0xff) {
            delay_ticks(10);
            request_reset();
        }
        /* No raw device memory or flash transactions on this interface. */
        if (command==12 && direction==GET) profile_capabilities(report);
        if (command==34 || command==35) device_report(packet,report,direction);
        else if (command==33 && direction==GET) {
            extern void key_report(u32,u32);
            key_report(packet,report);
        } else if (command==31 || command==32) fx_report(packet,report,direction);
        else if (command==30) dre_report(packet,report,direction);
        else if (command!=0 && command!=13) {
            if (direction==GET) get_audio(packet,report);
            else if (direction==SET) set_audio(report);
        }
    }
    REG(context)=COMPLETE;
    return 0;
}
