"""Compare actual RV32 register results, including special values."""
from emulate import *
from random import Random
from itertools import product

def runner(path):
    m=machine(path.read_bytes())
    m.mem_write(0,path.read_bytes()[ram_offset:0x18c20])
    m.mem_write(0x100000,path.read_bytes()[0x18c20:0x1f0d0])
    m.reg_write(UC_RISCV_REG_MSTATUS,0x6000)
    m.reg_write(UC_RISCV_REG_GP,gp)
    def run_math(entry,x,y):
        for n,v in enumerate((x,x>>32,y,y>>32)):
            m.reg_write(UC_RISCV_REG_A0+n,v&0xffffffff)
        if entry==0xc920: m.reg_write(UC_RISCV_REG_F10,x|0xffffffff00000000)
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        m.reg_write(UC_RISCV_REG_SP,0x140000)
        m.emu_start(flash+entry,0x9800,count=20000)
        assert m.reg_read(UC_RISCV_REG_PC)==0x9800
        assert m.reg_read(UC_RISCV_REG_SP)==0x140000
        out=m.reg_read(UC_RISCV_REG_A0)
        if entry in (0xc048,0xc04e,0xc280,0xc51c,0xc920,0xca4c,0xcac4):
            out|=m.reg_read(UC_RISCV_REG_A1)<<32
        return out
    return run_math

def test():
    stock=runner(target.parent/'stock.bin')
    hybrid=runner(target/'black-pearl-hybrid.bin')
    rng=Random(43131)
    fixed=[0,1,2,1<<51,(1<<52)-1,1<<52,0x3ff0000000000000,0x4000000000000000,
           0x7fefffffffffffff,0x7ff0000000000000,0x7ff8000000000000]
    fixed+=[n|(1<<63) for n in fixed]
    total=errors=0
    for entry in (0xc048,0xc04e,0xc280,0xc51c,0xc97e,0xc9e4,0xcb1c,0xcb20,0xcbb0,0xca4c,0xcac4,0xcbd8,0xc920):
        cases=list(product(fixed,fixed)) if entry<0xc920 or entry in (0xcb1c,0xcb20,0xcbb0) else [(x,0) for x in fixed]
        cases.extend((rng.getrandbits(64),rng.getrandbits(64)) for _ in range(500))
        if entry==0xc920:
            cases=[(x&0xffffffff,0) for x,y in cases]+[(x,0) for x in (0x80000000,0x7f800000,0xff800000,0x7fc00000,0x800000,0x7fffff)]
        failed=0
        for x,y in cases:
            a,b=stock(entry,x,y),hybrid(entry,x,y)
            if a!=b:
                if not failed: print('mismatch',*[hex(n) for n in (entry,x,y,a,b)])
                failed+=1
            total+=1
        if failed: print(hex(entry),failed)
        errors+=failed
    assert not errors,errors
    print('PASS:',total,'software arithmetic comparisons')
if __name__=='__main__': test()
