#include "pearl.h"

/* 4800f948 writes a 24-bit big-endian address, count and data. */
static void wr(const Bus *bus, uint8_t dev, uint32_t reg, uint8_t data)
{
    const uint8_t packet[] = {reg >> 16, reg >> 8, reg, 1, data};
    bus->write(dev, packet);
}
typedef struct { uint32_t reg; uint8_t value; } Setting;
static void sequence(const Bus *bus, uint8_t dev, const Setting *table, unsigned count)
{
    for (unsigned i = 0; i < count; ++i)
        wr(bus, dev, table[i].reg, table[i].value);
}
#define APPLY(table) sequence(bus, dev, table, sizeof(table)/sizeof(table[0]))

/* 48001640, only the {1,0,1} configuration used by both entry paths. */
static void start_clock(const Bus *bus, uint8_t dev)
{
    static const Setting pll[] = {
        {0x20052,4}, {0xf0010,0xe7}, {0x20000,0xf2}, {0x40002,3},
        {0x30005,0x40}, {0x30002,0}, {0x30003,0}, {0x30004,0},
        {0x3001b,1}, {0x30008,8}, {0x3000a,0x83}, {0xf0010,0xe1},
        {0x30001,1}, {0x10006,0}
    };
    APPLY(pll);
    bus->delay(15);
}

static void filter_bits(const Bus *bus, uint8_t dev, uint8_t filter)
{
    static const uint8_t bits[] = {0,0x40,0x80,0xc0,0x20};
    uint8_t low = bus->read(dev,0x90000) & 31;
    if (filter < 5) wr(bus,dev,0x90000,low | bits[filter]);
}

/* 48002b70. The second write intentionally reuses the first read. */
void change_filter(const Bus *bus, uint8_t dev, uint8_t filter)
{
    uint8_t v = bus->read(dev,0x90003);
    wr(bus,dev,0x90003,v & 0xef);
    wr(bus,dev,0x90003,v | 0x20);
    v = bus->read(dev,0x90003);
    wr(bus,dev,0x90003,v | 3);
    bus->delay(150);
    wr(bus,dev,0x90003,v & 0x3f);
    filter_bits(bus,dev,filter);
    wr(bus,dev,0x90003,0xa0);
}

/* 480026bc selects the rate. 480019c0 also accepts code 0 (32 kHz)
   but the caller has no explicit 32 kHz assignment. */
static unsigned rate_code(uint32_t hz)
{
    static const uint32_t rates[] = {0,44100,48000,88200,96000,176400,
                                    192000,352800,384000,705600,768000};
    for (unsigned i = 1; i <= 10; ++i)
        if (hz == rates[i]) return i > 8 ? i - 2 : i;
    return 0;
}

static void pcm_port(const Bus *bus, uint8_t dev, unsigned code, uint8_t filter)
{
    static const unsigned effective[] = {0,44100,48000,88200,96000,176400,
                                        192000,352800,384000};
    wr(bus,dev,0x1000b,code);
    wr(bus,dev,0x1000c,0);
    /* 480019c0 stops when both operands are <= the trial divisor.
       Keep the exact stop condition, even for a 1:1 clock ratio. */
    unsigned n = effective[code] * 64 / 100, d = 24576000 / 100;
    for (unsigned factor = 2; n > factor || d > factor; ) {
        if (n % factor || d % factor) {
            ++factor;
        } else {
            n /= factor;
            d /= factor;
        }
    }
    const Setting port[] = {
        {0x40010,n & 255}, {0x40011,n >> 8}, {0x40012,d & 255}, {0x40013,d >> 8},
        {0x40014,31}, {0x40015,0}, {0x40016,63}, {0x40017,0},
        {0x40018,12}, {0x40019,10}, {0x50000,0}, {0x50001,0},
        {0x5000a,7}, {0x5000b,15}
    };
    APPLY(port);
    filter_bits(bus,dev,filter);
    wr(bus,dev,0x90003,0xa0);
    wr(bus,dev,0x90004,0);
}

/* 4800222c, preserve the gaps between coefficient bytes. */
static void coefficients(const Bus *bus, uint8_t dev)
{
    static const uint8_t offsets[] = {0,1,2,3,6,7};
    static const uint8_t data[][6] = {
        {47,180,37,128,9,251}, {47,180,37,128,147,253},
        {47,180,37,128,124,253}, {47,180,37,128,65,254}
    };
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 6; ++j)
            wr(bus,dev,0x180009 + i*16 + offsets[j],data[i][j]);
}

static void enable_output(const Bus *bus, uint8_t dev, const Stream *s)
{
    /* 48001f74, mode-specific fifth parameter skips f0011 for DSD. */
    wr(bus,dev,0xb0000,s->hp_option ? 0x1e : 6);
    wr(bus,dev,0x80000,s->output_option ? 0x31 : 0x10);
    wr(bus,dev,0xf0010,0x11);
    wr(bus,dev,0x10006,1);
    bus->delay(15);
    if (!s->mode) wr(bus,dev,0xf0011,7);
    wr(bus,dev,0x20000,1);
}

/* 48002a04 dispatches to 480026bc or 480028c0. Each stage runs on
   both chips before the next stage. No inference about physical L/R. */
bool configure_pair(const Bus *bus, const Stream *s)
{
    static const uint8_t address[] = {0x31,0x33};
    unsigned code = rate_code(s->hz);
    if (s->mode > 2 || (!s->mode && !code)) return false;
    for (unsigned i = 0; i < 2; ++i) start_clock(bus,address[i]);
    if (!s->mode) {
        for (unsigned i = 0; i < 2; ++i)
            pcm_port(bus,address[i],code,s->filter);
        for (unsigned i = 0; i < 2; ++i) {
            wr(bus,address[i],0x90001,s->volume[i]);
            wr(bus,address[i],0x90002,s->volume[i]);
        }
        for (unsigned i = 0; i < 2; ++i) coefficients(bus,address[i]);
    } else {
        wr(bus,0x31,0x70006,0xc5);
        wr(bus,0x33,0x70006,0xc7);
    }
    for (unsigned i = 0; i < 2; ++i) {
        wr(bus,address[i],0x5000a,i ? 15 : 7);
        wr(bus,address[i],0x5000b,i ? 15 : 7);
    }
    if (s->mode) {
        unsigned index = 0;
        if (s->hz == 176400) index = s->mode - 1;
        if (s->hz == 352800) index = s->mode;
        if (s->hz == 705600) index = s->mode + 1;
        static const uint8_t dsd[] = {0x13,0x17,0x1b,0x1b};
        for (unsigned i = 0; i < 2; ++i) {
            wr(bus,address[i],0x70002,0xe0);
            wr(bus,address[i],0x70003,0);
            wr(bus,address[i],0x70004,dsd[index]);
        }
        for (unsigned i = 0; i < 2; ++i) {
            wr(bus,address[i],0x70000,s->volume[i]);
            wr(bus,address[i],0x70001,s->volume[i]);
        }
    }
    for (unsigned i = 0; i < 2; ++i) enable_output(bus,address[i],s);
    if (!s->mode) {
        static const Setting patch[] = {{0x10010,0x99},{0xc0056,0x2f},{0x10010,0}};
        for (unsigned i = 0; i < 2; ++i) {
            uint8_t dev = address[i];
            APPLY(patch);
        }
    }
    return true;
}

/* 480024e8 and 48002588 */
void power_down(const Bus *bus, uint8_t dev, bool alternate)
{
    wr(bus,dev,0xf0010,bus->read(dev,0xf0010) & 0xfe);
    wr(bus,dev,0x20000,bus->read(dev,0x20000) | 0x10);
    bus->delay(10);
    wr(bus,dev,0x20000,bus->read(dev,0x20000) | (alternate ? 0xe0 : 0x40));
}


/* 480101b0. The caller supplies the two raw results of volume conversion.
   Callback names describe apparent roles, not verified electrical signals. */
bool switch_rate(const Bus *bus, const Stream *s, Transition *t,
                 const AudioHooks *hooks, MapRegister map)
{
    bool restart = t->request == 0xff;
    if (!restart && t->request != 1) return false;
    if (s->mode > 2 || (!s->mode && !rate_code(s->hz))) return false;
    unsigned wait = restart ? 4 : 2;
    hooks->gate(1);
    hooks->reset_line(1);
    hooks->delay(wait);
    hooks->reset_line(0);
    hooks->delay(wait);
    if (!configure_pair(bus,s)) return false;
    hooks->set_rate(s->hz);
    if (!restart) hooks->set_rate(s->hz);
    hooks->port(s->hz,t->format,128,!restart && s->mode != 0,0,s->mode);
    hooks->start(s->hz,t->format,128,0,0);
    if (!t->keep_pad22 && (restart || s->mode != 2))
        *map(0x20110058) = 0;
    hooks->finish(0);
    t->state = 1;
    t->request = restart ? 0xfe : 2;
    if (restart && hooks->notify) hooks->notify();
    return true;
}
