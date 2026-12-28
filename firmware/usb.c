#include "transport.h"
#include "descriptors.inc"

/* 6150, UAC2 device and qualifier. These are the image defaults. */
static const uint8_t device[] = {
    18,1,0,2,0xef,2,1,64, 0x02,0x33,0xe8,0x43,1,0,1,2,3,1
};
static const uint8_t qualifier[] = {10,6,0,2,0,0,0,64,1,0};
static const unsigned rates[] = {44100,48000,88200,96000,176400,192000,352800,384000};
static const unsigned widths[] = {0,16,24,32,32};
static uint16_t get16(const uint8_t *p) { return p[0] | (p[1]<<8); }
static void put16(uint8_t *p,unsigned v) { p[0]=v; p[1]=v>>8; }
static void put32(uint8_t *p,unsigned v) { put16(p,v); put16(p+2,v>>16); }

void usb_reset(Usb *u, enum Profile profile)
{
    volatile uint8_t *bytes=(volatile uint8_t *)u;
    for (unsigned i=0;i<sizeof *u;++i) bytes[i]=0;
    u->profile=profile;
    u->rate[0]=u->rate[1]=48000;
}

static const uint8_t *configuration(const Usb *u)
{
    if (u->profile==LEGACY_PLAYBACK) return legacy_playback;
    if (u->profile==LEGACY_DUPLEX) return legacy_duplex;
    return u->profile==DUPLEX ? duplex : u->profile==PLAYBACK ? playback : hid_only;
}

static bool respond(Usb *u,const uint8_t *data,unsigned length,unsigned requested)
{
    u->next=data;
    u->remaining=length<requested ? length : requested;
    u->zlp=length<requested && !(length%64);
    return true;
}

static bool descriptor(Usb *u,unsigned value,unsigned length,bool interface)
{
    const uint8_t *config=configuration(u);
    const uint8_t *p;
    if (interface) {
        if (value==0x2200) return respond(u,hid_report,sizeof hid_report,length);
        if (value==0x2100) return respond(u,config+18,9,length);
        return false;
    }
    switch (value) {
    case 0x100:
        for (unsigned i=0;i<sizeof device;++i) u->reply[i]=device[i];
        if (u->profile>=LEGACY_PLAYBACK) u->reply[4]=u->reply[5]=u->reply[6]=0;
        p=u->reply;
        break;
    case 0x200: return respond(u,config,get16(config+2),length);
    case 0x300: p=string0; break;
    case 0x301: p=string1; break;
    case 0x302: p=string2; break;
    case 0x303: p=string3; break;
    case 0x600: p=qualifier; break;
    default: return false;
    }
    return respond(u,p,p[0],length);
}

/* 12d1c, 12e04 and 13098 dispatch. Normalize control transfers into
   bounded buffers. Only update settings after receiving the entire OUT. */
static bool audio_control(Usb *u,bool in,unsigned request,unsigned value,
                          unsigned index,unsigned length,const uint8_t *out)
{
    if (!u->configuration || u->profile==HID_ONLY || (index&255)!=1) return false;
    unsigned id=index>>8, channel=value&255, selector=value>>8;
    uint8_t *p=u->reply;
    if (id==1 || id==27) {
        unsigned input=id==27;
        if ((input && u->profile!=DUPLEX) || channel) return false;
        if (selector==2 && in && request==1) {
            p[0]=1;
            return respond(u,p,1,length);
        }
        if (selector!=1) return false;
        unsigned count=input ? 2 : 8;
        if (in && request==2) {
            put16(p,count);
            for (unsigned i=0;i<count;++i) {
                put32(p+2+12*i,rates[i]);
                put32(p+6+12*i,rates[i]);
                put32(p+10+12*i,0);
            }
            return respond(u,p,2+12*count,length);
        }
        if (request!=1) return false;
        if (in) {
            put32(p,u->rate[input]);
            return respond(u,p,4,length);
        }
        if (length!=4) return false;
        unsigned hz=get16(out) | ((unsigned)get16(out+2)<<16);
        for (unsigned i=0;i<count;++i) if (rates[i]==hz) {
            u->rate[input]=hz;
            if (!input) u->dirty=true;
            return true;
        }
        return false;
    }
    if (id!=10 && id!=14 && id!=35) return false;
    if (id!=10 && u->profile!=DUPLEX) return false;
    if (selector==1 && in && request==1) {
        p[0]=0;
        return respond(u,p,1,length);
    }
    if (selector!=2 || channel>(id==10 ? 2u : 1u)) return false;
    int minimum=id==10 ? -15360 : id==14 ? -6144 : -11904;
    unsigned step=id==10 ? 128 : 384;
    if (in && request==2) {
        put16(p,1); put16(p+2,minimum); put16(p+4,0); put16(p+6,step);
        return respond(u,p,8,length);
    }
    if (request!=1 || (id==10 && !channel) || id==35) return false;
    unsigned slot=id==10 ? channel-1 : 2;
    if (in) {
        put16(p,u->volume[slot]);
        return respond(u,p,2,length);
    }
    if (length!=2) return false;
    int v=(int16_t)get16(out);
    if (v<minimum || v>0) return false;
    u->volume[slot]=v;
    if (id==10) u->dirty=true;
    return true;
}

/* UAC1: 1253c dispatch, 5018 data stage. Frequency is a three-byte
   endpoint property rather than a four-byte clock-source property. */
static bool legacy_control(Usb *u,unsigned type,unsigned req,unsigned value,
                           unsigned index,unsigned length,const uint8_t *out)
{
    if (!u->configuration) return false;
    bool capture=u->profile==LEGACY_DUPLEX;
    if ((type==0x22 || type==0xa2) && value==0x100) {
        if (index!=7 && !(index==0x81 && capture)) return false;
        unsigned input=index==0x81;
        if (type==0xa2 && req==0x81) {
            put32(u->reply,u->rate[input]);
            return respond(u,u->reply,3,length);
        }
        if (type!=0x22 || req!=1 || length!=3) return false;
        unsigned hz=get16(out) | ((unsigned)out[2]<<16);
        if (input && hz!=48000) return false;
        for (unsigned i=0;i<4;++i) if (rates[i]==hz) {
            u->rate[input]=hz;
            if (!input) u->dirty=true;
            return true;
        }
        return false;
    }
    if ((value>>8)!=2) return false;
    unsigned channel=value&255;
    bool mic=index==0xe01 && capture && channel<=1;
    if (!mic && !(index==0xa01 && channel>=1 && channel<=2)) return false;
    unsigned slot=mic ? 2 : channel-1;
    int min=mic ? -6144 : -15360;
    if (type==0x21 && req==1 && length==2) {
        int v=(int16_t)get16(out);
        if (v<min || v>0) return false;
        u->volume[slot]=v;
        if (!mic) u->dirty=true;
        return true;
    }
    if (type!=0xa1 || req<0x81 || req>0x84) return false;
    int values[]={u->volume[slot],min,0,mic ? 384 : 128};
    put16(u->reply,values[req-0x81]);
    return respond(u,u->reply,2,length);
}

bool usb_setup(Usb *u,const uint8_t s[8],const uint8_t *out,unsigned size)
{
    unsigned type=s[0], req=s[1], value=get16(s+2), index=get16(s+4), len=get16(s+6);
    unsigned interfaces=configuration(u)[4];
    u->pending=false;
    u->remaining=0;
    u->zlp=false;
    if (size!=(type&128 ? 0 : len) || (size && !out)) return false;
    if ((type&0x60)==0x20 && u->profile>=LEGACY_PLAYBACK)
        return legacy_control(u,type,req,value,index,len,out);
    if (type==0xa1 || type==0x21)
        return audio_control(u,type==0xa1,req,value,index,len,out);
    if (req==6 && (type==0x80 || (type==0x81 && !index)))
        return descriptor(u,value,len,type==0x81);
    if (type==0 && req==5 && !index && !len && value<128 && !u->configuration) {
        u->pending_address=value;
        u->pending=true;
        return true;
    }
    if (type==0 && req==9 && !index && !len && value<=1 && u->address) {
        u->configuration=value;
        for (unsigned i=0;i<4;++i) u->alt[i]=0;
        u->dirty=true;
        return true;
    }
    if (type==0x80 && req==8 && !value && !index)
        return respond(u,&u->configuration,1,len);
    if (req==0 && !value && (type==0x80 || type==0x81 || type==0x82)) {
        put16(u->reply,0);
        return respond(u,u->reply,2,len);
    }
    if (!u->configuration || index>=interfaces) return false;
    if (type==0x81 && req==10 && !value) return respond(u,&u->alt[index],1,len);
    if (type==1 && req==11 && !len) {
        unsigned max=index==2 ? (u->profile>=LEGACY_PLAYBACK ? 2 : 4) : index==3 ? 2 : 0;
        if (value>max) return false;
        u->alt[index]=value;
        if (index==2) u->dirty=true;
        return true;
    }
    return false;
}

/* 16e7c. -1 indicates no further IN transaction. */
int usb_in_packet(Usb *u,uint8_t packet[64])
{
    if (!u->remaining) {
        if (!u->zlp) return -1;
        u->zlp=false;
        return 0;
    }
    unsigned n=u->remaining>64 ? 64 : u->remaining;
    for (unsigned i=0;i<n;++i) packet[i]=*u->next++;
    u->remaining-=n;
    return (int)n;
}

void usb_status_complete(Usb *u)
{
    if (u->pending) u->address=u->pending_address;
    u->pending=false;
}

/* Integration adapter. The fourth alternate has the raw-data format bit.
   DoP detection on PCM alternates belongs to the streaming analysis path. */
bool usb_playback(Usb *u,Stream *stream,Transition *transition)
{
    if (!u->dirty || !u->configuration || !u->alt[2]) return false;
    stream->hz=u->rate[0];
    stream->mode=u->alt[2]==4 ? 2 : 0;
    for (unsigned i=0;i<2;++i) stream->volume[i]=dac_volume(u->volume[i],0,0,-6400);
    transition->format=widths[u->alt[2]];
    transition->request=1;
    u->dirty=false;
    return true;
}
