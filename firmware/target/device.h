#pragma once
#include "stream.h"
#define GP(off) (0x106c18u+(off))
#define HALF(p) (*(volatile uint16_t *)(uintptr_t)(p))
#define AT(name) __attribute__((section("." #name),noinline))
typedef unsigned u32;
typedef uint8_t u8;
void delay_ticks(u32);
void apply_setting(u32);
void usb_address(u32);
void select_endpoint(u32);

/* The input ring holds one expanded 32-bit word per channel sample. */
u32 is_silence(u32 data, u32 bytes, u32 mode);
void convert_payload(u32 data, u32 bits, u32 words);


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
