#include "device.h"

/* The Andes DSP opcodes are longer than standard GNU as expects for
   opcode 0x7f. Preserve the five signed products in the a1:a0 accumulator
   and the final output shift exactly, including target rounding. */
static inline uint64_t accumulate(uint64_t acc,u32 sample,u32 coefficient)
{
    register uint64_t sum __asm__("a0")=acc;
    register u32 x __asm__("a7")=sample;
    register u32 k __asm__("s4")=coefficient;
    __asm__(".4byte 0x8548957f" : "+r"(sum) : "r"(x),"r"(k));
    return sum;
}
static inline u32 narrow(u32 value)
{
    register u32 src __asm__("t3")=value;
    register u32 dst __asm__("a2");
    __asm__(".4byte 0xd48e167f" : "=r"(dst) : "r"(src));
    return dst;
}

typedef struct { u32 x1,x2,y1,y2,residue; } History;
AT(biquad_body) static void filter_block(u32 count,const u32 *in,u32 *out,
                                         const u32 *coeff,History *h)
{
    History s=*h;
    uint64_t carry=(uint64_t)(int64_t)(int32_t)s.residue;
    for (u32 i=0;i<count;i++) {
        u32 x=in[i]<<8;
        uint64_t sum=accumulate(carry,x,coeff[0]);
        sum=accumulate(sum,s.x1,coeff[1]);
        sum=accumulate(sum,s.x2,coeff[2]);
        sum=accumulate(sum,s.y1,coeff[3]);
        sum=accumulate(sum,s.y2,coeff[4]);
        s.x2=s.x1;
        s.x1=x;
        s.y2=s.y1;
        s.y1=(u32)(sum>>30);
        out[i]=narrow(s.y1);
        carry=sum&0x3fffffffu;
    }
    s.residue=(u32)carry;
    *h=s;
}
AT(biquad) void biquad(u32 n,const u32 *src,u32 *dst,const u32 *k,History *h)
{
    filter_block(n,src,dst,k,h);
}

/* Only 32-bit words go through this byte-order conversion. */
AT(swap_body) static void swap_words(u32 data,u32 bits,u32 words)
{
    if (bits!=32) return;
    for (u32 i=0;i<words;i++) {
        u32 p=data+4*i, v=REG(p);
        REG(p)=(v<<24)|((v&0xff00)<<8)|((v>>8)&0xff00)|(v>>24);
    }
}

/* Stock uses an eight-bit match count, including its wrap at 256. */
AT(is_silence) u32 is_silence(u32 data,u32 bytes,u32 mode)
{
    u32 quiet=mode>1 ? 0x96969696 : 0;
    u8 matches=0;
    for (u32 i=0;i<bytes/4;i++) if (REG(data+4*i)==quiet) matches++;
    return matches==bytes/4;
}

AT(convert_payload) void convert_payload(u32 data,u32 bits,u32 words)
{
    swap_words(data,bits,words);
}

/* Each pair of input words holds alternating channel bits. The least
   significant bit of the first word becomes the first left-channel bit. */
AT(split_channels) void split_channels(u32 data,u32 bits,u32 words)
{
    if (bits!=32) return;
    for (u32 pair=0;pair<words/2;pair++,data+=8) {
        u32 a=REG(data),b=REG(data+4);
        u32 left=0,right=0;
        for (u32 i=0;i<16;i++) {
            left|=((a&1)|((b&1)<<16))<<i;
            right|=(((a>>1)&1)|(((b>>1)&1)<<16))<<i;
            a>>=2;
            b>>=2;
        }
        REG(data)=left;
        REG(data+4)=right;
    }
}
AT(fill_pattern) void fill_pattern(u32 data,u32 bits,u32 words)
{
    if (bits!=32) return;
    for (u32 i=0;i<words/2;i++,data+=8) {
        REG(data)=0x110f110f;
        REG(data+4)=0x0f110f11;
    }
}

/* One delay line per channel. Coefficients already contain feedback
   signs. The mono filter carries 30 low bits and stereo carries 28. */
static inline __attribute__((always_inline))
u32 filter_step(u32 x,const u32 *k,History *s,int stereo)
{
    uint64_t sum=accumulate(s->residue,k[2],s->x2);
    sum=accumulate(sum,k[1],s->x1);
    sum=accumulate(sum,k[0],x);
    sum=accumulate(sum,k[4],s->y2);
    sum=accumulate(sum,k[3],s->y1);
    s->x2=s->x1;
    s->x1=x;
    s->y2=s->y1;
    register uint64_t pair __asm__("a4")=sum;
    register u32 shifted __asm__("s2");
    if (stereo) __asm__(".4byte 0xdfc7097f" : "=r"(shifted) : "r"(pair));
    else __asm__(".4byte 0xdfe7097f" : "=r"(shifted) : "r"(pair));
    int32_t sign=(int32_t)(sum>>32)>>(stereo ? 27 : 29);
    s->y1=sign>0 ? 0x7fffffffu : sign< -1 ? 0x80000000u : shifted;
    s->residue=(u32)sum&(stereo ? 0xfffffff : 0x3fffffff);
    return s->y1;
}

AT(mono_body) static void mono_body(u32 n,uint16_t *data,const u32 *coeff,History *state)
{
    History h=*state;
    for (u32 i=0;i<n;i++)
        data[i]=filter_step((u32)data[i]<<16,coeff,&h,0)>>16;
    *state=h;
}
AT(mono_filter) void mono_filter(u32 n,uint16_t *data,const u32 *coeff,History *state)
{
    mono_body(n,data,coeff,state);
}

AT(stereo_body) static void stereo_body(u32 n,u32 *data,const u32 *coeff,History *state)
{
    History left=state[0],right=state[1];
    for (u32 i=0;i<n;i++) {
        data[2*i]=filter_step(data[2*i],coeff,&left,1);
        data[2*i+1]=filter_step(data[2*i+1],coeff,&right,1);
    }
    state[0]=left;
    state[1]=right;
}
AT(stereo_filter) void stereo_filter(u32 n,u32 *data,const u32 *coeff,History *state)
{
    stereo_body(n,data,coeff,state);
}
AT(run_band) void run_band(u32 *data,u32 n,const u32 *coeff,History *state)
{
    stereo_filter(n,data,coeff,state);
}
extern u32 active_band_limit(void);
AT(process_bands) void process_bands(u32 p,u32 frames,u32 bands,u32 hz,u32 preset)
{
    (void)preset;
    u32 table;
    switch (hz) {
    case 44100: table=GP(0x15bb4); break;
    case 48000: table=GP(0x15aec); break;
    case 88200: table=GP(0x15a24); break;
    case 96000: table=GP(0x1595c); break;
    case 176400: table=GP(0x15894); break;
    case 192000: table=GP(0x157cc); break;
    case 352800: table=GP(0x15704); break;
    case 384000: table=GP(0x1563c); break;
    case 705600: table=GP(0x15574); break;
    case 768000: table=GP(0x154ac); break;
    default: return;
    }
    u32 left=active_band_limit();
    for (int32_t i=0;i<(int32_t)bands && left;i++) {
        const u32 *k=(const u32 *)(table+20u*i);
        if(k[0]==1u<<28 && !(k[1]+k[3]) && !(k[2]+k[4])) continue;
        left--;
        stereo_filter(frames,(u32 *)p,k,
                      (History *)(GP(0x15c7c)+40u*i));
    }
}
AT(eq_ctrl) static void set_eq(u32 on) { BYTE(GP(-0x737))=on; }
AT(eq_ctrl) static u32 read_eq(void) { return BYTE(GP(-0x737)); }

AT(apply_levels) void apply_levels(u32 p,u32 pairs,u32 unused1,u32 unused2,u32 left,u32 right)
{
    (void)unused1;
    (void)unused2;
    for (u32 i=0;i<pairs;i++,p+=8) {
        int32_t a=REG(p),b=REG(p+4);
        REG(p)=(u32)(((int64_t)a*left)>>32);
        REG(p+4)=(u32)(((int64_t)b*right)>>32);
    }
}

AT(enable_eq) void enable_eq(u32 on) { set_eq(on); }
AT(eq_enabled) u32 eq_enabled(void) { return read_eq(); }

extern void record_dma(u32,u32), dma_channel(u32,u32),capture_packet(u32,u32);
extern double count_to_double(u32),subtract_double(double,double);
extern int greater_double(double,double);

/* Timer products are either zero or positive normal floats. Widen the
   rounded single to binary64 before subtracting the actual frame count.
   This avoids calling the original fa0 helper through the soft-float ABI. */
static inline double capture_target(u32 tick,float scale)
{
    union { float f; u32 bits; } value={.f=(float)tick*scale};
    union { uint64_t bits; double d; } wide={
        .bits=value.bits ? ((uint64_t)value.bits+(896ull<<23))<<29 : 0
    };
    return wide.d;
}
AT(record_filters) static void capture_filters(u32 data,u32 frames)
{
    for (u32 i=0;i<5;i++)
        biquad(frames,(u32 *)data,(u32 *)data,(const u32 *)(GP(0x17122)+20*i),
               (History *)(GP(-0x6b8)+40*i));
}
AT(record_start) static void begin_record(void)
{
    if (REG(GP(0x1543c))==5) dma_channel(4,1);
}
/* Two schedules share the same fractional sample accumulator. */
AT(next_length) static u32 next_length(u32 state,u32 bits,u32 fast)
{
    u32 width=bits>>3;
    u32 tick=REG(state+32),length=(bits==16 ? 2 : 3)*(fast ? 5 : 44);
    double target=capture_target(tick,fast ? 5.5125f : 44.1f);
    *(volatile double *)(state+40)=target;
    if (!BYTE(state+52) || !BYTE(state+53)) {
        BYTE(state+52)=length;
        BYTE(state+53)=length;
    }
    u32 sent=REG(state+36)+REG(state+48)/width;
    REG(state+36)=sent;
    double error=subtract_double(target,count_to_double(sent));
    if (greater_double(error,bits==16 ? 2.0 : 3.0)>0)
        length+=bits==16 ? 2 : 3;
    REG(state+32)=tick+1;
    REG(state+48)=length;
    return length;
}
AT(transmit_a) void transmit_a(u32 state,u32 packet,u32 rate,u32 bits,u32 base)
{
    u32 width=bits>>3;
    if (rate!=44100) {
        u32 half=4*(rate/1000),offset=4*(rate/8000);
        if (REG(state+24)&1) {
            record_dma(base,half);
            REG(packet)=base+half;
            begin_record();
            capture_filters(base+offset,rate/8000);
        } else {
            record_dma(base+half,half);
            begin_record();
            REG(packet)=base;
            capture_filters(base,rate/8000);
        }
        REG(state+24)++;
        REG(packet+4)=width*rate/1000;
    } else {
        u32 tick=REG(state+32)+1;
        u32 length=next_length(state,bits,0);
        u32 bytes=4*(length/width);
        if (tick&1) {
            record_dma(base,bytes);
            REG(packet)=base+192;
            BYTE(state+52)=length;
            begin_record();
            /* The stock filter starts at +24 even though DMA hands off +192. */
            capture_filters(base+24,BYTE(state+53)/width);
            REG(packet+4)=BYTE(state+53);
        } else {
            record_dma(base+192,bytes);
            BYTE(state+53)=length;
            begin_record();
            capture_filters(base,BYTE(state+52)/width);
            REG(packet)=base;
            REG(packet+4)=BYTE(state+52);
        }
    }
    capture_packet(packet,0);
}

/* The high speed path uses the top 16 significant bits for all five
   filters. A 44.1 kHz packet always has space for six unpacked words. */
AT(unpack_capture) static void unpack_capture(u32 data,u32 bits,u32 words,u32 valid)
{
    uint16_t samples[96];
    if (words>96 || valid>words) return;
    u32 shift=bits==24 ? 8 : 16;
    for (u32 i=0;i<words;i++) {
        u32 v=REG(data+i*4)<<shift;
        REG(data+i*4)=v;
        samples[i]=v>>16;
    }
    for (u32 i=0;i<5;i++)
        mono_filter(valid,samples,(const u32 *)(GP(0x17122)+20*i),
                    (History *)(GP(-0x6b8)+40*i));
    for (u32 i=0;i<words;i++)
        REG(data+i*4)=(int32_t)((u32)samples[i]<<16)>>shift;
}
AT(transmit_b) void transmit_b(u32 state,u32 packet,u32 rate,u32 bits,u32 base)
{
    u32 width=bits>>3;
    u32 fractional=rate==44100;
    u32 odd=fractional ? (REG(state+32)+1)&1 : REG(state+24)&1;
    u32 words=fractional ? 6 : rate/8000;
    u32 bytes=fractional ? 4*(next_length(state,bits,1)/width) : 4*words;
    u32 ready=base+(odd ? words*4 : 0);
    record_dma(odd ? base : base+words*4,bytes);
    if (odd) REG(packet)=ready;
    if (fractional) BYTE(state+(odd ? 52 : 53))=REG(state+48);
    if (REG(state+12)==5) dma_channel(4,1);
    if (!odd && !fractional) REG(packet)=ready;
    u32 previous=state+(odd ? 53 : 52);
    unpack_capture(ready,bits,words,fractional ? BYTE(previous)/width : words);
    if (fractional) {
        if (!odd) REG(packet)=ready;
        REG(packet+4)=BYTE(previous);
    } else {
        REG(state+24)++;
        REG(packet+4)=width*rate/8000;
    }
    capture_packet(packet,0);
}
