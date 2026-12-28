#include "transport.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned regs[0x120000/4], commands[32], used, irq;
static unsigned status, rx, tx, csr;
static uint8_t fifo[128];
static volatile uint32_t *map(uint32_t a)
{
    if (a==0x10002000 || a==0x10002004) return &irq;
    assert(a>=0x20000000 && a<0x20120000 && !(a&3));
    if (a==0x20070004) { assert(used<32); return commands+used++; }
    if (a==0x2007000c) { status=3; return &status; }
    return &regs[(a-0x20000000)/4];
}
static uint16_t read16(uint32_t a) { return *map(a&~3u)>>((a&2)*8); }
static uint8_t read8(uint32_t a)
{
    if (a==0x200d0012) return csr;
    if (a==0x200d0018) return 8;
    assert(a==0x200d0020 && rx<sizeof fifo);
    return fifo[rx++];
}
static void write8(uint32_t a,uint8_t byte)
{
    assert(a==0x200d0020 && tx<sizeof fifo);
    fifo[tx++]=byte;
}
static unsigned collect(Usb *u,uint8_t *dst)
{
    int n;
    unsigned total=0;
    while ((n=usb_in_packet(u,dst+total))>=0) {
        assert(n<=64 && total+n<=512);
        total+=n;
    }
    return total;
}
#define REQUEST(t,r,v,i,n) (const uint8_t[]){t,r,(v)&255,(v)>>8,(i)&255,(i)>>8,(n)&255,(n)>>8}
#define GET(t,r,v,i,n) usb_setup(&u,REQUEST(t,r,v,i,n),0,0)
static void profile_test(enum Profile profile,unsigned length)
{
    Usb u;
    usb_reset(&u,profile);
    uint8_t reply[576];
    assert(GET(128,6,0x100,0,8) && collect(&u,reply)==8);
    assert(reply[7]==64);
    assert(GET(0,5,42,0,0) && !u.address);
    usb_status_complete(&u);
    assert(u.address==42);
    assert(GET(128,6,0x200,0,9) && collect(&u,reply)==9);
    assert(GET(128,6,0x200,0,512) && collect(&u,reply)==length);
    for (unsigned i=0;i<length;i+=reply[i]) assert(reply[i]>=2 && i+reply[i]<=length);
    assert(GET(0,9,1,0,0));
    assert(GET(129,6,0x2200,0,74) && collect(&u,reply)==74);
    assert(reply[0]==5 && reply[73]==0xc0);
    if (profile==HID_ONLY) { assert(!GET(1,11,1,2,0)); return; }
    assert(GET(1,11,2,2,0));
    uint8_t hz[]={0,0x77,1,0};
    if (profile>=LEGACY_PLAYBACK) {
        assert(usb_setup(&u,REQUEST(0x22,1,256,7,3),hz,3));
        assert(GET(0xa2,0x81,256,7,3) && collect(&u,reply)==3);
        assert(!GET(1,11,3,2,0));
    } else {
        assert(GET(0xa1,2,256,257,255) && collect(&u,reply)==98);
        assert(reply[0]==8 && reply[86]==0 && reply[87]==0xdc && reply[88]==5);
        assert(!usb_setup(&u,REQUEST(0x21,1,256,257,4),hz,3));
        assert(usb_setup(&u,REQUEST(0x21,1,256,257,4),hz,4));
        assert(GET(0xa1,1,256,257,4) && collect(&u,reply)==4);
    }
    assert(!memcmp(reply,hz,3));
    uint8_t vol[]={0,0xff};
    assert(usb_setup(&u,REQUEST(0x21,1,513,0xa01,2),vol,2));
    Stream s={0};
    Transition t={0};
    assert(usb_playback(&u,&s,&t) && s.hz==96000 && t.format==24);
    assert(s.volume[0]==52 && s.volume[1]==50);
    assert(!usb_playback(&u,&s,&t));
    assert(GET(1,11,0,2,0) && !usb_playback(&u,&s,&t));
}
int main(void)
{
    profile_test(HID_ONLY,41);
    profile_test(PLAYBACK,343);
    profile_test(DUPLEX,495);
    profile_test(LEGACY_PLAYBACK,203);
    profile_test(LEGACY_DUPLEX,329);
    Board b={.reg=map,.read16=read16};
    ControlPipe pipe={.read8=read8,.write8=write8};
    usb_reset(&pipe.usb,DUPLEX);
    memcpy(fifo,REQUEST(0x80,6,0x100,0,18),8);
    csr=1;
    ep0_service(&pipe,&b);
    assert(tx==18 && fifo[8]==2 && fifo[9]==0x33 && fifo[10]==0xe8 && fifo[11]==0x43);
    I2c i={map,10,false};
    Bus bus=bind_i2c(&i,0);
    bus.write(49,(uint8_t[]){1,0,11,1,2});
    unsigned expected[]={0x1162,0x101,0x100,0x10b,0x101,0x102,0x21ff};
    assert(used==7 && !memcmp(commands,expected,sizeof expected));
    *map(0x20070014)=0xa5;
    assert(bus.read(51,0x90000)==0xa5 && used==16);
    assert(commands[12]==0x21ff && commands[13]==0x1067 && commands[14]==256);
    i.poll_limit=0;
    assert(bus.read(49,0)==0 && i.timeout);
    Transfer t;
    assert(!dma_plan(&t,false,24,0x1066cc,7));
    assert(dma_plan(&t,false,16,0x1066cc,192) && t.destination==0x1066ce);
    assert(dma_plan(&t,false,32,0x1066cc,384) && t.control==0x0d627d61);
    Usb u={.profile=DUPLEX,.configuration=1,.alt={0,0,2,2}};
    assert(!arm_audio(&b,&u,false,0x1066cc,128,288,0));
    assert(arm_audio(&b,&u,false,0x1066cc,384,288,0));
    assert(*map(0x20020000)==0x200d003c && *map(0x20020010)==287);
    assert(*map(0x20020014)==0x0b627161 && *map(0x20021000)==0x10001);
    assert(arm_audio(&b,&u,true,0x110000,192,144,0));
    assert(*map(0x20020108)==0x200d0024 && *map(0x20021000)==0x20002);
    assert(*map(0x20020114)==0x01017902);
    assert(packet_silent((uint32_t[]){0x96969696},1,2));
    assert(!packet_silent((uint32_t[]){0x96969696,0x96969697},2,2));
    assert(!packet_silent((uint32_t[]){0,0,0,1},4,0));
    assert(packet_silent((uint32_t[256]){0},256,0));
    usb_fifos(&b,DUPLEX);
    assert((*map(0x200d0064)>>16)==0x88);
    *map(0x200d0010)=0;
    u.rate[0]=48000;
    assert(feedback_send(&b,&u) && *map(0x200d002c)==393216);
    assert(!feedback_send(&b,&u));
    *map(0x20021008)=3;
    assert(dma_complete(&b)==3);
    uint32_t words[2];
    assert(unpack_pcm((uint8_t[]){1,2,3,4,5,6},6,24,0,words,2));
    assert(words[0]==0x03020100 && words[1]==0x06050400);
    assert(unpack_pcm((uint8_t[]){1,2,3,4},4,16,1,words,2));
    assert(words[0]==0x04030000 && words[1]==0x02010000);
    puts("PASS: 5 USB profiles, EP0, UAC1/2 controls, I2C commands, DMA directions");
}
