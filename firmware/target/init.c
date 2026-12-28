#include "device.h"
#define BUS GP(0x15420)
#define BOARD GP(0x15f40)
#define FORMAT GP(0x15f64)
#define PLAY GP(0x15468)
#define CONTROL GP(0x153f0)
#define INPUT GP(0x153c4)
#define PADS 0x20110000u

extern void check_recovery(void);
extern void early_board(void), init_play(u32), init_capture(u32), init_bus(u32);
extern void init_control(u32), bind_codec(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32);
extern int init_events(u32);
extern void load_board(u32), init_ports(void), configure_play(u32);
extern void init_settings(void), enable_input(u32,u32), set_profile(u32,u32);
extern void load_levels(u32,u32), init_audio(u32), init_aux(u32);
extern void register_input(u32,u32,u32,u32,u32);
extern u32 init_input(u32);
extern void adc_setup(u32,u32,u32), delay_ms(u32);
extern int activate_input(u32);
extern u32 read_adc(u32);
extern void input_timer(u32,u32), usb_start(u32);

AT(input_init) static void init_inputs(void)
{
    register_input(15,GP(0x15f14),0x2354,35,0);
    REG(PADS+60)|=0xc0;
    static const u8 offset[] __attribute__((section(".input_table"))) =
        {132,220,176,88,44,0};
    for (u32 i=0;i<6;i++) {
        register_input(40+i,GP(0x15e0c)+offset[i],0x51c8,i<3 ? 3 : i==5 ? 32 : 99,0);
        if (i==3 || i==4) REG(PADS+60)|=0xc0;
    }
}

AT(input_check) static void check_sample(u32 sample)
{
    if (sample>5 && sample<=899 && REG(INPUT)==3) {
        activate_input(INPUT);
        input_timer(0,300);
    }
}

AT(adc_init) static void probe_input(void)
{
    if (REG(PADS+0x110)&(1u<<20)) init_input(INPUT);
    else if (!(REG(PADS+0x110)&(1u<<21))) {
        adc_setup(0,0,1);
        delay_ms(10);
        u32 sample=read_adc(2);
        init_input(INPUT);
        check_sample(sample);
    }
}

/* RAM 0xf4. Recheck the bus flag after early board setup. */
AT(application_init) int application_init(void)
{
    if (REG(BUS+8)) return 0;
    early_board();
    REG(0x10000060)=2;
    REG(0x10000088)=2;
    REG(0x10000020)=2;
    REG(0x10000024)=2;
    REG(0x1000002c)=2;
    if (REG(BUS+8)) return 0;

    init_play(PLAY);
    init_capture(GP(0x15430));
    init_bus(BUS);
    init_control(CONTROL);
    bind_codec(GP(-0x578),0,1,0x48002a38,0x48002a68,0x48002a88,
               0x48002a04,0x48002ab8,0x48002af8,0x48002b38,0x48002b40,0x48002b70);
    for (u32 i=0;i<9;i++) REG(GP(-0x740)-4*i)=0;
    init_events(GP(0x1664c));
    load_board(BOARD);
    init_ports();
    configure_play(PLAY);
    init_settings();
    BYTE(CONTROL+44)=BYTE(BOARD+24);
    HALF(FORMAT+194)=(BYTE(BOARD+31) | BYTE(BOARD+32)<<8);
    HALF(FORMAT+196)=(BYTE(BOARD+25) | BYTE(BOARD+26)<<8);
    enable_input(2,1);
    enable_input(3,1);
    REG(PADS+16)=0x210;
    check_recovery();
    REG(GP(-0x78c))=!!BYTE(BOARD+9);
    set_profile(CONTROL,BOARD+8);
    load_levels(GP(-0x770),GP(-0x774));
    restore_dsp();
    init_audio(0);
    if (!REG(GP(-0x578))) init_aux(0);
    init_inputs();
    probe_input();
    prepare_usb_identity();
    usb_start(REG(GP(-0x78c)));
    BYTE(BOARD+12)=1;
    restore_profile();
    apply_setting(1);
    ((void (*)(u32))REG(0x80080))(0x4800d798);
    return 0;
}
