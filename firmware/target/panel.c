#include "device.h"
void spi_wait_byte(u32),panel_word(u32);
extern void spi_send(u32,u32),spi_start(void),pad_bit9(u32,u32),pad_direction(u32,u32),delay_ms(u32);
extern u32 spi_status8(u32),spi_ready(u32),sense_power(u32);
AT(spi_wait_byte_impl) static void spi_wait_byte_impl(u32 data)
{
    spi_send(0,data);
    while(!spi_ready(0)) {}
    while(!spi_status8(0)) {}
}
AT(panel_data) void panel_data(u32 v) { pad_bit9(21,1); spi_wait_byte(v); }
AT(panel_word_impl) static void panel_word_impl(u32 v)
{
    pad_bit9(21,1);
    spi_wait_byte((v>>8)&255);
    spi_wait_byte(v&255);
}
AT(panel_command) void panel_command(u32 v) { pad_bit9(21,0); spi_wait_byte(v); }
AT(panel_window) void panel_window(u32 x,u32 y,u32 endx,u32 endy,u32 orientation)
{
    u32 dx=orientation<2?24:0,dy=24-dx;
    panel_command(0x2a);
    panel_word(x+dx);
    panel_word(endx+dx);
    panel_command(0x2b);
    panel_word(y+dy);
    panel_word(endy+dy);
    panel_command(0x2c);
}
AT(panel_clear) void panel_clear(u32 color,u32 mode)
{
    /* Stock passes the mode as both the column end and orientation. */
    panel_window(0,0,mode,81,mode);
    for(u32 n=0;n<160*80;n++) panel_word(color);
}
/* Command, length and data bytes, terminated by a zero command. */
AT(input_mode) void input_mode(u32 orientation)
{
    static const u8 init[]={
        0xb1,3,5,60,60, 0xb2,3,5,60,60, 0xb3,6,5,60,60,5,60,60,
        0xb4,1,3, 0xc0,3,0xab,11,4, 0xc1,1,0xc5, 0xc2,2,13,0,
        0xc3,2,0x8d,0x6a, 0xc4,2,0x8d,0xee, 0xc5,1,15,
        0xe0,16,7,14,8,7,16,7,2,7,9,15,37,54,0,8,4,16,
        0xe1,16,10,13,8,7,15,7,2,7,9,15,37,53,0,9,4,16,
        0xfc,1,128, 0x3a,1,5, 0
    };
    static const u8 direction[]={8,0xc8,0x78,0xa8};
    spi_start();
    pad_direction(20,1);
    pad_direction(33,1);
    pad_direction(21,1);
    pad_bit9(20,1);
    pad_bit9(21,1);
    pad_bit9(33,0);
    pad_bit9(20,0);
    delay_ms(80);
    pad_bit9(20,1);
    delay_ms(120);
    panel_command(0x11);
    delay_ms(120);
    const u8 *p=init;
    while(*p) {
        panel_command(*p++);
        for(u32 n=*p++;n;n--) panel_data(*p++);
    }
    panel_command(0x36);
    panel_data(direction[orientation<3?orientation:3]);
    panel_command(0x21);
    panel_command(0x2a);
    panel_data(0); panel_data(26); panel_data(0); panel_data(105);
    panel_command(0x2b);
    panel_data(0); panel_data(1); panel_data(0); panel_data(160);
    panel_command(0x2c);
    panel_clear(0,orientation);
    panel_command(0x29);
}
AT(input_parameters) void input_parameters(u32 x,u32 y,u32 endx,u32 endy,u32 color,u32 orientation)
{
    panel_window(x,y,endx,endy,orientation);
    pad_bit9(21,1);
    for(;y<=endy;y++)
        for(u32 i=x;i<=endx;i++) {
            spi_wait_byte((color>>8)&255);
            spi_wait_byte(color&255);
        }
}
AT(enable_input) void enable_input(u32 index,u32 enable)
{
    REG(0x20003000)|=1u<<27;
    REG(0x20002000)|=1u<<27;
    REG(0x21003000)|=1;
    REG(0x21002000)|=1;
    REG(0x21002010)=0;
    REG(0x2101002c)=3;
    sense_power(1);
    if(index<4) {
        static const u8 channels[]={8,7,0,1};
        u32 n=channels[index],r=0x21010000+4*n,flag=4096u<<n;
        if(enable==1) {
            REG(r)=index<2?0x352c03:0x352c0f;
            if(index==2) REG(0x21005000)=32;
            if(index==3) REG(0x21005004)|=32;
            REG(0x2101004c)|=flag;
            REG(0x21010044)|=flag;
        } else {
            REG(r)&=~1u;
            REG(r)&=~0x40000u;
            REG(0x21010044)&=~flag;
        }
    }
    REG(0x21010030)=257;
    REG(0x21010040)=1;
}

AT(spi_wait_byte) void spi_wait_byte(u32 data) { spi_wait_byte_impl(data); }

AT(panel_word) void panel_word(u32 v) { panel_word_impl(v); }
