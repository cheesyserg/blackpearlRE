"""Exercise HID controls and rendered samples on the sealed RV32 image."""
from signal_test import equalizer
from device_test import *

m=equalizer((target/'black-pearl-hybrid.bin').read_bytes(),False,True)
put(m,address(0x1753c),0x8067)
p,ctx,buf=0x122000,0x121000,0x110000
def call(pc,*args):
    for i,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+i,v)
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    m.emu_start(pc,0x9800,count=1500000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800

def report(i,v=None,row=None,total=8):
    m.mem_write(p,bytes([75,128 if v is None else 1,32 if row else 31,44,0,i,0,total])+bytes(56))
    put(m,p+40,0x07505344)
    if not row: put(m,p+8,v or 0)
    if row: m.mem_write(p+8,struct.pack('<5i',*row))
    put(m,ctx,2)
    put(m,ctx+4,p)
    call(address(0x17ea8),0x120000,ctx)
    return get(m,p+8)&65535

def audio(data,hz=48000):
    put(m,gp+0x15f64,hz)
    fmt='<%di'%len(data)
    m.mem_write(buf,struct.pack(fmt,*data)+b'guard')
    call(0x4800bc40,buf,len(data))
    assert m.mem_read(buf+4*len(data),5)==b'guard'
    return list(struct.unpack(fmt,m.mem_read(buf,4*len(data))))

m.mem_write(gp-0x737,bytes(1))
x=1<<30
raw=[x,-x,123,-456]
events=[]
for pc in (0x81dc,0x533c,0x81fc):
    put(m,pc,0x8067)
    m.hook_add(UC_HOOK_CODE,lambda m,pc,*a:events.append(pc),begin=pc,end=pc)
put(m,gp-0x568,0)
# Isolate mode switching from profile storage and coefficient generation.
# tests/check_reports.py exercises these calls together.
put(m,0x480054e4,0x8067)
put(m,0x20d8,0x8067)
assert report(18)==1
report(1,100)
report(15,1)
report(14,3)
report(3,50)
report(16,1)
assert audio(raw,384000)==raw and audio(raw)==raw
for i in (15,14,3,16): report(i,0)
put(m,gp+0x15f64,384000)
report(18,0)
assert events==[0x81dc,0x533c,0x81fc] and get(m,gp+0x15f64)==48000
assert 0<audio([x,0])[0]<x
report(8,0)
assert audio([x,0])==[x,0]
report(8,100)
report(1,0)
report(15,1)
report(2,125)
report(7,19)
assert report(7)==60
samples=[x,-x]*48
for hz in (44100,48000,88200,96000):
    report(7,20)
    slow=audio(samples,hz)
    report(7,250)
    fast=audio(samples,hz)
    assert slow[0]==fast[0]==0 and slow[-2]<fast[-2]
    report(6,1)
    sub=audio(samples,hz)
    assert sub!=fast
    report(6,0)
# A high-frequency probe keeps the low-pass contribution small and
# measures the gain envelope applied to the full signal in Natural Bass.
report(7,60)
probe=[x,x,-x,-x]*120
levels=[]
for block in range(201):
    out=audio(probe)
    if block in (0,99,199,200):
        levels.append(abs(out[-1])/x)
assert levels[0]<.01 and .48<levels[1]<.52 and all(.98<v<1.02 for v in levels[2:]),levels
report(7,80)
assert audio(probe)[0]==0
report(15,0)
assert audio(probe)==probe
print("PASS Natural Bass gain at 5, 500, 1000, 1005 ms:",[round(v,3) for v in levels])
for hz in (44100,48000,88200,96000):
    for model in (1,2,3):
        report(14,model)
        for i in range(0,hz//4,240): assert not any(audio([x,-x]*240,hz))
        assert any(audio(samples,hz))
report(14,0)
report(17,6)
assert 0<audio([x,x])[0]<x
report(17,0)
report(3,25)
a=audio([x,0]*24)
assert not any(a[1:32:2]) and a[33]>0
report(10,32)
assert audio([x,0]*34)[65]>0
report(10,0)
report(9,30)
a=audio([x,0])
report(9,150)
assert audio([x,0])[1]>a[1]>0
report(3,0)
report(16,1)
for hz in (44100,48000,88200,96000):
    for units in (1,21,43,65,87,159,160,1999,2000):
        report(4,units)
        assert report(4)==units
        lag=units*hz//100000
        out=sum([audio([x,x]*48,hz) for _ in range(41)],[])
        assert out[1::2]==[0]*lag+[x]*(1968-lag)
report(11,0)
report(12,50)
out=audio([x,x])
assert 0<out[0]<x and out[1]==x
report(11,1)
report(12,100)
report(4,0)
report(16,0)
report(5,1)
assert report(5)==0
q=1<<28
report(0,1)
for rate in (44100,48000,96000,384000,768000):
    assert audio(raw,rate)==raw
m.mem_write(gp-0x737,bytes([1]))
# Model the preserved Andes limiter as identity for in-range samples.
image=(target/'black-pearl-hybrid.bin').read_bytes()
put(m,address(image.index(bytes.fromhex("ff87d7e5"))),0x13)
for i in range(6): report(i,0)
for ch in range(2): put(m,gp+0x153f4+4*ch,0x80000000)
m.mem_write(gp+0x15aec,bytes(200))
m.mem_write(gp+0x1563c,bytes(200))
for i in range(10): put(m,gp+0x15aec+20*i,q)
visits=[]
m.hook_add(UC_HOOK_CODE,lambda *args:visits.append(1),begin=0x9150,end=0x9150)
assert audio([x,-x])==[x//2,-x//2]
assert not visits
for i in range(10): put(m,gp+0x1563c+20*i,q)
put(m,gp+0x1563c,q//2)
assert audio([x,-x],384000)==[x//4,-x//4]
assert len(visits)==1
for mode,hz,limit,table in [(1,192000,10,0x157cc),(2,384000,5,0x1563c),(0,96000,6,0x1595c)]:
    report(18,mode)
    assert report(18)==mode
    m.mem_write(gp+table,bytes(200))
    for i in range(10): put(m,gp+table+20*i,q//2)
    visits.clear()
    audio([x,-x],hz)
    assert len(visits)==limit,(mode,visits)
    put(m,gp+table,q)
    visits.clear()
    audio([x,-x],hz)
    assert len(visits)==min(limit,9)
report(18,3)
assert report(18)==0
report(1,100)
assert 0<audio([x,-x])[0]<x//2
for i,v in [(3,20),(4,100),(14,2),(15,1),(16,1)]: report(i,v)
visits.clear()
audio([x,-x]*12,96000)
assert len(visits)==6
print("PASS 6/10/5 active PEQ caps, all effects at 96 kHz, tube mix, 2 ViPER bass modes, AnalogX 0-2, adjustable crossfeed, surround delay and mix, 384 kHz active-band count and exact DSP bypass")
