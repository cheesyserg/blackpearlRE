#include "device.h"
typedef uint64_t U;
typedef union { double d; U u; } Double;
#define SIGN (1ull<<63)
#define INF (2047ull<<52)
#define ONE (1ull<<52)
#define RAW(x) ((Double){.d=(x)}.u)
#define REAL(x) ((Double){.u=(x)}.d)
#define ABS(x) (RAW(x)&~SIGN)
#define HIGH(x) ((u32)(ABS(x)>>32))
#define NEG(x) REAL(RAW(x)^SIGN)
#define C(offset) (*(const double *)(0x48000000u+(offset)))
extern double scale_power(double,int),round_down(double);
extern double domain_error(double),pole_error(int),huge_error(int),tiny_error(int),range_check(double),zero_check(double);

/* Select one of 128 intervals. Split the mantissa to retain the error
   of the first multiply in the low part of the logarithm. */
AT(logarithm) static double logarithm(double x,double *tail)
{
    U raw=RAW(x);
    int adjust=0;
    if (raw<ONE) {
        raw=RAW(x*0x1p52);
        adjust=-52;
    }
    U relative=raw-0x3fe6955500000000ull;
    u32 index=(relative>>45)&127;
    int k=((int64_t)relative>>52)+adjust;
    const double *tab=(const double *)0x4800dcd8+4*index;
    double z=REAL(raw-(relative&0xfff0000000000000ull));
    double high=REAL(RAW(z)&0xffffffff00000000ull);
    double rh=tab[0]*high-1,rl=(z-high)*tab[0];
    double r=rh+rl;
    double t=k*C(0xdc90)+tab[2],u=r+t;
    double half=-0.5*r,square=r*half,short_half=-0.5*rh;
    double correction=short_half*rh;
    double sum=u+correction;
    double poly=(C(0xdcc8)+r*C(0xdcd0))*square;
    poly=(poly+(C(0xdcb8)+r*C(0xdcc0)))*square;
    poly=(poly+(C(0xdca8)+r*C(0xdcb0)))*(r*square);
    double error=k*C(0xdc98)+tab[3];
    error+=(t-u)+r;
    error+=(half+short_half)*rl;
    error+=(u-sum)+correction;
    error+=poly;
    double result=sum+error;
    *tail=(sum-result)+error;
    return result;
}
AT(exponential) static double exponential(double x,double tail,int negative)
{
    if (ABS(x)<RAW(0x1p-54)) return negative ? -1 : 1;
    if (ABS(x)>=RAW(1024.0)) return RAW(x)&SIGN ? tiny_error(negative) : huge_error(negative);
    double rounded=x*C(0xece0)+C(0xece8);
    double n=rounded-C(0xece8);
    double r=tail+((n*C(0xecf0)+x)+n*C(0xecf8));
    u32 index=(u32)RAW(rounded)&127;
    const double *pair=(const double *)0x4800ed50+2*index;
    double r2=r*r;
    double p=(C(0xed00)+r*C(0xed08))*r2+(r+pair[0]);
    p+=(C(0xed10)+r*C(0xed18))*(r2*r2);
    int exponent=(int)n>>7;
    U bits=RAW(pair[1])+((U)index<<45);
    double base=REAL(bits|(negative ? SIGN : 0));
    if (exponent>1023) return range_check(scale_power(base+base*p,exponent));
    if (exponent< -1022) return zero_check(scale_power(base+base*p,exponent));
    base=REAL(RAW(base)+((U)exponent<<52));
    return base*p+base;
}
AT(power_sign) static int exponent_sign(U ay)
{
    int e=(int)(ay>>52)-1023;
    if (e<0) return -1;
    if (e>52) return 0;
    U unit=1ull<<(52-e);
    if (ay&(unit-1)) return -1;
    return !!(unit&(ay|ONE));
}
AT(power_body) static double power_body(double x,double y)
{
    U ax=ABS(x),ay=ABS(y);
    if (!ay || RAW(x)==ONE*1023) return 1;
    if (ax>INF || ay>INF) return x+y;
    int reciprocal=!!(RAW(y)&SIGN);
    if (ay==INF) {
        if (ax==RAW(1.0)) return 1;
        return REAL(((ax>RAW(1.0))^reciprocal) ? INF : 0);
    }
    int negative=0;
    if (RAW(x)&SIGN) {
        int parity=exponent_sign(ay);
        if (parity<0 && ax && ax!=INF) return domain_error(x);
        negative=parity>0;
    }
    if (!ax || ax==INF) {
        if (!ax && reciprocal) return pole_error(negative);
        return REAL((negative ? SIGN : 0)|(((ax==INF)^reciprocal) ? INF : 0));
    }
    if (ax==RAW(1.0)) return negative ? -1 : 1;
    if (ay<RAW(0x1p-65)) return 1;
    if (ay>=RAW(0x1p63)) return ((ax>RAW(1.0))^reciprocal) ? huge_error(0) : tiny_error(0);
    double tail;
    double logx=logarithm(REAL(ax),&tail);
    double hi=REAL(RAW(logx)&~0x7ffffffull),yh=REAL(RAW(y)&~0x7ffffffull);
    return exponential(hi*yh,(tail+(logx-hi))*y+(y-yh)*hi,negative);
}

/* The large-angle reducer works in base 2^24, convolving the input
   digits with successive words of 2/pi. The caller requests two parts. */
AT(reduce_large) int reduce_large(const double *digits,double *out,int exponent,int count,
                                 int precision,const int *inv)
{
    int start=exponent<3 ? 0 : (exponent-3)/24;
    int shift=exponent-24*(start+1);
    int terms=((const int *)0x4800f7d8)[precision];
    int last=terms;
    int chunks[24];
    double q[24],parts[24];
    int n=0,complement=0;
    double z;
    for (;;) {
        for (int i=0;i<=last;i++) {
            double sum=0;
            for (int j=0;j<count;j++) {
                int k=start+i-j;
                if (k>=0) sum+=digits[j]*inv[k];
            }
            q[i]=sum;
        }
        z=q[last];
        for (int i=0;i<last;i++) {
            int carry=(int)(z*0x1p-24);
            chunks[i]=(int)(z-carry*0x1p24);
            z=q[last-1-i]+carry;
        }
        z=scale_power(z,shift);
        z-=8*round_down(z*0.125);
        n=(int)z;
        z-=n;
        complement=0;
        if (shift>0) {
            int high=chunks[last-1]>>(24-shift);
            n+=high;
            chunks[last-1]-=high<<(24-shift);
            complement=chunks[last-1]>>(23-shift);
        } else if (!shift) complement=chunks[last-1]>>23;
        else if (z>=0.5) complement=2;
        if (complement) {
            n++;
            int carry=0;
            for (int i=0;i<last;i++) {
                int v=chunks[i];
                if (carry) chunks[i]=0xffffff-v;
                else if (v) { carry=1; chunks[i]=0x1000000-v; }
            }
            if (shift>0) chunks[last-1]&=0xffffff>>shift;
            if (complement==2) {
                z=1-z;
                if (carry) z-=scale_power(1,shift);
            }
        }
        if (z!=0) break;
        int any=0;
        for (int i=last-1;i>=terms;i--) any|=chunks[i];
        if (any || last>=21) break;
        last++;
    }
    if (z==0) {
        do { last--; shift-=24; } while (last>0 && !chunks[last]);
    } else {
        z=scale_power(z,-shift);
        if (z>=0x1p24) {
            int high=(int)(z*0x1p-24);
            chunks[last++]=(int)(z-high*0x1p24);
            shift+=24;
            z=high;
        }
        chunks[last]=(int)z;
    }
    double weight=scale_power(1,shift);
    for (int i=last;i>=0;i--) { q[i]=weight*chunks[i]; weight*=0x1p-24; }
    for (int i=last;i>=0;i--) {
        double sum=0;
        for (int j=0;j<=terms && j<=last-i;j++) sum+=C(0xf798+8*j)*q[i+j];
        parts[last-i]=sum;
    }
    double sum=0;
    for (int i=last;i>=0;i--) sum+=parts[i];
    out[0]=complement ? NEG(sum) : sum;
    if (precision) {
        double low=parts[0]-sum;
        for (int i=1;i<=last;i++) low+=parts[i];
        out[1]=complement ? NEG(low) : low;
    }
    return n&7;
}
AT(reduce_angle) int reduce_angle(double x,double *out)
{
    u32 high=HIGH(x);
    if (high<=0x3fe921fb) { out[0]=x; out[1]=0; return 0; }
    double mag=REAL(ABS(x));
    int n;
    if (high<=0x413921fb) {
        n=(int)(mag*C(0xf588)+0.5);
        double r=mag-n*C(0xf568),w=n*C(0xf570);
        double first=r-w;
        if (n>=32 || high==REG(0x4800f5b0+4*(n-1))) {
            if ((high>>20)-(HIGH(first)>>20)>16) {
                double t=r,delta=n*C(0xf578);
                r=t-delta;
                w=n*C(0xf580)-((t-r)-delta);
                first=r-w;
                if ((high>>20)-(HIGH(first)>>20)>49) {
                    t=r; delta=n*C(0xf598);
                    r=t-delta;
                    w=n*C(0xf5a0)-((t-r)-delta);
                    first=r-w;
                }
            }
        }
        out[0]=first;
        out[1]=(r-first)-w;
    } else {
        if (ABS(x)>=INF) { out[0]=out[1]=x-x; return 0; }
        int e=(int)(high>>20)-1046;
        double digits[3],v=REAL(ABS(x)-((U)e<<52));
        for (int i=0;i<2;i++) { digits[i]=(int)v; v=(v-digits[i])*0x1p24; }
        digits[2]=v;
        int count=v!=0 ? 3 : digits[1]!=0 ? 2 : 1;
        n=reduce_large(digits,out,e,count,2,(const int *)0x4800f630);
    }
    if (!(RAW(x)&SIGN)) return n;
    out[0]=NEG(out[0]); out[1]=NEG(out[1]);
    return -n;
}

AT(power_value) double power_value(double x,double y) { return power_body(x,y); }
