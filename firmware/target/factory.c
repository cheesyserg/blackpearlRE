/* Factory flash records, little-endian RV32. Keep the erased areas between
   records explicit. Changing any byte here requires updating the reference
   checks. Q30 and field interpretations are inferred from the values. */
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef struct { int32_t b0,b1,b2,feedback1,feedback2; } Biquad;
typedef struct __attribute__((packed)) {
    u8 manufacturer_id, manufacturer_bytes, string_type;
    u16 manufacturer[10];
    u8 product_id, product_bytes, product_type;
    u16 product[18];
    u8 extra[9];
} Extension;

typedef struct __attribute__((packed)) {
    u32 header[4], selectors[10];
    Biquad bands[10][10];
    u16 hz[10][10], parameter[10][10];
    int16_t gain[10][10];
    u8 mode[10][10], reserved[12];
    u16 other_mode;
    u32 other_selector;
    Biquad other[8];
    u16 other_hz[8], other_parameter[8];
    int16_t other_gain[8];
    u8 other_type[8], trailing[6];
} Filters;

typedef struct __attribute__((packed)) {
    u8 erased0[0x37000-0x1f0d0];
    Extension ext;
    u8 erased1[0x38000-0x37047];
    Filters filters;
    u8 erased2[0x800];
    u8 settings[40];
    u8 erased3[0x3f000-0x393dc];
    u8 last_record[40];
    u8 erased4[0xfd8];
} Tail;
_Static_assert(sizeof(Extension)==71,"EXT length");
_Static_assert(sizeof(Filters)==0xbb4,"filter length");
_Static_assert(offsetof(Tail,settings)+0x1f0d0==0x393b4,"settings position");
_Static_assert(sizeof(Tail)==0x40000-0x1f0d0,"flash extent");

#define ERASED(field) [0 ... sizeof(((Tail *)0)->field)-1]=0xff
/* Opposite numerator and feedback pairs cancel for a unity response. */
#define FLAT(a,b) {1073741824,-(a),b,a,-(b)}
#define UPPER_BANDS \
    FLAT(2141672202,1067948011), FLAT(2135763129,1062092783), \
    FLAT(2124027668,1050570208), FLAT(2100515889,1027899310), \
    FLAT(2053355152,984019153),  FLAT(1958672885,901832372), \
    FLAT(1769064808,757728833),  FLAT(1394831545,536870912), \
    FLAT(680725039,287708255)
__attribute__((section(".tail"),used,aligned(1)))
const Tail factory = {
    .erased0={ERASED(erased0)}, .erased1={ERASED(erased1)},
    .erased2={ERASED(erased2)}, .erased3={ERASED(erased3)}, .erased4={ERASED(erased4)},
    .ext={1,22,3,u"SPACETOUCH",2,38,3,u"SPV4040 HIFI AUDIO",{3,3,0x60,5,4,3,0x80,8,9}},
    .filters={
        .header={1,2,0x02640000,0x10002},
        .selectors={[0 ... 9]=0xffff},
        .bands={
            [0]={{1073731913,-2144030240,1070302715,2144030214,-1070292829},UPPER_BANDS},
            [1 ... 9]={FLAT(2144578408,1070840999),UPPER_BANDS}
        },
        .hz={[0 ... 9]={31,62,125,250,500,1000,2000,4000,8000,16000}},
        .parameter={[0]={[0 ... 9]=192},[1 ... 9]={[0 ... 9]=182}},
        .gain={{-26}},
        .mode={[0]={1,[1 ... 9]=2},[1 ... 9]={[0 ... 9]=2}},
        .other_mode=2, .other_selector=0xffff,
        .other={
            FLAT(2130038028,1056454048), FLAT(2112560405,1039444891),
            FLAT(2076955977,1005718954), FLAT(2006057576,942022207),
            FLAT(1863812498,826584920), FLAT(1580735365,637233806),
            FLAT(1032007329,385736938), FLAT(0,214748365)
        },
        .other_hz={31,62,125,250,500,1000,2000,4000},
        .other_parameter={[0 ... 7]=192},
        .other_type={[0 ... 7]=2}
    },
    /* Two 40-byte records. Individual field meanings remain unverified. */
    .settings={[0]=2,[13]=1,1,5,1,0,2,1,60,0,1,[31]=1,0,1,1},
    .last_record={2,0x33,0xe8,0x43}
};
