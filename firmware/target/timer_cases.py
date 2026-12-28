from itertools import product
from audio_test import address,gp,stream
import struct

def timer_cases(check,p):
    for source,enabled in product(range(6),range(2)):
        check(0x139c4,(source,359),{0x21000000:enabled,0x21000004:enabled,0x2000600c:enabled<<25})
    for source,scale in product(range(8),range(8)):
        check(0x13af8,(),{0x20002010:source+16*scale,0x21001000:963})
    for mode in range(16):
        check(0x13a60,(),{0x21001000:mode+(3<<25)+(71<<16)+(2<<12)+0x7e0})
    for i in range(4):
        check(0x12164,(23,i),{})
        check(0x11cd4,(34,i),{})
        check(0x11d40,(),{0x20110228:i*2})
    for active in range(2):
        check(0x11d74,(p,address(0x0f00),active,42),{})
    for n in range(7): check(0x11ddc,(p,n,address(0x0f00)),{})
    check(0x120ec,(p,),{gp-0x728:0})
    check(0x120ec,(p+48,),{})
    check(0x120ec,(p,),{})
    check(0x12114,(p,),{})
    check(0x12114,(p+48,),{})
    for phase,age,levels,count in product(range(8),(0,28,29,30,99,100),range(4),(1,2,15)):
        fields={p:age|(count<<16)|(phase<<24)|(levels<<30),p+8:address(0x0f00)}
        check(0x11dec,(p,),fields)
    for state,prev in product(range(3),range(2)):
        check(0x12274,(),{gp-0x728:0,stream:state,gp-0x714:1,gp-0x71c:prev,gp-0x766:15,0x20010008:15})
        check(0x12318,(),{gp+0x15f5c:prev,gp-0x72c:state,0x20010008:15})
    check(0x12530,(),{})
    for speed,play,capture,hz,remain in product((0,1,8),(0,1),(0,5),(44100,48000,88200,96000,192000),(64,65535)):
        fields={gp-0x78c:speed,gp-0x724:7 if speed==8 else 0,stream:play,gp+0x1543c:capture,
                0x20010008:15,0x20020418:remain,0x20021000:16,gp+0x15f6c:hz,
                0x2017011c:700,0x20170108:830,0x2017010c:1900,gp-0x6e0:9876}
        for n,x in enumerate((192000,1048576,96000,48000,44100)):
            fields[0x106468+4*n]=int.from_bytes(struct.pack('<f',x),'little')
        check(0x1234c,(),fields)


def serial_cases(check,p):
    for clk,rate,n in product((24000000,45158400),(0,44100,48000,768000),(1,2,3)):
        check(0x99b8,(clk,rate,n,32,p),{})
    for profile,trim in product(range(5),(0,13,0xffffffff)):
        check(0x8fb4,(0,profile,trim),{0x20010028:2000,0x20010048:4096,0x21001010:0xffffffff})
    for rate in (44100,48000,96000,176400,352800,768000,1411200):
        check(0x9358,(rate,),{gp-0x770:7,gp-0x774:2})
    for rate,bits,block,alt in product((44100,48000,384000,705600,1411200),(16,24,32),(64,128),(0,1)):
        check(0x96d0,(rate,bits,block,0,alt),{})
        for special,mode in ((0,0),(1,1),(1,2)):
            check(0x939c,(rate,bits,block,special,alt,mode),{0x20000000:0x49204480})
    for chip,hz in product((0x49004480,0x49014080,0x49104480,0x49114480,0),(384000,768000,1411200)):
        check(0x939c,(hz,32,128,0,0,0),{0x20000000:chip})

def sense_cases(check,p):
    for pin,value in product(range(39,47),[0,10,11,33,34,51,52,99,100,101,118,119,120,193,194,195,278,279,1023]):
        check(0x14b10,(pin,),{gp-0x77c:value,gp-0x780:value})
    for i,flags in product(range(5),(0,1,2,128,256,0xffffffff)):
        check(0x14a98,(i,p),{0x2101004c:flags,**{0x21010050+4*j:103+j for j in range(9)}})
        check(0x14ba4,(),{0x2101004c:flags,0x21010044:0xffffffff})
    for i,on in product((0,1),range(2)):
        check(0x14610,(15,i),{0x20110228:0})
        check(0x145dc,(4,on),{})
        check(0x1491c,(i,300),{})
        check(0x7398,(i,2,on),{0x20003000:0,0x20002000:0,0x21000004:0})
        check(0x72bc,(),{})
        check(0x7640,(),{})
        for mode in range(4):
            for entry in (0x1493c,0x149ec):
                check(entry,(),{gp+0x153c4:mode,gp+0x153c8:on})
    for src,hz in product(range(7),(0,44100,48000,96000)):
        check(0x75e0,(src,hz,1),{})
    check(0x14848,(),{})

def button_cases(check,p):
    # Compare like-for-like host levels with stock. playback_test.py covers
    # v14's deliberate change for unequal channels, on taps and repeats.
    for id,state,mode in product([14,15,39,40,41,42,43,44,45,46],range(4),[0,3]):
        fields={p+4:id,gp+0x153c4:mode,gp-0x78c:state,gp+0x15f86:0x8800,
                gp+0x15f96:0xc000c000,gp+0x16656:0,gp+0x16018:0}
        for slot in range(3): fields[gp+0x153fc+4*slot]=state
        for addr in (0x314c,0x31ec,0x346c): check(addr,(p,),fields)
    for id,count,level in product((42,43,44),(0,8,9,10,19,99),(0,0x8800,0xc000)):
        check(0x11a84,(p,),{p+4:id,gp+0x15f96:level*0x10001,gp+0x16656:0,gp-0x730:count,gp-0x734:count})
    for pin in range(64): check(0x11c9c,(pin,),{0x20110110:0xa5a55a5a,0x20110114:0x11223344})
    for i in range(18): check(0x150c8,(i,),{0x21004004:0xdeadbeef})
    for mask in range(128):
        check(0x1503c,tuple(v for j in range(7) for v in ((mask>>j)&1,1<<j)),{0x21004004:0xdeadbeef})
    check(0x13db0,(p,),{})
    for i in range(10): check(0x13d20,(p,i),{p+4*i:1<<i})
