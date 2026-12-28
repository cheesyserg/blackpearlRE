"""Exercise startup and HID-only recovery on the sealed image."""
from device_test import *
import re
symbols={n:int(x,16) for x,n in re.findall(r'^ +0x([\da-f]+) +(\w+)$',
    (target/'firmware.map').read_text(),re.M)}
image=(target/'black-pearl-hybrid.bin').read_bytes()
def call(name,*args,wait=False):
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    for i,x in enumerate(args): m.reg_write(UC_RISCV_REG_A0+i,x)
    m.emu_start(symbols[name],0x9800,count=20000)
    pc=m.reg_read(UC_RISCV_REG_PC)
    if wait: assert 0x43e0<=pc<0x4468,hex(pc)
    else: assert pc==0x9800,hex(pc)

for play,vol in product([False,True],[0,100,101,145,193,194,195,220,278,1023]):
    m=player(image,False)
    for name in ('delay_ticks','delay_ms'): put(m,symbols[name],0x8067)
    m.mem_map(0x21002000,0x10000)
    put(m,0x20110110,0 if play else 32768)
    put(m,0x2011003c,0x20)
    put(m,0x21010054,vol)
    active=play and 101<=vol<=193
    call('check_recovery',wait=active)
    if not active:
        assert get(m,0x2011003c)==0x20 and not get(m,0x10002004)&4
        p,ctx=0x122000,0x121000
        put(m,symbols['send_block'],0x8067)
        put(m,ctx,2)
        put(m,ctx+4,p)
        m.mem_write(p,bytes([75,128,33])+bytes(61))
        put(m,0x21010054,499)
        call('process_audio_report',0x120000,ctx)
        assert get(m,p+4)==0x0d59454b
        assert get(m,p+8)==get(m,p+12)==(vol<<10 | play<<20)
        assert get(m,p+16)==(24 if play else 1)
        assert get(m,p+20)==(499<<10 | play<<20)
        continue
    assert get(m,0x10002004)&4
    assert m.mem_read(gp-0x6928+2,40).decode('utf-16le')=='Black Pearl Recovery'
    saved=m.context_save()
    ctx,s=gp+0x1b228,0x122000
    for kind,size in [(1,18),(2,41),(0x22,74)]:
        m.mem_write(s,struct.pack('<BBHHH',0x81 if kind==0x22 else 0x80,6,kind<<8,0,255))
        call('standard_setup',ctx,s)
        assert get(m,ctx+12)==size
        data=bytes(m.mem_read(get(m,ctx+16),size))
        if kind==1: assert data[8:12]==bytes.fromhex('0233e843')
        if kind==2: assert data[4]==1 and data[14]==3 and data[29]==0x86 and data[36]==5
        if kind==0x22: assert b'\x85\x4b' in data
    m.context_restore(saved)
    if vol==145:
        put(m,gp-0x6d8,2)
        put(m,gp-0x6d4,s)
        m.mem_write(s,b'K\x01\xff')
    else:
        put(m,gp+0x153e4,1)
    m.emu_start(m.reg_read(UC_RISCV_REG_PC),symbols['request_reset'],count=2000)
    assert m.reg_read(UC_RISCV_REG_PC)==symbols['request_reset']
# A late stable key must succeed, but one transient ADC sample must not.
for stable in (True,False):
    m=player(image,False)
    m.mem_map(0x21002000,0x10000)
    for name in ('delay_ticks','delay_ms'): put(m,symbols[name],0x8067)
    put(m,0x21010054,1023)
    def settle(m,pc,size,_):
        global ticks
        ticks+=1
        put(m,0x21010054,145 if ticks==8 or (ticks>8 and stable) else 1023)
    ticks=0
    pc=symbols['delay_ms']
    m.hook_add(UC_HOOK_CODE,settle,begin=pc,end=pc)
    call('check_recovery',wait=stable)
    if stable: assert ticks==10
print('PASS: delayed keys, transient rejection, 20 boot cases, button diagnostics, HID-only USB descriptors and host reset handoff')
