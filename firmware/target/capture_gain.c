#include "device.h"
#define ADC(n) REG(0x20120000+(n))
AT(capture_level) void capture_level(int value,int unused,int minimum,u32 channel)
{
    (void)unused;
    int level=(int16_t)(value+HALF(GP(0x16654))+HALF(GP(0x1601c))-minimum);
    if(level<0) level=0;
    u32 coarse=level/1536;
    u32 a=ADC(128),b=ADC(136);
    if(channel!=0 && channel!=1 && channel!=4) return;
    u32 fine;
    if(coarse<=5) {
        fine=3+(level%1536+192)/384;
        coarse+=2;
    } else {
        coarse=7;
        fine=(3+(level-7488)/384)&15;
    }
    u32 shift=channel==1?12:4;
    u32 mask=channel==4?0xf0f0:15u<<shift;
    u32 scale=channel==4?0x1010:1u<<shift;
    ADC(128)=(a&~mask)|(coarse*scale);
    ADC(136)=(b&~mask)|(fine*scale);
}
AT(capture_pack_impl) static int capture_pack_impl(u32 p)
{
    ADC(48)=((u32)BYTE(p)<<24)|(BYTE(p+1)<<16)|(BYTE(p+2)<<8)|
            (BYTE(p+3)<<4)|REG(p+4)|REG(p+8)|BYTE(p+12);
    return 0;
}
AT(body21) void body21(void) { if(ADC(28)&1) ADC(28)|=1; }

AT(capture_pack) int capture_pack(u32 p) { return capture_pack_impl(p); }
