"""Execute the compiled HID and codec paths with two modeled DACs."""
from device_test import *

m=player((target/'black-pearl-hybrid.bin').read_bytes(),False)
key,ctrl,patch=0x10010,0xc0001,0xc0056
chips={d:{0x10000:0x43,0x10001:0x13,0x10002:0x12,ctrl:v,key:0}
       for d,v in ((0x31,0xa0),(0x33,0x55))}
writes=[]
drop=[]
bad_patch=False
def bus(m,pc,size,i):
    if pc!=address(i): return
    dev,reg,x=[m.reg_read(UC_RISCV_REG_A0+j) for j in range(3)]
    chip=chips[dev]
    if reg in (ctrl,patch): assert chip[key]==0x99
    if i==0xf948:
        if reg==ctrl:
            writes.append((dev,x))
            if drop and drop[0]==dev:
                drop.pop(0)
                m.reg_write(UC_RISCV_REG_A0,1)
                return
        chip[reg]=x&255
    else:
        v=0 if bad_patch and dev==0x33 and reg==patch else chip.get(reg,0)
        m.mem_write(x,bytes([v]))
    m.reg_write(UC_RISCV_REG_A0,0)

for i in (0xf948,0xf9a8,0x1753c,0x14c84):
    pc=address(i)
    put(m,pc,0x8067)
    if i in (0xf948,0xf9a8): m.hook_add(UC_HOOK_CODE,bus,i,begin=pc,end=pc)

def call(entry,*args):
    for j,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+j,v)
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    m.emu_start(address(entry),0x9800,count=300000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800,hex(m.reg_read(UC_RISCV_REG_PC))

def report(value=None,tag=0x01455244):
    p,ctx=0x122000,0x121000
    put(m,ctx,2)
    put(m,ctx+4,p)
    m.mem_write(p,bytes([75,128 if value is None else 1,30,1,value or 0])+bytes(59))
    put(m,p+12,tag)
    call(0x17ea8,0x120000,ctx)
    if value is None:
        assert get(m,p+16)==0x01455244
        return tuple(m.mem_read(p+4,3))

def init(hz=48000,mode=0):
    writes.clear()
    call(0x2a04,hz,mode,11,22)
    assert all(c[key]==0 for c in chips.values())
    return tuple(c[ctrl] for c in chips.values())

assert init()==(0xa0,0x55) and not writes
report(2,0)
report(3)
assert report()==(0,0,0)
report(2)
assert report()==(2,1,0) and not writes
for hz in (44100,48000,88200,96000,176400,192000,352800,384000,705600,768000):
    assert init(hz)==(0xa1,0x55) and writes==[(0x31,0xa1),(0x33,0x55)]
    assert report()==(2,2,3)
for mode in (1,2):
    init(176400,mode)
    assert not writes and report()==(2,1,0)
put(m,stream,1)
put(m,stream+44,0)
report(1)
assert get(m,stream)==2
assert init()==(0xa0,0x54) and report()==(1,2,3)
report(0)
assert init()==(0xa0,0x55) and report()==(0,0,3)
init()
assert not writes
report(2)
chips[0x33][0x10001]=0
init()
assert report()==(2,3,0) and not writes
chips[0x33][0x10001]=0x13
bad_patch=True
init()
assert report()==(2,4,0) and not writes
bad_patch=False
report(1)
assert init()==(0xa0,0x54)
report(2)
drop.append(0x33)
assert init()==(0xa0,0x54) and report()==(2,5,1) and len(writes)==4
drop.extend([0x33,0x31])
assert init()==(0xa1,0x54) and report()==(2,6,1)
print("PASS dual DAC simulation, 10 PCM rates, DSD deferral, stock, ID, readback and rollback")
