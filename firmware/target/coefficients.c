#include "device.h"

/* Keep binary32 rounding for the Q8.8 inputs and angle. The filter
   formulas use the firmware's software binary64 implementation. */
extern double power_value(double,double),square_root(double);
extern void angle_pair(double,double *,double *);
extern double add_double(double,double),subtract_double(double,double);
extern double divide_double(double,double),multiply_double(double,double);
extern double widen_body(u32);
extern int double_to_int(double);
extern u32 double_to_count(double);
#define ADD add_double
#define SUB subtract_double
#define MUL multiply_double
#define DIV divide_double

static inline double widen(float value)
{
    union { float f; u32 bits; } x={.f=value};
    return widen_body(x.bits);
}
static inline double negate(double value)
{
    union { double d; uint64_t bits; } x={.d=value};
    x.bits^=1ull<<63;
    return x.d;
}
/* These two original entry points return in fa0. */
AT(gain_fraction) __attribute__((naked)) void gain_fraction(void)
{
    __asm__("slli a0,a0,16\n srai a0,a0,16\n j q8_float");
}
AT(q_fraction) __attribute__((naked)) void q_fraction(void)
{
    __asm__("j q8_float");
}
AT(fraction_body) __attribute__((naked)) void q8_float(void)
{
    __asm__("fcvt.s.w fa0,a0\n lui a5,0x106\n flw fa5,0x460(a5)\n fmul.s fa0,fa0,fa5\n ret");
}

typedef struct { double b0,b1,b2,a0,a1,a2; } Filter;
AT(filter_math) static void shelf(Filter *f,int high,double gain,double cosine,double beta)
{
    double plus=ADD(gain,1),minus=SUB(gain,1);
    double x=MUL(minus,cosine),y=MUL(plus,cosine);
    double numerator=high ? ADD(plus,x) : SUB(plus,x);
    double denominator=high ? SUB(plus,x) : ADD(plus,x);
    f->b0=MUL(ADD(numerator,beta),gain);
    f->b1=high ? MUL(MUL(gain,-2),ADD(minus,y)) : MUL(SUB(minus,y),ADD(gain,gain));
    f->b2=MUL(SUB(numerator,beta),gain);
    f->a0=ADD(beta,denominator);
    f->a1=high ? MUL(SUB(minus,y),2) : MUL(ADD(minus,y),-2);
    f->a2=SUB(denominator,beta);
}
AT(quantize) static int coefficient(double x,double a0)
{
    return double_to_int(MUL(DIV(x,a0),268435456.0));
}
/* The stock mode is a byte. Explicit-Q shelves have separate internal
   modes so old presets keep their original slope convention. */
enum { LOW_Q=0x101, HIGH_Q=0x103 };
AT(shelf_slope) static double shelf_slope(u32 mode,double gain,double q)
{
    double radicand=mode==LOW_Q || mode==HIGH_Q ? gain : ADD(gain,gain);
    return DIV(square_root(radicand),q);
}
AT(design_filter) void design_filter(int *out,int gain_q8,int frequency,u32 q8,u32 mode,u32 rate)
{
    double q=widen((float)q8/256.0f);
    double gain=power_value(10,DIV(widen((float)(int16_t)gain_q8/256.0f),40));
    double sine,cosine;
    angle_pair(widen((float)frequency*6.2831854820251465f/(float)rate),&sine,&cosine);
    double alpha=DIV(sine,ADD(q,q));
    Filter f;
    if (mode==1 || mode==3 || mode==LOW_Q || mode==HIGH_Q) {
        double slope=shelf_slope(mode,gain,q);
        shelf(&f,(u8)mode==3,gain,cosine,MUL(sine,slope));
    } else if (mode==2) {
        double scaled=MUL(gain,alpha),inverse=DIV(alpha,gain);
        f.b0=ADD(scaled,1);
        f.b1=f.a1=MUL(cosine,-2);
        f.b2=SUB(1,scaled);
        f.a0=ADD(inverse,1);
        f.a2=SUB(1,inverse);
    } else if (mode>=4 && mode<=7) {
        f.a0=ADD(alpha,1);
        f.a1=MUL(cosine,-2);
        f.a2=SUB(1,alpha);
        if (mode<=5) {
            double factor=mode==4 ? SUB(1,cosine) : ADD(cosine,1);
            f.b0=f.b2=MUL(factor,0.5);
            f.b1=mode==4 ? factor : negate(factor);
        } else if (mode==6) {
            f.b0=alpha; f.b1=0; f.b2=negate(alpha);
        } else {
            f.b0=f.a2; f.b1=f.a1; f.b2=f.a0;
        }
    } else {
        f.b0=f.a0=1;
        f.b1=f.b2=f.a1=f.a2=0;
    }
    double terms[5]={f.b0,f.b1,f.b2,negate(f.a1),negate(f.a2)};
    for (u32 i=0;i<5;i++) out[i]=coefficient(terms[i],f.a0);
}

#define FORMAT GP(0x15f64)
AT(init_multiplier) void init_multiplier(int level,int minimum,int maximum,u32 out)
{
    level=(int16_t)(level+HALF(FORMAT+182));
    if (level>maximum) level=maximum;
    if (level<minimum) level=minimum;
    u32 index=(maximum-level)/128;
    if (index>120) index=120;
    const double *table=(const double *)0x4800d3d0;
    REG(out)=double_to_count(table[index]);
}
AT(profile_flat) static void flat(int *out)
{
    out[0]=1<<28;
    for(int j=1;j<5;j++) out[j]=0;
}
AT(design_band) void design_band(u32 band,u32 base,u32 unused,u32 preset)
{
    (void)unused;
    static const u32 rates[]={44100,48000,88200,96000,176400,192000,352800,384000,705600,768000};
    if (!band) {
        HALF(FORMAT+182)=0;
        if (BYTE(GP(-0x738))) BYTE(GP(-0x738))=0;
    }
    u32 index=band+10*preset;
    u32 params=base+2*index;
    const Profile *profile=selected_profile();
    if ((int16_t)HALF(params+0x988)>256) BYTE(GP(-0x738))=1;
    for (u32 n=0;n<10;n++) {
        int *output=(int *)(GP(0x15bb4)-200*n+20*band);
        if(profile) {
            const Peak *k=profile->peaks+band;
            if(band<profile->count && n<8 && k->gain) {
                u32 type=k->q>>PROFILE_TYPE_SHIFT;
                u32 mode=type==BAND_LOW_SHELF ? LOW_Q : type==BAND_HIGH_SHELF ? HIGH_Q : 2;
                design_filter(output,k->gain,k->hz,k->q&PROFILE_Q_MASK,mode,rates[n]);
            } else flat(output);
        } else design_filter(output,HALF(params+0x988),HALF(params+0x7f8),HALF(params+0x8c0),
                      BYTE(base+0xa50+index),rates[n]);
    }
    if (band==9) {
        HALF(FORMAT+182)=profile ? -(profile->pad<<8) : BYTE(GP(-0x738)) ? 0xfb00 : 0;
        for (u32 ch=0;ch<2;ch++)
            init_multiplier(0,(int16_t)HALF(FORMAT+34),(int16_t)HALF(FORMAT+36),GP(0x153f4)+4*ch);
    }
}
extern u32 active_band_limit(void);
AT(apply_setting_impl) static void apply_setting_impl(u32 preset)
{
    /* Extended has its own flash preset. An empty slot plays flat. */
    if(selected_profile()) preset=1;
    else if(active_band_limit()==5) preset=0;
    BYTE(GP(-0x737))=preset;
    if (!preset) return;
    for (u32 band=0;band<10;band++) {
        u32 q=GP(0x16f1c)+2*band;
        if (!HALF(q)) HALF(q)=192;
        design_band(band,GP(0x1665c),0,(u8)(preset-1));
    }
}

AT(apply_setting) void apply_setting(u32 preset) { apply_setting_impl(preset); }
