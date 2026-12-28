/* Software binary64 helpers. The bridge passes doubles in integer pairs.
   Work with the bits directly so these routines never call themselves
   via compiler-generated soft-float operations. */
#include "device.h"
typedef uint64_t U;
typedef union { U bits; double d; } Number;
#define SIGN (1ull<<63)
#define ONE (1ull<<52)
#define INF (2047ull<<52)
#define NAN_VALUE (SIGN|INF|(ONE>>1))
#define MAG(x) ((x)&~SIGN)
#define EXP(x) ((int)((x)>>52)&2047)
#define FRAC(x) ((x)&(ONE-1))
#define AS_DOUBLE(x) ((Number){.bits=(x)}.d)
#define BITS(x) ((Number){.d=(x)}.bits)

/* Keep the lost low bits as a single sticky bit for rounding. */
AT(jam) static U jam(U x,u32 n)
{
    if (!n) return x;
    if (n>=64) return x!=0;
    return (x>>n)|((x<<(64-n))!=0);
}
AT(normalize) static U normalize(U bits,int *exponent)
{
    int e=EXP(bits);
    U m=FRAC(bits);
    if (e) m|=ONE;
    else {
        e=1;
        while (m && m<ONE) { m<<=1; e--; }
    }
    *exponent=e;
    return m;
}
/* m has three rounding bits. e is biased by 1023. */
AT(pack_number) static U pack_number(U sign,int e,U m)
{
    if (!m) return sign;
    if (m>=16*ONE) { m=jam(m,1); e++; }
    while (m<8*ONE && e>1) { m<<=1; e--; }
    if (e<1) { m=jam(m,1-e); e=1; }
    if (e>=2047) return sign|INF;
    U rounded=(m+3+((m>>3)&1))>>3;
    return sign|(((U)(e-1)<<52)+rounded);
}
AT(add_double) double add_double(double x,double y)
{
    U a=BITS(x),b=BITS(y);
    if (MAG(a)<MAG(b)) { U t=a; a=b; b=t; }
    if (MAG(a)>=INF) {
        if (MAG(a)>INF || (MAG(b)==INF && a!=b)) return AS_DOUBLE(NAN_VALUE);
        return AS_DOUBLE(a);
    }
    U sign=a&SIGN;
    if (!MAG(b)) return AS_DOUBLE(a==SIGN && !b ? 0 : a);
    int ea,eb;
    U ma=normalize(a,&ea)<<3;
    U mb=normalize(b,&eb)<<3;
    mb=jam(mb,ea-eb);
    U result=(a^b)&SIGN ? ma-mb : ma+mb;
    return AS_DOUBLE(result ? pack_number(sign,ea,result) : 0);
}
AT(subtract_impl) double subtract_impl(double a,double b)
{
    return add_double(a,AS_DOUBLE(BITS(b)^SIGN));
}
/* Original adjacent ABI entries leave six and four bytes for the jumps. */
AT(subtract_double) __attribute__((naked)) double subtract_double(double,double)
{ __asm__("j subtract_impl"); }

/* A 53 by 53 bit product represented as four base-2^32 limbs.
   Keep the top 56 or 57 bits and fold the discarded 49 into bit 0. */
AT(wide_product) static U wide_product(U x,U y)
{
    U low=(U)(u32)x*(u32)y;
    U mid=(U)(u32)x*(u32)(y>>32)+(U)(u32)y*(u32)(x>>32)+(low>>32);
    U high=(x>>32)*(y>>32)+(mid>>32);
    return (high<<15)|((u32)mid>>17)|(((u32)low|(mid&0x1ffff))!=0);
}
AT(multiply_double) double multiply_double(double x,double y)
{
    U a=BITS(x),b=BITS(y),sign=(a^b)&SIGN;
    a=MAG(a); b=MAG(b);
    if (a>INF || b>INF || (a==INF && !b) || (b==INF && !a)) return AS_DOUBLE(NAN_VALUE);
    if (a==INF || b==INF) return AS_DOUBLE(sign|INF);
    if (!a || !b) return AS_DOUBLE(sign);
    int ea,eb;
    U ma=normalize(a,&ea),mb=normalize(b,&eb);
    return AS_DOUBLE(pack_number(sign,ea+eb-1023,wide_product(ma,mb)));
}
AT(divide_double) double divide_double(double x,double y)
{
    U a=BITS(x),b=BITS(y),sign=(a^b)&SIGN;
    a=MAG(a); b=MAG(b);
    if (a>INF || b>INF || (a==INF && b==INF) || (!a && !b)) return AS_DOUBLE(NAN_VALUE);
    if (a==INF || !b) return AS_DOUBLE(sign|INF);
    if (!a || b==INF) return AS_DOUBLE(sign);
    int ea,eb;
    U r=normalize(a,&ea),d=normalize(b,&eb),q=0;
    if (r<d) { r<<=1; ea--; }
    for (u32 i=0;i<56;i++) {
        q<<=1;
        if (r>=d) { r-=d; q++; }
        r<<=1;
    }
    return AS_DOUBLE(pack_number(sign,ea-eb+1023,q|(r!=0)));
}

AT(leading_zeroes) u32 leading_zeroes(u32 x)
{
    if (!x) return 32;
    u32 n=0;
    while (!(x>>31)) { x<<=1; n++; }
    return n;
}
AT(count_to_double) double count_to_double(u32 x)
{
    if (!x) return AS_DOUBLE(0);
    u32 n=leading_zeroes(x);
    return AS_DOUBLE(((U)(1053-n)<<52)+((U)x<<(21+n)));
}
AT(int_to_double) double int_to_double(int x)
{
    U bits=BITS(count_to_double(x<0 ? 0u-(u32)x : (u32)x));
    return AS_DOUBLE(x<0 ? bits|SIGN : bits);
}
AT(convert_body) static u32 convert(U x,int uns)
{
    int shift=1054-EXP(x);
    if (shift<1-uns) {
        if (x>INF) return 0x80000000;
        return uns ? ~0u : 0x7fffffff;
    }
    if (shift>=32) return 0;
    u32 mag=(0x80000000u|(u32)(x>>21))>>shift;
    return x&SIGN ? 0u-mag : mag;
}
AT(double_to_count) u32 double_to_count(double x) { return convert(BITS(x),1); }
AT(double_to_int) int double_to_int(double x) { return (int)convert(BITS(x),0); }

AT(widen_body) double widen_body(u32 raw)
{
    U sign=(U)(raw>>31)<<63;
    u32 m=raw&0x7fffff;
    int e=(raw>>23)&255;
    if (e==255) return AS_DOUBLE(m ? NAN_VALUE : sign|INF);
    if (!e) {
        if (!m) return AS_DOUBLE(sign);
        e=1;
        while (m<0x800000) { m<<=1; e--; }
        m&=0x7fffff;
    }
    return AS_DOUBLE(sign|((U)(e+896)<<52)|((U)m<<29));
}
/* The vendor compiler passes this one argument in fa0. */
AT(widen_float) __attribute__((naked)) void widen_float(void)
{ __asm__("fmv.x.w a0,fa0\n j widen_body"); }

int unordered_double(double,double);
AT(unordered_double_impl) static int unordered_double_impl(double a,double b)
{
    return MAG(BITS(a))>INF || MAG(BITS(b))>INF;
}
AT(less_double) int less_double(double a,double b)
{
    U x=BITS(a),y=BITS(b);
    if (unordered_double(a,b)) return 1;
    if ((x^y)&SIGN) {
        if (!MAG(x|y)) return 0;
        return (x>>32) ? (int)(x>>32) : 1;
    }
    U delta=x&SIGN ? y-x : x-y;
    return (delta>>32) ? (int)(delta>>32) : delta!=0;
}
AT(greater_impl) int greater_impl(double a,double b)
{
    if (unordered_double(a,b)) return -1;
    return less_double(a,b);
}
AT(greater_double) __attribute__((naked)) int greater_double(double,double)
{ __asm__("j greater_impl"); }

AT(unordered_double) int unordered_double(double a,double b) { return unordered_double_impl(a,b); }

/* RV32 has only word shifts. GCC only calls these with n in 0..63. */
AT(pair_shifts) U __ashldi3(U x,u32 n)
{
    if (!n) return x;
    u32 lo=x,hi=x>>32;
    if (n>=32) return (U)(lo<<(n-32))<<32;
    return ((U)((hi<<n)|(lo>>(32-n)))<<32)|(lo<<n);
}
AT(pair_shifts) U __lshrdi3(U x,u32 n)
{
    if (!n) return x;
    u32 lo=x,hi=x>>32;
    if (n>=32) return hi>>(n-32);
    return ((U)(hi>>n)<<32)|(lo>>n)|(hi<<(32-n));
}
