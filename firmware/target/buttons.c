#include "device.h"
extern void usb_start(u32),send_report(u32,u32),schedule_gain(u32);
extern void key_init(u32,u32,u32,u32),key_bind(u32,u32,u32),key_timer(u32,u32);
extern int key_add(u32),volume_code(int,int,int,u32,int);
#define IDLE BYTE(GP(0x154a8))
#define REPORT GP(-0x784)
#define FORMAT GP(0x15f64)
#define SETTING GP(0x1664c)
#define LEVELS GP(0x153f0)
#define FIELD(offset) ((int16_t)HALF(FORMAT+(offset)))
AT(key_touch_body) static void key_touch_body(void) { IDLE=0; }
void button_hold(u32);
AT(key_noop) void key_noop(void) {}
AT(key_touch) void key_touch(void) { key_touch_body(); }
AT(key_touch_second) void key_touch_second(void) { key_touch_body(); }

/* The discrete GPIO 15 shares the third HID slot with ADC key 40. */
AT(report_slot) static u32 report_slot(u32 id)
{
    if(id==15) return 2;
    if(id<40 || id>42 || REG(GP(0x153c4))==3) return 3;
    return id==40 ? 2 : id-41;
}
AT(button_press) void button_press(u32 key)
{
    IDLE=0;
    u32 slot=report_slot(BYTE(key+4));
    if(slot<3) {
        REG(GP(0x153fc)+4*slot)=1;
        send_report(REPORT,1u<<slot);
    }
}
AT(step_level) static void step_level(int direction,int repeat)
{
    if(dac_level) { volume_step(direction); return; }
    /* Limit the shared offset using the louder host channel. Keep both
       USB levels independent when applying the offset and channel trims. */
    int left=FIELD(0x32),right=FIELD(0x34),delta=(int16_t)HALF(SETTING+10);
    int current=(left>right?left:right)+delta+FIELD(0xb4);
    int low=FIELD(0x22),high=FIELD(0x24);
    if(direction>0 ? current>=high : current<=low) {
        BYTE(GP(-0x768))=2;
        HALF(GP(-0x764))=100;
        if(!repeat || (uint16_t)(HALF(GP(-0x766))-1)>99)
            HALF(GP(-0x766))=100;
        BYTE(GP(-0x767))=1;
        return;
    }
    int step=(high-low)/100;
    int room=direction>0 ? high-current : current-low;
    HALF(SETTING+10)=delta+direction*(step<room?step:room);
    REG(LEVELS+36)=volume_code(left,low,high,0,FIELD(0xc2));
    REG(LEVELS+40)=volume_code(right,low,high,1,FIELD(0xc4));
    BYTE(LEVELS+32)=1;
    REG(SETTING+4)=2;
    BYTE(GP(-0x72c))=1;
    schedule_gain(500);
}
AT(button_release) void button_release(u32 key)
{
    IDLE=0;
    u32 id=BYTE(key+4);
    if(id==43 || id==44) {
        REG(GP(id==43 ? -0x730 : -0x734))=0;
        step_level(id==43 ? 1 : -1,0);
        return;
    }
    u32 slot=report_slot(id);
    if(slot>=3) return;
    u32 state=GP(0x153fc)+4*slot;
    if(REG(state)==2) {
        send_report(REPORT,0);
        REG(state)=0;
    } else if(REG(state)==1) REG(state)=5;
}
AT(button_repeat) void button_repeat(u32 key)
{
    IDLE=0;
    u32 id=BYTE(key+4);
    if(id!=43 && id!=44) return;
    u32 counter=GP(id==43 ? -0x730 : -0x734);
    if((int)++REG(counter)%10==0) step_level(id==43 ? 1 : -1,1);
}
AT(button_hold_impl) static void button_hold_impl(u32 key)
{
    IDLE=0;
    if(BYTE(key+4)!=45) return;
    REG(GP(-0x78c))=!REG(GP(-0x78c));
    BYTE(GP(0x15f49))=REG(GP(-0x78c));
    schedule_gain(2000);
    usb_start(REG(GP(-0x78c)));
}
AT(read_key_pin) u32 read_key_pin(u32 pin)
{
    return (REG(pin<32 ? 0x20110110 : 0x20110114)>>(pin&31))&1;
}
AT(register_input) void register_input(u32 id,u32 key,u32 reader,u32 mask,u32 active)
{
    static const u32 callbacks[]={ (u32)button_press,(u32)button_release,(u32)key_noop,
        (u32)key_touch,(u32)key_touch_second,(u32)button_hold,(u32)button_repeat };
    if(id<40) REG(0x20110000+4*id)=32;
    key_init(key,reader,active,id);
    for(u32 i=0;i<7;i++) if(mask&(1u<<i)) key_bind(key,i,callbacks[i]);
    key_add(key);
    if(!(REG(0x20010020)&1)) key_timer(10,1);
}

AT(button_hold) void button_hold(u32 key) { button_hold_impl(key); }
