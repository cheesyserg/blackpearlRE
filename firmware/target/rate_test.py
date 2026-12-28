"""Run the sealed image through the clock RANGE, SET_CUR and HID paths."""
from device_test import *
m=player((target/'black-pearl-hybrid.bin').read_bytes(),False)
p,ctx,setup,play,fmt,usb=0x122000,0x121000,0x120000,gp+0x15468,gp+0x15f64,0x200d0000
def call(pc,*args):
    for i,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+i,v)
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    m.emu_start(pc,0x9800,count=100000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800
def stub(pc,fn):
    put(m,pc,0x8067)
    m.hook_add(UC_HOOK_CODE,fn,begin=pc,end=pc)
events=[]
for pc in (0x81dc,0x533c,0x81fc):
    stub(pc,lambda m,pc,*a:events.append(pc))
put(m,gp-0x568,0)
# Isolate mode switching from profile storage and coefficient generation.
# tests/check_reports.py exercises these calls together.
put(m,0x480054e4,0x8067)
put(m,0x20d8,0x8067)
stub(0x76c8,lambda m,*a:put(m,m.reg_read(UC_RISCV_REG_A2),hz))
stub(0x7c70,lambda *a:None)
call(0x480043e0)
rates=[44100,48000,88200,96000,176400,192000,352800,384000]
def descriptor(kind,index,n):
    m.mem_write(setup,struct.pack('<BBHHH',128,6,(kind<<8)|index,0x409 if kind==3 else 0,n))
    call(0x6dd0,ctx,setup)
    return bytes(m.mem_read(get(m,ctx+16),get(m,ctx+12)))
def verify_identity(mode):
    for high in (0,1):
        put(m,gp-0x78c,high)
        dev=descriptor(1,0,18)
        assert dev[8:12]==bytes.fromhex("0233e843") and dev[14:17]==bytes([1,2,3])
        for index,name in [(1,"TTGK Technology"),(2,"Black Pearl "+["DSP","Standard","Extended"][mode]),(3,"330243E8250828"+"DSX"[mode])]:
            data=name.encode("utf-16-le")
            expected=bytes([len(data)+2,3])+data
            for n in (2,7,255):
                actual=descriptor(3,index,n)
                assert actual==expected[:n],(mode,high,index,n,actual,expected)
call(0x8d50)
verify_identity(1)
def switch(value):
    m.mem_write(p,bytes([75,1,31,40,0,18])+bytes(58))
    put(m,p+8,value)
    put(m,p+40,0x07505344)
    put(m,ctx,2)
    put(m,ctx+4,p)
    events.clear()
    call(address(0x17ea8),0x120100,ctx)
    assert events==[0x81dc,0x533c,0x81fc]
    verify_identity(value)
for skip,next_mode in ((1,2),(2,1),(1,0),(0,2),(2,0),(0,1)):
    limit=4+2*skip
    for unit,expected in [(1,rates[:limit]),(27,rates[:2])]:
        for n in [2,255]:
            m.mem_write(setup,struct.pack('<BBHHH',161,2,256,unit<<8,n))
            call(0x33d4,ctx,setup)
            body=struct.pack('<H',len(expected))+b''.join(struct.pack('<III',r,r,0) for r in expected)
            assert get(m,ctx+12)==len(body[:n])
            assert m.mem_read(get(m,ctx+16),len(body[:n]))==body[:n]
    for high in (0,1):
        for hz in rates+[0,96001,705600,768000,0x100bb80]:
            if not high and hz>=1<<24: continue # UAC1 carries only three bytes
            put(m,fmt,44100)
            put(m,play+20,1)
            put(m,usb+24,4 if high else 3)
            put(m,usb+16,1<<16)
            call(0x48006264 if high else 0x4800501c,play,fmt,ctx,0x120500)
            ok=hz in rates[:limit if high else 4]
            assert get(m,fmt)==(hz if ok else 44100),(skip,high,hz,get(m,fmt))
            assert bool(get(m,usb+16)&0x200000)!=ok
            assert get(m,play+20)==0
    put(m,fmt,rates[limit-1])
    switch(next_mode)
    assert get(m,fmt)==(48000 if next_mode<skip else rates[limit-1])
print('PASS mode serials and product names, clock lists, capture isolation, USB reattach and UAC1/UAC2 rate enforcement')
