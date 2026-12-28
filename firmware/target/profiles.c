#include "device.h"
#include "../descriptors.inc"

#define PROFILE GP(0x153c4)
#define CONTROL_IF REG(PROFILE+12)
#define PLAY_IF REG(PROFILE+16)
#define CAP_IF REG(PROFILE+20)
#define HID_IF REG(PROFILE+24)
#define DEVICE GP(0x1b264)
#define QUALIFIER GP(0x1b258)
#define USB 0x200d0000u
_Static_assert(sizeof(legacy_playback)==203 && sizeof(legacy_duplex)==329,"UAC1 lengths");
_Static_assert(sizeof(playback)==343 && sizeof(duplex)==495 && sizeof(hid_only)==41,"UAC2 lengths");

/* Configuration templates contain a 9-byte header and 32-byte HID function.
   Interface IDs are runtime settings. Patch every alternate, the collection
   header (UAC1) or interface association (UAC2), and bNumInterfaces. */
AT(profile_helpers) static void copy_config(u32 out,const u8 *src,u32 length,u32 last)
{
    for (u32 i=0;i<length;i++) BYTE(out+i)=src[i];
    BYTE(out+4)=last+1;
    BYTE(out+11)=HID_IF;
}

AT(build_hid) void build_hid(u32 out)
{
    copy_config(out,hid_only,sizeof(hid_only),HID_IF);
}
AT(build_playback) void build_playback(u32 out)
{
    copy_config(out,playback,sizeof(playback),PLAY_IF);
    BYTE(out+43)=CONTROL_IF;
    BYTE(out+44)=PLAY_IF;
    BYTE(out+51)=CONTROL_IF;
    BYTE(out+124)=PLAY_IF;
    for (u32 i=133;i<=292;i+=53) BYTE(out+i)=PLAY_IF;
}
AT(build_duplex) void build_duplex(u32 out)
{
    copy_config(out,duplex,sizeof(duplex),CAP_IF);
    BYTE(out+43)=CONTROL_IF;
    BYTE(out+44)=CAP_IF;
    BYTE(out+51)=CONTROL_IF;
    BYTE(out+175)=PLAY_IF;
    for (u32 i=184;i<=343;i+=53) BYTE(out+i)=PLAY_IF;
    BYTE(out+396)=CAP_IF;
    BYTE(out+405)=CAP_IF;
    BYTE(out+451)=CAP_IF;
}
AT(profile_helpers) static void build_legacy(u32 out,u32 input)
{
    if (input) {
        copy_config(out,legacy_duplex,sizeof(legacy_duplex),CAP_IF);
        BYTE(out+57)=CAP_IF-1;
        BYTE(out+58)=CAP_IF;
        BYTE(out+59)=PLAY_IF;
        BYTE(out+123)=PLAY_IF;
        BYTE(out+132)=PLAY_IF;
        BYTE(out+184)=PLAY_IF;
        BYTE(out+236)=CAP_IF;
        BYTE(out+245)=CAP_IF;
        BYTE(out+288)=CAP_IF;
    } else {
        copy_config(out,legacy_playback,sizeof(legacy_playback),PLAY_IF);
        BYTE(out+57)=PLAY_IF-1;
        BYTE(out+58)=PLAY_IF;
        BYTE(out+92)=PLAY_IF;
        BYTE(out+101)=PLAY_IF;
        BYTE(out+153)=PLAY_IF;
    }
    BYTE(out+43)=CONTROL_IF;
}

AT(profile_helpers) static u32 construct_profile(u32 high)
{
    u32 speed=BYTE(USB+1)&16;
    BYTE(DEVICE)=18;
    BYTE(DEVICE+1)=1;
    HALF(DEVICE+2)=0x200;
    BYTE(DEVICE+7)=64;
    HALF(DEVICE+8)=0x3302;
    HALF(DEVICE+10)=0x43e8;
    HALF(DEVICE+12)=1;
    BYTE(DEVICE+14)=1;
    BYTE(DEVICE+15)=2;
    BYTE(DEVICE+16)=3;
    BYTE(QUALIFIER)=10;
    BYTE(QUALIFIER+1)=6;
    HALF(QUALIFIER+2)=0x200;
    BYTE(QUALIFIER+7)=64;
    BYTE(QUALIFIER+9)=0;
    BYTE(DEVICE+4)=high ? 0xef : 0;
    BYTE(DEVICE+5)=high ? 2 : 0;
    BYTE(DEVICE+6)=high;
    BYTE(DEVICE+17)=1;
    BYTE(QUALIFIER+4)=0;
    BYTE(QUALIFIER+5)=0;
    BYTE(QUALIFIER+6)=0;
    BYTE(QUALIFIER+8)=1;

    u32 group=REG(PROFILE+4)==1 ? REG(PROFILE) : 0;
    if (group==1 || group==2) {
        u32 out=high ? GP(0x16434) : GP(0x16144);
        REG(GP(0x1b278))=out;
        if (high) build_duplex(out);
        else build_legacy(out,1);
    } else if (group==3 || group==4) {
        u32 out=high ? GP(0x162dc) : GP(0x16078);
        REG(GP(0x1b27c))=out;
        if (high) build_playback(out);
        else build_legacy(out,0);
    } else {
        REG(GP(0x1b280))=GP(0x1b348);
        build_hid(GP(0x1b348));
    }
    if (high) REG(GP(-0x68a0))=0x04090304; /* English (United States) */
    return speed;
}
AT(descriptors_full) u32 descriptors_full(void) { return construct_profile(0); }
AT(descriptors_high) u32 descriptors_high(void) { return construct_profile(1); }
