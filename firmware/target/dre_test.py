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
    assert reg!=0x0c0010, "unexpected access to superseded DRE address"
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

def report(value=None,tag=0x01455244,preview=False):
    p,ctx=0x122000,0x121000
    put(m,ctx,2)
    put(m,ctx+4,p)
    m.mem_write(p,bytes([75,128 if value is None else 1,30,1,value or 0])+bytes(59))
    put(m,p+12,tag)
    if preview: put(m,p+28,0x01565250)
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
restore=next(int(line.split()[0],16) for line in (target/'firmware.map').read_text().splitlines()
             if line.split()[-1:]==['dre_restore'])
call(restore-0x48000000,2)  # Legacy saved On falls back to Stock.
assert report()==(0,0,0) and init()==(0xa0,0x55) and not writes
report(1,preview=True)
assert report(preview=True)[0]==1 and report()[0]==0
assert init()==(0xa0,0x54)
report(0,preview=True)
assert init()==(0xa0,0x55) and report()[0]==0
print("PASS preview and restore DRE on both chips without committing")
call(restore-0x48000000,0)
writes.clear()
report(1,0)
report(3)
report(2)  # Removed forced-On request
assert report()==(0,0,0)
report(1)
assert report()==(1,1,0) and not writes
for hz in (44100,48000,88200,96000,176400,192000,352800,384000,705600,768000):
    assert init(hz)==(0xa0,0x54) and writes==[(0x31,0xa0),(0x33,0x54)]
    assert report()==(1,2,3)
for mode in (1,2):
    init(176400,mode)
    assert not writes and report()==(1,1,0)
put(m,stream,1)
put(m,stream+44,0)
report(1)
assert get(m,stream)==2
assert init()==(0xa0,0x54) and report()==(1,2,3)
report(0)
assert init()==(0xa0,0x55) and report()==(0,0,3)
init()
assert not writes
report(1)
chips[0x33][0x10001]=0
init()
assert report()==(1,3,0) and not writes
chips[0x33][0x10001]=0x13
bad_patch=True
init()
assert report()==(1,4,0) and not writes
bad_patch=False
chips[0x31][ctrl]=0xa1
drop.append(0x33)
assert init()==(0xa1,0x55) and report()==(1,5,1) and len(writes)==4
drop.extend([0x33,0x31])
assert init()==(0xa0,0x55) and report()==(1,6,1)
print("PASS dual DAC simulation, 10 PCM rates, DSD deferral, stock, ID, readback and rollback")

# Test the public Device controls through HID and the two modeled I2C buses.
def board_option(command,value):
    p,ctx=0x122000,0x121000
    for direction in (1,128):
        put(m,ctx,2)
        put(m,ctx+4,p)
        m.mem_write(p,bytes([75,direction,command,1,value if direction==1 else 0])+bytes(59))
        call(0x17ea8,0x120000,ctx)
    assert m.mem_read(p+4,1)[0]==value

for topology,rails in enumerate((0x06,0x1e)):
    board_option(29,topology)
    for number,bits in enumerate((0x00,0x40,0x80,0xc0,0x20),1):
        board_option(17,number)
        for chip in chips.values():
            chip[0x90000]=0x02
            chip[0xb0000]=0
        init()
        for chip in chips.values():
            assert chip[0x90000]==(bits|0x02)
            assert chip[0xb0000]==rails
    for chip in chips.values(): chip[0xb0000]=0
    init(176400,1)
    assert all(chip[0xb0000]==rails for chip in chips.values())
print("PASS five PCM filters and Class AB/H register selection on both DACs")

# Leave the ordinary board settings at NON OS / Class H, then preview
# SLOW-LL and Class AB. An unrelated board save must use the original values.
def preview_option(index,value):
    p,ctx=0x122000,0x121000
    put(m,ctx,2)
    put(m,ctx+4,p)
    m.mem_write(p,bytes([75,1,35,2,value,index])+bytes(58))
    put(m,p+28,0x01565250)
    call(0x17ea8,0x120000,ctx)

m.mem_write(gp+0x15f4f,bytes([1]))
preview_option(2,0)
preview_option(0,2)
preview_option(1,0)
init()
for chip in chips.values():
    assert chip[0x90000]==0x82 and chip[0xb0000]==6
record=0x123000
call(ram_offset+0x4a50,gp+0x15f40,record)
assert m.mem_read(record+19,1)[0]==1
assert m.mem_read(record+14,1)[0]==4 and m.mem_read(record+22,1)[0]==1
preview_option(0,4)
preview_option(1,1)
init()
assert all(c[0x90000]==0x22 and c[0xb0000]==0x1e for c in chips.values())
print("PASS RAM preview and discard on both chips, board serialization excludes preview")
