/* Port of AndroidAudioMods/ViPERFX_RE eb65772 (see VIPER.md).
   Float32 on RV32F. Interleaved stereo samples, one state per channel.
   The delay ring is filled lazily on each new stream. */
#include "device.h"
#define DATA(name) __attribute__((section("." #name),aligned(4)))
typedef struct { float b0,b1,b2,a1,a2; } Coeff;
typedef struct { float x1,x2,y1,y2; } State;
typedef struct { float prev,last; } Harmonic;
static struct {
    State filter[6][2];
    Coeff bass[3];
    Harmonic h[2];
    float factor,fade,step;
    u32 warmup,ageAnalog,age,delay,head;
    int surround[1920];
} v DATA(vip_ram);
static const Coeff analog_coeff[4][5] DATA(v_coeff)={
{
    {0.97642898158,-1.95285796316,0.97642898158,1.95228701018,-0.953428916141},
    {1.01902042918,-1.44323196356,0.43010092484,1.44323196356,-0.449121354023},
    {0.787020744547,1.57404148909,0.787020744547,-1.52711882122,-0.620964156962},
    {0.681843117279,1.36368623456,0.681843117279,-1.25767162358,-0.469700845534},
    {0.557812745213,1.11562549043,0.557812745213,-0.905892719174,-0.325358261677},
},
{
    {0.978323787307,-1.95664757461,0.978323787307,1.95616471175,-0.957130437478},
    {1.01787159178,-1.47730859944,0.464522933186,1.47730859944,-0.482394524968},
    {0.669425828507,1.33885165701,0.669425828507,-1.22418129446,-0.453522019566},
    {0.58475458268,1.16950916536,0.58475458268,-0.985686880108,-0.353331450613},
    {0.482686243687,0.965372487373,0.482686243687,-0.67242998106,-0.258314993686},
},
{
    {0.988146161482,-1.97629232296,0.988146161482,1.97614789297,-0.97643675296},
    {1.01101750969,-1.67919696955,0.669888175299,1.67919696955,-0.680905684991},
    {0.245930891049,0.491861782097,0.245930891049,0.201684498351,-0.185408062546},
    {0.218762610061,0.437525220122,0.218762610061,0.32131626308,-0.196366703325},
    {0.183619606997,0.367239213994,0.183619606997,0.485183402082,-0.21966183007},
},
{
    {0.989104164935,-1.97820832987,0.989104164935,1.97808629902,-0.978330360723},
    {1.010254709,-1.70153695361,0.692743569505,1.70153695361,-0.702998278508},
    {0.215399737323,0.430799474646,0.215399737323,0.336524139677,-0.198123088969},
    {0.191550100449,0.383100200899,0.191550100449,0.447198911732,-0.213399313529},
    {0.160634101428,0.321268202855,0.160634101428,0.599077686099,-0.241614091809},
},
};

AT(v_filter) static float sample(State *s,const Coeff *k,float x)
{
    float y=x*k->b0+s->x1*k->b1+s->x2*k->b2+s->y1*k->a1+s->y2*k->a2;
    s->x2=s->x1; s->x1=x; s->y2=s->y1; s->y1=y;
    return y;
}
/* Peak bandwidth parameter is in octaves. sin/cos are expanded only
   for the two subwoofer peaks and the bass low pass, all <=380 Hz. */
AT(v_design) static void design(Coeff *k,float omega,float q,float gain)
{
    float t=omega*omega;
    float sn=omega*(1.f-t/6.f),d=t*(.5f-t/24.f);
    float y=sn/(2.f*q);
    if(gain>0) {
        float z=q*.34657359f*omega/sn;
        y=sn*z*(1.f+z*z*(1.f/6.f+z*z/120.f));
    }
    float a=gain>0?y/gain:y,inv=1.f/(1.f+a);
    k->a1=2.f*(1.f-d)*inv;
    k->a2=(a-1.f)*inv;
    k->b0=gain>0?(1.f+y*gain)*inv:d*.5f*inv;
    k->b1=gain>0?-k->a1:2.f*k->b0;
    k->b2=gain>0?(1.f-y*gain)*inv:k->b0;
}
static inline float root(float x)
{
#ifdef VIPER_COMPARE
    return __builtin_sqrtf(x);
#else
    float y;
    __asm__("fsqrt.s %0,%1":"=f"(y):"f"(x));
    return y;
#endif
}
AT(v_init) void vip_init(u32 rate,u32 speaker,u32 amount,u32 mode,u32 delay)
{
    for(u32 i=0;i<offsetof(__typeof__(v),surround);i+=4) *((u32 *)&v+i/4)=0;
    if(rate!=44100 && rate!=48000 && rate!=88200 && rate!=96000) return;
    v.delay=delay*rate/100000;
    v.step=1.f/rate;
    v.factor=amount/100.f;
    float w=6.283185307f*v.step;
    if(mode==1 && amount) {
        float g=v.factor*2.5f;
        design(v.bass,w*44,.75f,root(g));
        design(v.bass+1,w*80,.2f,root(g/8));
        design(v.bass+2,w*380,.6f,0);
    } else design(v.bass,w*speaker,.53f,0);

}
AT(v_lag) void vip_delay(int *pair,u32 ch,u32 wet)
{
    if(!v.delay) return;
    u32 j=v.head;
    int x=pair[ch],past=v.age<v.delay?0:v.surround[j];
    if(v.age<v.delay) v.age++;
    v.surround[j]=x;
    pair[ch]=wet==100?past:x+(int)(((int64_t)past-x)*((int)wet*655)>>16);
    v.head=j+1>=v.delay?0:j+1;
}
AT(v_harm) static float harmonic(u32 ch,float x)
{
    /* Expanded Harmonic::UpdateCoeffs for AnalogX's four harmonics. */
    float y=-.019f+x*(.0097f+x*(.032f+x*(.0004f+.008f*x)));
    Harmonic *h=&v.h[ch];
    h->prev=y+.999f*h->prev-h->last;
    h->last=y;
    return v.warmup<199?0:h->prev;
}
AT(v_analog) static float analog(u32 ch,float x,u32 model,u32 rate)
{
    const Coeff *k=analog_coeff[(rate>48000?2:0)+(rate%44100!=0)];
    float h=harmonic(ch,sample(&v.filter[3][ch],k,x));
    float y=sample(&v.filter[4][ch],k+2+model,x+h*(.6f*(1u<<model)));
    return sample(&v.filter[5][ch],k+1,y*.8f);
}
AT(v_bass) static float bass(u32 ch,float x,u32 mode)
{
    x*=v.fade;
    float y=sample(&v.filter[0][ch],v.bass,x);
    if(mode==0) return x+y*v.factor;

    y=sample(&v.filter[1][ch],v.bass+1,y);
    y=sample(&v.filter[2][ch],v.bass+2,y-x);
    return x*.5f+y*.6f;
}
AT(v_run) void vip_run(int *data,u32 n,u32 rate,u32 mode,u32 model)
{
    if(!n || n>256) return;
    for(u32 i=0;i<2*n;i++) {
        float x=data[i]*(1.f/536870912.f);
        if(v.factor>0) x=bass(i&1,x,mode);
        if(model) x=analog(i&1,x,model-1,rate);
        if(i&1) {
            v.fade+=v.step;
            if(v.fade>1.f) v.fade=1.f;
            if(v.warmup<rate/4) v.warmup++;
        }
        data[i]=x>=1?536870911:x<=-1?-536870912:(int)(x*536870912.f);
    }
    if(model && v.ageAnalog<rate/4) {
        v.ageAnalog+=n;
        for(u32 i=0;i<2*n;i++) data[i]=0;
    }
}
