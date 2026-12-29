"""RV32 smoke and differential tests. Requires unicorn 2.1.4."""
from pathlib import Path
import struct
from unicorn import Uc,UC_ARCH_RISCV,UC_MODE_RISCV32,UC_HOOK_CODE,UC_HOOK_MEM_WRITE
from unicorn.riscv_const import *

target=Path(__file__).resolve().parent
flash=0x48000000
gp=0x106c18
ram_offset=0xf948
stream=gp+0x15468
fmt=gp+0x15f64
buf=gp-0x54c
def put(m,p,x):
    m.mem_write(p,struct.pack('<I',x&0xffffffff))
def get(m,p):
    return int.from_bytes(m.mem_read(p,4),'little')
def run(m,start,stop):
    try:
        m.emu_start(start,stop,count=5000)
    except Exception as error:
        raise RuntimeError('PC=%#x'%m.reg_read(UC_RISCV_REG_PC)) from error
    assert m.reg_read(UC_RISCV_REG_PC)==stop,hex(m.reg_read(UC_RISCV_REG_PC))
def machine(data):
    m=Uc(UC_ARCH_RISCV,UC_MODE_RISCV32)
    for address,size in [(0,0x140000),(flash,0x40000),(0x4c000000,0x1000),
                         (0x10000000,0x3000),(0x20000000,0x120000),(0x21001000,4096)]:
        m.mem_map(address,size)
    m.mem_write(flash,data)
    m.mem_write(0x4c000000,data[:4096])
    m.mem_write(0x100000,b'\xa5'*0x22000)
    return m

def model_cycles(m):
    def elapsed(m,pc,size,rd):
        m.reg_write(rd,101)
    raw=m.mem_read(0,168)
    count=0
    for i in range(0,168,2):
        ins=int.from_bytes(raw[i:i+4],'little')
        if ins&0xfffff07f==0xb0002073:
            put(m,i,0x13)
            m.hook_add(UC_HOOK_CODE,elapsed,UC_RISCV_REG_ZERO+((ins>>7)&31),begin=i,end=i)
            count+=1
    assert count==1

def boot(data):
    m=machine(data)
    # Model the cold-start bbc, then omit two Andes-specific CSR writes.
    run(m,flash,flash+0x66)
    assert get(m,0x20000010)==0
    run(m,flash+0xa0,flash+0x1056)
    run(m,flash+0x105a,flash+0x105e)
    run(m,flash+0x1062,0x80318)
    assert m.reg_read(UC_RISCV_REG_MTVEC)==flash+0x1500
    assert m.reg_read(UC_RISCV_REG_SP)%16==0
    assert m.reg_read(UC_RISCV_REG_GP)==gp
    assert [m.reg_read(UC_RISCV_REG_A0+i) for i in range(3)]==[0,flash+0x1368,168]
    def rom():
        dst,src,n=[m.reg_read(UC_RISCV_REG_A0+i) for i in range(3)]
        m.mem_write(dst,bytes(m.mem_read(src,n)) if src else bytes(n))
        return m.reg_read(UC_RISCV_REG_RA)
    run(m,rom(),0)
    assert [m.reg_read(UC_RISCV_REG_A0+i) for i in range(4)]==[0,0,24000000,2]
    put(m,0x20090008,32)
    # Unicorn does not advance mcycle predictably inside a tight poll.
    model_cycles(m)
    m.ctl_flush_tb()  # drop the previous stop block at address zero
    run(m,0,0x80318)
    assert get(m,0x20090000)==0x0236f30d
    run(m,rom(),0x80318)
    run(m,rom(),0x80410)
    run(m,rom(),0xf4)
    assert bytes(m.mem_read(0,0x92ce))==data[0xf948:0x18c16]
    assert bytes(m.mem_read(0x100000,0x64b0))==data[0x18c20:0x1f0d0]
    assert not any(m.mem_read(0x1064b0,0x1bae0))
    assert get(m,0x10002000)==0xfffffffe and get(m,0x10002004)==0x7ff
    print('PASS: modeled reset through RAM application entry 0xf4, vectors, GP, data, BSS, IRQ enables')
    return m


def model_andes(m, data):
    # Only intercept custom instructions in the original ring routine.
    ops = {}
    i = 0x15a64
    while i < 0x15da4:
        if data[i] & 127 in (127,11,43,91,123):
            ops[i-ram_offset] = data[i:i+4].hex()
            put(m,i-ram_offset,0x13)
        i += 4 if data[i]&3 == 3 else 2

    def step(m,pc,size,ctx):
        op = ops.get(pc)
        if not op:
            return
        a3,a4,a5 = [m.reg_read(UC_RISCV_REG_A3+j) for j in range(3)]
        def jump(offset):
            m.reg_write(UC_RISCV_REG_PC,offset-ram_offset)
        if op == '5bd31700':
            if a5 == 1: jump(0x15a6c)
        elif op == '5bd41600':
            if a3 == 1: jump(0x15ab4)
        elif op == '5b782706':
            if not a4&4: jump(0x15b48)
        elif op == 'aba7ff8e': a5 = get(m,0x106504)
        elif op == 'aba67f87': a3 = get(m,0x10648c)
        elif op == 'dba7073c': a5 &= 65535
        elif op == '5b27073c': a4 &= 65535
        elif op == 'abcbff8e': put(m,0x10650c,a5)
        elif op == '2ba77f8f': a4 = get(m,0x10650c)
        elif op == '8ba75f91': a5 = m.mem_read(0x10652c,1)[0]
        elif op == 'abc9ff8e': put(m,0x106508,a5)
        # Inferred fused operations, not independently hardware verified.
        elif op == '7f97d7c4': a4 += a5*a3
        elif op == '7f97d7c6': a4 -= a5*a3
        else: raise ValueError(op)
        for j,v in enumerate((a3,a4,a5)):
            m.reg_write(UC_RISCV_REG_A3+j,v & 0xffffffff)
    m.hook_add(UC_HOOK_CODE,step,begin=0x611c,end=0x645b)

def player(data,stock):
    m = machine(data)
    m.mem_write(0x100000,data[0x18c20:0x1f0d0])
    m.mem_write(0,data[ram_offset:0x18c16])
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.reg_write(UC_RISCV_REG_GP,gp)
    m.reg_write(UC_RISCV_REG_MSTATUS,0x6000)
    if stock: model_andes(m,data)
    return m

def compare(image):
    machines = player((target.parent/'stock.bin').read_bytes(),True),player(image,False)
    watched = [stream+32,stream+36,stream+52,0x106508,0x10650c,0x21001014,
               0x2000801c,0x20021000,0x20021004,0x10002000,0x20002000,0x20003000]
    watched += [base+i for base in (0x20020200,0x20020700) for i in range(0,24,4)]
    starts = [[],[]]
    def record(m,access,address,size,value,log):
        log.append(value)
    for m,log in zip(machines,starts):
        m.hook_add(UC_HOOK_MEM_WRITE,record,log,begin=0x20021000,end=0x20021003)
    count = 0
    def frame(pos,reader=0,waiting=0,phase=0,speed=0,active=4):
        nonlocal count
        for log in starts: log.clear()
        for m in machines:
            put(m,stream+24,pos*(bits//8))
            put(m,stream+52,waiting)
            put(m,0x106504,phase)
            put(m,0x10648c,speed)
            put(m,0x20020218,(4800-reader)*4)
            put(m,0x20021000,active)
            for j,value in enumerate((stream,fmt,buf)):
                m.reg_write(UC_RISCV_REG_A0+j,value)
            m.reg_write(UC_RISCV_REG_RA,0x9500)
            run(m,0x611c,0x9500)
        expected = [0x40004,0x800080] if waiting and 2400 < pos < 3600 else []
        # v19 also starts at exactly half full or after a late wake.
        if waiting and pos>=2400 and not expected:
            assert starts == [[],[0x40004,0x800080]], starts
            # Resynchronize side effects before the next differential frame.
            for p in watched:
                put(machines[1],p,get(machines[0],p))
            count += 1
            return
        assert starts == [expected,expected], starts
        for p in watched:
            x,y = [get(m,p) for m in machines]
            assert x==y,(count,hz,bits,mode,pos,reader,hex(p),hex(x),hex(y))
        count += 1
    for hz in (44100,48000,96000,352800,768000):
        for bits in (16,24,32):
            for mode in (0,1):
                for m in machines:
                    m.mem_write(stream,bytes(56))
                    for p,v in [(stream,1),(stream+12,4800),(fmt,hz),(fmt+4,bits),
                                (0x10652c,mode),(0x20020210,19199),(0x21001014,100000)]:
                        put(m,p,v)
                for pos in (2400,2401,3599,3600):
                    frame(pos,waiting=1)
                for pos in (0,1,1199,1200,2400,3600,3601,4799,0):
                    frame(pos)
                    frame(pos,3500)
                for phase in (1,10,79,80):
                    for speed in (0,1):
                        frame(12,4790,phase=phase,speed=speed)
                frame(13,100,active=0)
    print('PASS:',count,'modeled stock vs hybrid streaming calls')

if __name__=='__main__':
    image=(target/'black-pearl-hybrid.bin').read_bytes()
    boot(image)
    compare(image)
