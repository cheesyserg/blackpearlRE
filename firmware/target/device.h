#pragma once
#include "stream.h"
#define GP(off) (0x106c18u+(off))
#define HALF(p) (*(volatile uint16_t *)(uintptr_t)(p))
#define AT(name) __attribute__((section("." #name),noinline))
typedef unsigned u32;
typedef uint8_t u8;
enum { PCM_HELD=5 };
extern volatile u8 power_policy, pcm_pending;
void idle_pcm(u32 play);
void pcm_status(u32 ready);
void delay_ticks(u32);
void apply_setting(u32);
void usb_address(u32);
void select_endpoint(u32);

/* Zero follows the host. 1..121 select 0..120 half-dB attenuation steps. */
extern volatile u8 dac_level, host_mute;
u32 playback_option(u32);
void volume_report(u32 packet,u32 report,u32 direction);
void volume_step(int direction);
void refresh_volume(void);
int direct_code(int trim);
void set_levels(u32 first,u32 last);
int volume_code(int,int,int,u32,int);
#define VOL_TAG 0x014c4f56u

/* The input ring holds one expanded 32-bit word per channel sample. */
u32 is_silence(u32 data, u32 bytes, u32 mode);
void convert_payload(u32 data, u32 bits, u32 words);


/* Packed user profiles use the upper three Q bits for the filter type.
   Existing untagged Q8.8 values are peaking filters. */
enum { PROFILE_Q_MASK=8191, PROFILE_TYPE_SHIFT=13, BAND_PEAK=0,
       BAND_LOW_SHELF=1, BAND_HIGH_SHELF=2 };
typedef struct { uint16_t hz,q; int16_t gain; } Peak;
typedef struct {
    u8 name[56];
    Peak peaks[10];
    u8 count,active,pad,length;
    u32 magic,check;
} Profile;
_Static_assert(sizeof(Profile)==128,"profile wire layout");
const Profile *selected_profile(void);
void restore_profile(void);

void restore_dsp(void);
void prepare_usb_identity(void);
