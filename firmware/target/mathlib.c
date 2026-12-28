#include "device.h"
typedef uint64_t U;
typedef union { double d; U u; } Double;
#define SIGN (1ull<<63)
#define INF (2047ull<<52)
#define ONE (1ull<<52)
#define RAW(x) ((Double){.d=(x)}.u)
#define REAL(x) ((Double){.u=(x)}.d)
#define ABS(x) (RAW(x)&~SIGN)
#define NEG(x) REAL(RAW(x)^SIGN)
#define CONSTANT(offset) (*(const double *)(0x48000000u+(offset)))
extern double add_double(double,double),subtract_double(double,double);
extern double multiply_double(double,double),divide_double(double,double);
extern int reduce_angle(double,double *);
#define ADD add_double
#define SUB subtract_double
#define MUL multiply_double
#define DIV divide_double

/* The RAM initializer and key-list code use the same fill operation. */
AT(clear_key) u32 clear_key(u32 p,u32 value,u32 length)
{
    u32 start=p;
    if (length>=16) {
        while (p&3) { BYTE(p++)=value; length--; }
        u32 fill=(u8)value*0x01010101u;
        while (length>=4) { REG(p)=fill; p+=4; length-=4; }
    }
    while (length--) BYTE(p++)=value;
    return start;
}
AT(root_bits) double root_bits(double x)
{
    U bits=RAW(x);
    if (ABS(x)>=INF) return ADD(MUL(x,x),x);
    if (!ABS(x)) return x;
    if (bits&SIGN) return DIV(0,0);
    int e=(int)(bits>>52);
    U m=bits&(ONE-1);
    if (e) m|=ONE;
    else {
        e=1;
        while (m<ONE) { m<<=1; e--; }
    }
    e-=1023;
    if (e&1) { m<<=1; e--; }
    /* Square root by pairs of radicand bits. After the last step,
       r is the exact remainder relative to the 53-bit integer root. */
    U root=0,r=0;
    for (int i=0;i<53;i++) {
        r=(r<<2)|((m>>52)&3);
        m<<=2;
        U trial=(root<<2)|1;
        root<<=1;
        if (r>=trial) { r-=trial; root++; }
    }
    if (r>root) root++;
    return REAL(((U)(e/2+1022)<<52)+root);
}
AT(square_root) double square_root(double x)
{
    double result=root_bits(x);
    int mode=REG(GP(-0x76c));
    if (mode!=-1 && (RAW(x)&SIGN) && ABS(x) && ABS(x)<=INF) {
        REG(GP(-0x6d0))=33;
        if (!mode) return 0;
    }
    return result;
}
AT(no_math_hook) int no_math_hook(void) { return 0; }
AT(math_aux) double math_error_entry(double value,int code)
{
    REG(GP(-0x6d0))=code;
    return value;
}
AT(math_error) __attribute__((naked)) double math_error(double,int)
{ __asm__("j math_error_entry"); }
AT(scaled_error) double scaled_error(int negative,u32 lo,u32 hi)
{
    double x=REAL(((U)hi<<32)|lo);
    return math_error(MUL(x,negative ? NEG(x) : x),34);
}
double tiny_error(int negative);
AT(tiny_error_body) static double tiny_error_body(int negative)
{ return scaled_error(negative,REG(0x4800f550),REG(0x4800f554)); }
double huge_error(int negative);
AT(huge_error_body) static double huge_error_body(int negative)
{ return scaled_error(negative,REG(0x4800f558),REG(0x4800f55c)); }
AT(pole_error) double pole_error(int negative)
{ return math_error(DIV(negative ? -1.0 : 1.0,0),34); }
double domain_error(double x);
AT(domain_error_body) static double domain_error_body(double x)
{
    double diff=SUB(x,x),nan=DIV(diff,diff);
    return ABS(x)>INF ? nan : math_error(nan,33);
}
AT(zero_check) double zero_check(double x) { return ABS(x) ? x : math_error(x,34); }
AT(range_check) double range_check(double x) { return ABS(x)==INF ? math_error(x,34) : x; }
AT(absolute_value) double absolute_value(double x) { return REAL(ABS(x)); }
AT(round_down) double round_down(double x)
{
    int e=(int)(ABS(x)>>52)-1023;
    if (e==1024) return ADD(x,x);
    if (e>=52 || !ABS(x)) return x;
    if (e<0) return RAW(x)&SIGN ? -1.0 : 0.0;
    U mask=(ONE-1)>>e;
    U bits=RAW(x);
    if ((bits&SIGN) && (bits&mask)) bits+=mask+1;
    return REAL(bits&~mask);
}
AT(scale_power) double scale_power(double x,int n)
{
    int e=(int)(ABS(x)>>52);
    if (!e) {
        if (!ABS(x)) return x;
        x=MUL(x,CONSTANT(0xf820));
        e=(int)(ABS(x)>>52)-54;
    }
    if (e==2047) return ADD(x,x);
    U fraction=RAW(x)&~INF;
    if (n>2046-e) return REAL((fraction&SIGN)|INF);
    if (n<=-54-e) return REAL(fraction&SIGN);
    e+=n;
    if (e>0) return REAL(fraction|((U)e<<52));
    return MUL(REAL(fraction|((U)(e+54)<<52)),CONSTANT(0xf840));
}

/* Reduced angles use the original polynomial constants in flash.
   tail carries the low part of the reduced angle. */
double sin_kernel(double x,double tail,int corrected);
AT(sin_kernel_body) static double sin_kernel_body(double x,double tail,int corrected)
{
    if ((ABS(x)>>32)<0x3e400000) return x;
    double z=MUL(x,x),v=MUL(z,x);
    double r=SUB(MUL(z,CONSTANT(0xf7e8)),CONSTANT(0xf7f0));
    r=ADD(MUL(r,z),CONSTANT(0xf7f8));
    r=SUB(MUL(r,z),CONSTANT(0xf800));
    r=ADD(MUL(r,z),CONSTANT(0xf808));
    if (!corrected) return ADD(x,MUL(v,SUB(MUL(z,r),CONSTANT(0xf810))));
    double error=SUB(MUL(z,SUB(MUL(tail,0.5),MUL(v,r))),tail);
    return SUB(x,ADD(error,MUL(v,CONSTANT(0xf810))));
}
AT(cos_kernel) double cos_kernel(double x,double tail)
{
    u32 high=ABS(x)>>32;
    if (high<0x3e400000) return 1;
    double z=MUL(x,x);
    double r=ADD(MUL(z,CONSTANT(0xf748)),CONSTANT(0xf750));
    r=SUB(MUL(r,z),CONSTANT(0xf758));
    r=ADD(MUL(r,z),CONSTANT(0xf760));
    r=SUB(MUL(r,z),CONSTANT(0xf768));
    r=ADD(MUL(r,z),CONSTANT(0xf770));
    r=MUL(r,z);
    double offset=high<=0x3fd33332 ? 0.0 : high>0x3fe90000 ? 0.28125 : REAL((U)(high-0x200000)<<32);
    double small=SUB(MUL(z,0.5),offset);
    return SUB(SUB(1,offset),SUB(small,SUB(MUL(z,r),MUL(x,tail))));
}
AT(trig_body) static double evaluate_angle(double x,u32 cosine_mode)
{
    u32 high=ABS(x)>>32;
    if (high>=0x7ff00000) return SUB(x,x);
    double parts[2]={x,0};
    int reduced=high>0x3fe921fb;
    u32 quadrant=cosine_mode;
    if (reduced) quadrant+=reduce_angle(x,parts);
    double v=(quadrant&1) ? cos_kernel(parts[0],parts[1]) : sin_kernel(parts[0],parts[1],reduced);
    return quadrant&2 ? NEG(v) : v;
}
AT(cosine) double cosine(double x) { return evaluate_angle(x,1); }
AT(sine) double sine(double x) { return evaluate_angle(x,0); }
AT(pair_body) static void pair_body(double x,double *s,double *c)
{
    *s=sine(x);
    *c=cosine(x);
}
AT(angle_pair) void angle_pair(double x,double *s,double *c) { pair_body(x,s,c); }

AT(tiny_error) double tiny_error(int negative) { return tiny_error_body(negative); }

AT(huge_error) double huge_error(int negative) { return huge_error_body(negative); }

AT(domain_error) double domain_error(double x) { return domain_error_body(x); }

AT(sin_kernel) double sin_kernel(double x,double tail,int corrected) { return sin_kernel_body(x,tail,corrected); }
