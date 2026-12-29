/* PCM effects and native PEQ profile management. */
#include "device.h"
enum { BYPASS, TUBE, BASS, CROSS, DELAY, PEQ_ON, STYLE, HZ, WET, LOWPASS, TIME, SIDE, MIX, PAD, ANALOG, BASS_ON, DIFF_ON, PREAMP, SKIP, OPTIONS };
#define TAG 0x07505344u
#define RATE REG(GP(0x15f64))
#define BANK(name) __attribute__((section("." #name),aligned(4)))
static struct {
    int low[2],feed[32][2];
    u32 pos,rate,alpha;
    volatile uint16_t option[OPTIONS];
    volatile u8 loaded,dirty,next,pad[2];
    volatile uint16_t receipt;
} fx BANK(fx_state)={.pad={6,6},.option={[SKIP]=1,[HZ]=60,[BASS]=100,[DELAY]=100,[WET]=100,[LOWPASS]=70,[TIME]=16,[SIDE]=1,[MIX]=100,[PAD]=6}};
static const uint16_t maximum[OPTIONS] BANK(fx_limits)={1,100,250,50,2000,1,1,250,100,150,32,1,100,18,3,1,1,18,2};
extern void vip_init(u32,u32,u32,u32,u32),vip_delay(int *,u32,u32),vip_run(int *,u32,u32,u32,u32);

#define PLAY GP(0x15468)
extern void usb_disconnect(void),usb_connect(void),delay_ms(u32),playback_alt(u32);
/* One atomic HID selection so both switches require only one reattach.
   0 = effects, 1 = standard bypass, 2 = extended bypass. */
AT(rate_policy) u32 rate_count(void) { return 4+2*fx.option[SKIP]; }
AT(band_limit) u32 active_band_limit(void)
{
    u32 mode=fx.option[SKIP];
    return mode==0?6:mode==1?10:5;
}
AT(rate_check) int playback_rate_ok(u32 hz,u32 high)
{
    u32 count=high?rate_count():4;
    for(u32 i=0;i<count;i++) if(hz==REG(0x4800d904+4*i)) return 1;
    return 0;
}
/* The original SRAM image has a 14-character serial and two 34-word
   USB string buffers. Keep the base serial and replace just its suffix.
   Called before the first attach and while detached on mode changes. */
static const char names[3][21] BANK(mode_names)={
    "Black Pearl DSP","Black Pearl Standard","Black Pearl Extended"
};
AT(mode_identity) void prepare_usb_identity(void)
{
    u32 mode=fx.option[SKIP];
    if(mode>2) mode=1;
    u32 serial=GP(-0x696c),product=GP(-0x6928);
    HALF(serial+30)=mode==0?'D':mode==1?'S':'X';
    HALF(serial)=0x0320;
    u32 i=0;
    for(;names[mode][i];i++) HALF(product+2+2*i)=names[mode][i];
    HALF(product)=0x0302+2*i;
}

/* Run only in the main HID service, never in the USB interrupt. Retain
   the correction profile and codec settings during logical reattachment. */
AT(rate_switch) static void change_rates(u32 skip)
{
    usb_disconnect();
    if(REG(GP(-0x568))) playback_alt(0);
    u32 previous=fx.option[SKIP];
    fx.option[SKIP]=skip;
    if(previous==2 || skip==2) {
        restore_profile();
        apply_setting(BYTE(GP(0x15f4c)));
    }
    fx.dirty=1;
    HALF(GP(0x15f64)+82)=rate_count();
    if(RATE>(96000u<<skip)) {
        RATE=48000;
        REG(PLAY+4)=1;
        REG(GP(-0x710))=393216;
    }
    prepare_usb_identity();
    delay_ms(350);
    usb_connect();
}
extern void stereo_filter(u32,u32 *,const u32 *,void *);
extern void send_block(u32,u32,u32);

/* Independent native presets. Keep writes away from the stock settings,
   board record and final factory sector. Never erase on a GET or boot. */
AT(profile_slot) static u32 profile_slot(void)
{
    return fx.option[SKIP]==2 ? 0x3b000 : 0x3a000;
}
#define PROFILE_MAGIC 0x05505344u /* unchanged v5 flash layout */
extern int read_chunk(u32,u32,u32);
extern void save_record(u32,u32,u32,u32);
static Profile saved BANK(vip_ram),pending BANK(vip_ram);
AT(profile_select) const Profile *selected_profile(void)
{
    return fx.option[PEQ_ON]?&saved:0;
}
AT(profile_check) static u32 digest(u32 p,u32 length)
{
    u32 h=2166136261u;
    for(u32 i=0;i<length;i++) h=(h^BYTE((u32)p+i))*16777619u;
    return h;
}
AT(profile_valid) static int valid_profile(const Profile *p)
{
    if(fx.option[SKIP]==2 && p->count>5) return 0;
    if(!p->length || p->length>56 || p->active>1 || p->pad>18 || p->count>10) return 0;
    for(u32 i=0;i<p->count;i++) {
        const Peak *k=p->peaks+i;
        u32 type=k->q>>PROFILE_TYPE_SHIFT, q=k->q&PROFILE_Q_MASK;
        /* At +12 dB a shelf can approach |b1| = 7.96 in signed Q28. */
        if(type>BAND_HIGH_SHELF || k->hz<20 || k->hz>20000 || q<26 || q>7680 ||
           k->gain< -18*256 || k->gain>(type==BAND_PEAK?18:12)*256) return 0;
    }
    return 1;
}
AT(profile_read) void restore_profile(void)
{
    read_chunk(profile_slot(),128,(u32)&saved);
    fx.loaded=saved.magic==PROFILE_MAGIC && saved.check==digest((u32)&saved,124) && valid_profile(&saved);
    fx.option[PEQ_ON]=fx.loaded && saved.active;
    fx.option[PAD]=fx.loaded?saved.pad:fx.pad[fx.option[SKIP]==2];
    fx.next=0;
}
AT(profile_commit) static void commit(void)
{
    pending.magic=PROFILE_MAGIC;
    pending.check=digest((u32)&pending,124);
    if(!valid_profile(&pending) || (fx.loaded && saved.check==pending.check)) return;
    int was_active=fx.option[PEQ_ON];
    save_record(1,profile_slot(),(u32)&pending,128);
    restore_profile();
    if(was_active || fx.option[PEQ_ON]) apply_setting(BYTE(GP(0x15f4c)));
    fx.dirty=1;
}
AT(fx_upload) static void upload(u32 p,u32 i)
{
    if(fx.option[PEQ_ON]) return;
    if(!i) fx.next=0;
    if(i!=fx.next) { fx.next=0; return; }
    if(i==4) {
        fx.next=0;
        if(!pending.active) commit();
        return;
    }
    for(u32 j=0;j<32;j+=4) REG((u32)&pending+32*i+j)=REG(p+8+j);
    fx.next++;
}
AT(profile_change) static void change_profile(u32 i,u32 v)
{
    if(!fx.loaded || fx.option[i]==v) return;
    fx.next=0;
    for(u32 j=0;j<128;j+=4) REG((u32)&pending+j)=REG((u32)&saved+j);
    if(i==PEQ_ON) pending.active=v;
    else pending.pad=v;
    commit();
}
/* Two independent erase sectors. Write the next generation only after
   the app has verified its live controls. Preserve the previous copy. */
typedef struct {
    u32 magic,sequence;
    uint16_t values[OPTIONS];
    u8 dre,other_pad;
    u32 check;
} Settings;
_Static_assert(sizeof(Settings)==52,"DSP settings layout");
extern u32 dre_choice(void);
extern void dre_restore(u32);
AT(settings_allowed) static int allowed(u32 i,u32 v)
{
    return v<=maximum[i] && (i!=HZ || v>=20) && (i!=LOWPASS || v>=30) && (i!=BASS || v);
}
/* Ignore out-of-range startup codes, including levels above -40 dB. */
AT(vol_valid) static int saved_option(u32 i,u32 v)
{
    if(i==PEQ_ON) return !v || (v>=81 && v<=121);
    return allowed(i,v);
}
AT(settings_valid) static int read_settings(u32 slot,Settings *s)
{
    read_chunk(slot,sizeof(*s),(u32)s);
    if(s->magic!=TAG || s->check!=digest((u32)s,offsetof(Settings,check)) ||
       s->dre>2 || s->other_pad>18) return 0;
    for(u32 i=0;i<OPTIONS;i++) if(!saved_option(i,s->values[i])) return 0;
    return 1;
}
AT(settings_latest) static u32 latest(Settings *s)
{
    Settings b;
    int a_ok=read_settings(0x3c000,s);
    if(read_settings(0x3d000,&b) && (!a_ok || (int)(b.sequence-s->sequence)>0)) {
        for(u32 i=0;i<sizeof(b);i+=4) REG((u32)s+i)=REG((u32)&b+i);
        return 0x3d000;
    }
    return a_ok?0x3c000:0;
}
AT(settings_boot) void restore_dsp(void)
{
    Settings s;
    if(!latest(&s)) return;
    for(u32 i=0;i<OPTIONS;i++) fx.option[i]=s.values[i];
    /* The profile owns the PEQ_ON flag. Older records left its mirror zero. */
    dac_level=fx.option[PEQ_ON];
    fx.option[PEQ_ON]=0;
    fx.pad[0]=s.values[PAD];
    fx.pad[1]=s.other_pad;
    dre_restore(s.dre);
    HALF(GP(0x15f64)+82)=rate_count();
    fx.dirty=1;
}
AT(vol_start) static u32 startup_level(void)
{
    u32 level=dac_level;
    return level && level<81 ? 81 : level;
}
AT(settings_collect) static void collect(Settings *s,u32 mode)
{
    s->magic=TAG;
    for(u32 i=0;i<OPTIONS;i++) s->values[i]=fx.option[i];
    /* PEQ_ON enable and profile headroom belong to each PEQ record.
       Preserve independent fallback pads for empty slots. */
    /* Limit the power-on level to -40 dB. A quieter choice stays quiet. */
    s->values[PEQ_ON]=startup_level();
    s->values[PAD]=fx.pad[0];
    s->values[SKIP]=mode;
    s->other_pad=fx.pad[1];
    s->dre=dre_choice();
    s->check=digest((u32)s,offsetof(Settings,check));
}
AT(settings_write) static int write_settings(u32 mode)
{
    Settings s,verify;
    u32 old=latest(&s);
    u32 previous=old?s.check:0;
    if(!old) s.sequence=0;
    collect(&s,mode);
    if(old && previous==s.check) return 1;
    s.sequence++;
    s.check=digest((u32)&s,offsetof(Settings,check));
    u32 slot=old==0x3c000?0x3d000:0x3c000;
    save_record(1,slot,(u32)&s,sizeof(s));
    return read_settings(slot,&verify) && verify.check==s.check;
}
AT(empty_pad) static void remember_pad(u32 i,u32 v)
{
    if(i==PAD && !fx.loaded) fx.pad[fx.option[SKIP]==2]=v;
}
/* Keep the DSP flash image independent of a live bypass audition. */
static volatile u8 bypass_override BANK(preview_state)=0;
AT(bypass_live) u32 bypass_live(void)
{
    u32 value=bypass_override;
    return value ? value-1 : fx.option[BYPASS];
}
AT(bypass_preview) void bypass_preview(u32 value)
{
    bypass_override=value==fx.option[BYPASS] ? 0 : value+1;
    fx.dirty=1;
}
AT(fx_set) static void set_option(u32 i,u32 v)
{
    if(!allowed(i,v)) return;
    if (i==BYPASS) bypass_override=0;
    remember_pad(i,v);
    if(i==PEQ_ON || (i==PAD && fx.loaded)) { change_profile(i,v); return; }
    if(i==SKIP && v!=fx.option[SKIP]) { change_rates(v); return; }
    fx.option[i]=v;
    fx.dirty=1;
}

/* Eight four-slot groups. Each generation owns a separate erase sector.
   The host validates the payload before recall. No slot bytes are executed
   or loaded directly into live audio state. */
#define BANK_TAG 0x01385042u
typedef struct { u32 words[48]; } Preset;
typedef struct {
    u32 magic,generation;
    Preset slots[4];
    u32 check;
} Group;
_Static_assert(sizeof(Group)==780,"preset group layout");
static Group copies[2] BANK(vip_ram);
static Preset staging BANK(vip_ram);
static uint16_t expected BANK(bank_state)=0;

AT(bank_read) static int bank_read(u32 offset,Group *g)
{
    read_chunk(offset,sizeof(*g),(u32)g);
    return g->magic==BANK_TAG && g->check==digest((u32)g,offsetof(Group,check));
}
AT(bank_latest) static u32 bank_latest(u32 offset)
{
    int first=bank_read(offset,copies);
    if(bank_read(offset+4096,copies+1) &&
       (!first || (int)(copies[1].generation-copies[0].generation)>0)) return 1;
    if(!first) {
        for(u32 j=0;j<sizeof(Group);j+=4) REG((u32)copies+j)=0;
    }
    return 0;
}
AT(bank_save) static void bank_save(u32 offset,u32 index,u32 slot)
{
    Group *g=copies+index;
    g->magic=BANK_TAG;
    g->generation++;
    for(u32 j=0;j<48;j++) g->slots[slot].words[j]=staging.words[j];
    g->check=digest((u32)g,offsetof(Group,check));
    save_record(1,offset+4096*(1-index),(u32)g,sizeof(*g));
}
AT(bank_put) static void bank_put(u32 p,u32 slot,u32 chunk)
{
    u32 key=slot*8+chunk;
    if(chunk && expected!=key) { expected=0; return; }
    expected=key+1;
    for(u32 j=0;j<8;j++) staging.words[chunk*8+j]=REG(p+8+4*j);
}
AT(bank_get) static void bank_get(u32 p,Preset *s,u32 chunk)
{
    for(u32 j=0;j<8;j++) REG(p+8+4*j)=s->words[chunk*8+j];
    REG(p+44)=BANK_TAG;
}
AT(bank_commit) static void bank_commit(u32 offset,u32 slot,u32 p)
{
    int complete=expected==slot*8+6;
    expected=0;
    if(complete && REG(p+8)==digest((u32)&staging,sizeof(staging)))
        bank_save(offset,bank_latest(offset),slot&3);
}
AT(bank_report) static void bank_report(u32 packet,u32 p,u32 dir)
{
    u32 slot=BYTE(p+5)-128u,chunk=BYTE(p+6);
    if(slot>=32 || chunk>6) return;
    u32 offset=0x20000+(slot>>2)*8192;
    if(dir==1) {
        if(chunk==6) bank_commit(offset,slot,p);
        else bank_put(p,slot,chunk);
    } else if(dir==128 && chunk<6) {
        bank_get(p,&copies[bank_latest(offset)].slots[slot&3],chunk);
        send_block(packet,p,64);
    }
}

AT(fx_report) void fx_report(u32 packet,u32 p,u32 dir)
{
    u32 i=BYTE(p+5);
    int band=BYTE(p+2)==32;
    if(band && REG(p+40)==BANK_TAG) { bank_report(packet,p,dir); return; }
    if(REG(p+40)!=TAG || i>=(band?5:OPTIONS+1)) return;

    if(dir==1) {
        if(band) upload(p,i);
        else if(i==OPTIONS) {
            u32 token=HALF(p+8);
            fx.receipt=token>=4 && (token&3)<3 && write_settings(token&3)?token:0;
        } else set_option(i,HALF(p+8));
    } else if(dir==128) {
        BYTE(p+6)=fx.loaded;
        if(band) {
            if(i>=4 || !fx.loaded) return;
            for(u32 j=0;j<32;j+=4) REG(p+8+j)=REG((u32)&saved+32*i+j);
        } else {
            HALF(p+8)=i==OPTIONS?fx.receipt:fx.option[i];
            REG(p+28)=RATE;
        }
        REG(p+44)=TAG;
        send_block(packet,p,64);
    }
}

/* Do not replay delayed audio from a previous stream at the same rate. */
AT(fx_reset) void effects_restart(void)
{
    if(fx.rate) fx.dirty=1;
}
AT(fx_reset) static void clear_filters(u32 hz)
{
    fx.dirty=0;
    fx.rate=hz;
    /* Bilinear approximation to 1-exp(-2*pi*f/fs), Q16. */
    u32 f=10*fx.option[LOWPASS];
    fx.alpha=(411775u*f)/(hz+3*f);
    for(u32 i=0;i<offsetof(__typeof__(fx),rate);i+=4)
        REG((u32)&fx+i)=0;
    if(!fx.option[SKIP] && (fx.option[BASS_ON] || fx.option[ANALOG] || fx.option[DIFF_ON]))
        vip_init(hz,fx.option[HZ],fx.option[BASS_ON]?fx.option[BASS]:0,fx.option[STYLE],fx.option[DELAY]);
    /* Clear the suspended PEQ filter memories before resuming it. */
    for(u32 i=0;i<100;i++) REG(GP(0x15c7c)+4*i)=0;
}
static inline int scale(int x,int q16) { return (int)(((int64_t)x*q16)>>16); }
static const u32 pad_gain[]={65536,58409,52057,46396,41350,36854,32846,29274,26090,23253,20724,18471,16462,14672,13076,11654,10387,9257,8250};
AT(fx_tone) static int tone(int x,u32 tube)
{

    if(tube) {
        /* A symmetric quadratic knee. Drive lowers its threshold,
           while wet mix controls how far the output bends. */
        int mag=x<0?-x:x;
        int excess=mag-(100-(int)tube)*5368709;
        if(excess>0) {
            int t=excess>>15;
            int delta=scale(t*t,655*fx.option[WET]);
            x+=x<0?delta:-delta;
        }
    }
    return x;
}
AT(fx_space) static void spatial(int *pair,u32 cross)
{
    if(cross) {
        u32 pos=fx.pos,read=(pos-fx.option[TIME])&31;
        int y[2];
        for(u32 ch=0;ch<2;ch++) {
            y[ch]=fx.low[ch]+scale(pair[ch]-fx.low[ch],fx.alpha);
            fx.low[ch]=y[ch];
        }
        for(u32 ch=0;ch<2;ch++) {
            int other=fx.option[TIME]?fx.feed[read][1-ch]:y[1-ch];
            pair[ch]+=scale(other-y[ch],655*cross);
        }
        fx.feed[pos][0]=y[0];
        fx.feed[pos][1]=y[1];
        fx.pos=(pos+1)&31;
    }

}
AT(fx_pad) static void prepare(u32 p,u32 n)
{
    int gain=pad_gain[fx.option[PREAMP]];

    for(u32 i=0;i<2*n;i++,p+=4) REG(p)=scale((int)REG(p)>>2,gain);
}
AT(fx_front) static void front_end(u32 p,u32 frames)
{
    if(fx.option[DIFF_ON] && fx.option[DELAY])
        for(u32 j=0;j<frames;j++) vip_delay((int *)(p+8*j),fx.option[SIDE],fx.option[MIX]);
    if(fx.option[BASS_ON] || fx.option[ANALOG])
        vip_run((int *)p,frames,fx.rate,fx.option[STYLE],fx.option[ANALOG]);
}
/* Correction-only playback avoids the stereo effect mixer entirely. */
AT(fx_finish) static void finish_correction(u32 p,u32 n)
{
    for(u32 i=0;i<2*n;i++,p+=4) {
        int x=REG(p);
        REG(p)=x>536870911?0x7fffffff:x< -536870912?0x80000000:(u32)x<<2;
    }
}
AT(fx_render) static void render(u32 p,u32 frames)
{
    u32 tube=fx.option[TUBE];
    front_end(p,frames);
    u32 cross=fx.option[CROSS];
    for(u32 i=0;i<frames;i++,p+=8) {
        int pair[2];
        for(u32 ch=0;ch<2;ch++) {
            int x=REG(p+4*ch);
            if(x>536870911) x=536870911;
            if(x< -536870912) x=-536870912;
            pair[ch]=tube?tone(x,tube):x;
        }
        if(cross) spatial(pair,cross);
        for(u32 ch=0;ch<2;ch++) {
            int x=pair[ch];
            REG(p+4*ch)=x>536870911?0x7fffffff:x< -536870912?0x80000000:(u32)x<<2;
        }
    }
}
extern void stock_pcm(u32,u32);
AT(fx_path) void effects_pcm(u32 p,u32 count)
{
    u32 hz=RATE;
    if(fx.dirty || fx.rate!=hz) clear_filters(hz);
    if(bypass_live()) return;
    u32 n=count>>1;
    int extra=!fx.option[SKIP] && hz<=96000 && (fx.option[TUBE]|fx.option[BASS_ON]|fx.option[CROSS]|fx.option[DIFF_ON]|fx.option[ANALOG]);
    if(BYTE(GP(-0x737))) stock_pcm(p,count);
    if(hz>384000 || !(extra||fx.option[PREAMP])) return;
    prepare(p,n);
    if(extra) render(p,n);
    else finish_correction(p,n);
}
