#include "device.h"

/* OUT setup records a selector for the subsequent EP0 payload callback.
   An unrecognized request leaves the previous selector intact. */
typedef struct {
    u8 type, request;
    uint16_t value, index, length;
} Setup;
_Static_assert(sizeof(Setup)==8,"USB setup ABI");
extern void ep0_command(u32);

AT(complete_setup) static void complete_setup(u32 selector,u32 flags)
{
    if (selector) REG(GP(0x1547c))=selector;
    if (BYTE(0x200d0012)&1) ep0_command(BYTE(0x200d0012)|flags);
}

AT(unit_control) static u32 unit_control(const Setup *s)
{
    u32 unit=s->index>>8, channel=s->value&255;
    if (unit==10 && s->value==0x100 && s->length==1) return 12;
    if ((s->value>>8)!=2) return 0;
    if (unit==14) return 4;
    if (unit==10 && channel==1) return 3;
    if (unit==10 && channel==2) return 7;
    return 0;
}

AT(set_current) static u32 set_current(const Setup *s)
{
    u32 recipient=s->type&15, control=s->value>>8;
    if (recipient==2 && control==1) {
        u32 ep=s->index&63;
        if (ep==1) return 2;
        if (ep==7) return 1;
    }
    if (recipient==1) return unit_control(s);
    return 0;
}

AT(uac1_out) static void uac1_out(u32 ctx,const Setup *s)
{
    (void)ctx;
    u32 next=0;
    if (s->request==1) next=set_current(s);
    else if (s->request==4 && (s->type&15)==1) {
        u32 unit=s->index>>8;
        if (unit==14) next=8;
        if (unit==10) next=9;
    } else if (s->request==9 && (s->value>>8)==2) next=10;
    complete_setup(next,0x40);
}

AT(uac2_out) static void uac2_out(u32 ctx,const Setup *s)
{
    (void)ctx;
    u32 next=0, control=s->value>>8;
    if (s->request==1) {
        /* Original jump table at flash 4800d974. */
        switch (s->index>>8) {
        case 1: next=1; break;
        case 27: next=2; break;
        case 10: next=unit_control(s); break;
        case 14: next=control==2 ? 4 : 6; break;
        case 35: next=5; break;
        }
    } else if (s->request==9 && control==2) next=10;
    complete_setup(next,s->request==10 ? 0x60 : 0x40);
}

#define FORMAT GP(0x15f64)
#define V1_BUFFER GP(0x1602c)
#define V2_BUFFER GP(0x16290)

/* Stage the reply for ep0_next. Keep the source object as the upper bound. */
AT(reply) static void reply(u32 ctx,const Setup *s,u32 data,u32 size)
{
    REG(ctx+12)=s->length<size ? s->length : size;
    REG(ctx+16)=data;
    REG(ctx)=2;
}
AT(put_value) static void put_value(u32 dst,u32 value,u32 size)
{
    while (size--) {
        BYTE(dst++)=value;
        value>>=8;
    }
}

AT(uac1_in) static void uac1_in(u32 ctx,const Setup *s)
{
    u32 unit=s->index>>8, control=s->value>>8, recipient=s->type&15;
    u32 value=0, size=0;
    if (s->request==0x81) {
        if (recipient==2 && control==1) {
            u32 ep=s->index&63;
            if (ep==7 || ep==1) {
                value=REG(FORMAT+(ep==1 ? 8 : 0));
                size=3;
            }
        } else if (recipient==1 && (unit==10 || unit==14)) {
            if (control==1) { size=1; if(unit==10) value=host_mute; }
            if (control==2) {
                value=HALF(FORMAT+(unit==14 ? 0x30 : s->value==0x201 ? 0x32 : 0x34));
                size=2;
            }
        }
    } else if (s->request>=0x82 && s->request<=0x84) {
        if (control==2 && (unit==10 || unit==14)) {
            u32 base=unit==14 ? 0x1a : 0x22;
            value=HALF(FORMAT+base+2*(s->request-0x82));
            size=2;
        }
    } else if (s->request!=0x85) {
        complete_setup(0,0x60);
        return;
    }
    if (size) {
        put_value(V1_BUFFER,value,size);
        reply(ctx,s,V1_BUFFER,size);
    }
    complete_setup(0,0x40);
}

extern u32 rate_count(void);
AT(uac2_in) static void uac2_in(u32 ctx,const Setup *s)
{
    u32 id=s->index>>8, value=s->value, control=value>>8;
    u32 data=V2_BUFFER, size=0, number=0;
    if ((s->type&3)!=1) goto done;
    if (s->request==2) {
        if (control==1 && (id==1 || id==27)) {
            data=FORMAT+(id==1 ? 0x52 : 0x38);
            size=id==1 ? 2+12*rate_count() : 26;
        } else if (control==2 && (id==10 || id==14 || id==35)) {
            data=FORMAT+(id==10 ? 0x20 : id==14 ? 0x18 : 0x28);
            size=8;
        }
    } else if (s->request==1) {
        switch (id) {
        case 0:
            if (!(s->index&255) && value==0x103) { number=3; size=2; }
            break;
        case 1:
        case 27:
            if (value==0x100) { number=REG(FORMAT+(id==1 ? 0 : 8)); size=4; }
            if (value==0x200) { number=1; size=id==1 ? 1 : 2; }
            break;
        case 4:
        case 30: number=0x302; size=2; break;
        case 10:
            if (value==0x100) { number=host_mute; size=1; }
            if (value==0x201 || value==0x202) {
                number=HALF(FORMAT+(value==0x201 ? 0x32 : 0x34));
                size=2;
            }
            break;
        case 14:
            if (control==1) size=2;
            if (control==2) { number=HALF(FORMAT+0x30); size=2; }
            break;
        case 35:
            if (value==0x100) { number=1; size=1; }
            if (value==0x201) { number=HALF(FORMAT+0x36); size=2; }
            break;
        case 15:
        case 36: goto stall;
        }
        if (size) put_value(data,number,size);
    } else goto stall;
    if (size) reply(ctx,s,data,size);
done:
    complete_setup(0,0x40);
    return;
stall:
    complete_setup(0,0x60);
}

AT(uac1_entry) void class_v1(u32 ctx,const Setup *s)
{
    if (s->type&128) uac1_in(ctx,s);
    else uac1_out(ctx,s);
}
AT(uac2_entry) void class_v2(u32 ctx,const Setup *s)
{
    if (s->type&128) uac2_in(ctx,s);
    else uac2_out(ctx,s);
}
