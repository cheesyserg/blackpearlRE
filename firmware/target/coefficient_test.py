from emulate import *
from audio_test import address
import math
def setup(stock,model=True):
    b=(target.parent/'stock.bin' if stock else target/'black-pearl-hybrid.bin').read_bytes()
    m=machine(b)
    m.mem_write(0,b[ram_offset:0x18c20])
    m.mem_write(0x100000,b[0x18c20:0x1f0d0])
    m.reg_write(UC_RISCV_REG_MSTATUS,0x6000)
    m.reg_write(UC_RISCV_REG_GP,gp)
    def hook(i,fn):
        pc=address(i)
        put(m,pc,0x8067)
        m.hook_add(UC_HOOK_CODE,fn,i,begin=pc,end=pc)
    def op(m,pc,size,i):
        word=int.from_bytes(b[i:i+4],'little')
        reg=UC_RISCV_REG_ZERO
        x=m.reg_read(reg+((word>>15)&31))
        if i==0x11104: result=(x&65535)-((x&32768)<<1)
        elif i==0x111de: result=x+4*m.reg_read(UC_RISCV_REG_S4)
        else: result=get(m,gp-2048+((word>>20)&124))
        m.reg_write(reg+((word>>7)&31),result&0xffffffff)
    def extended(m,pc,size,i):
        op=int.from_bytes(b[i:i+4],'little')
        reg=UC_RISCV_REG_ZERO
        rd=reg+((op>>7)&31)
        src=reg+((op>>15)&31)
        arg=(op>>20)&31
        x=m.reg_read(src)
        y=m.reg_read(reg+arg)
        kind=(op>>12)&7
        if op&127==127:
            if kind==1:
                left=x+(m.reg_read(src+1)<<32)
                right=y+(m.reg_read(reg+arg+1)<<32)
                result=left-right if (op>>25)&1 else left+right
                m.reg_write(rd+1,(result>>32)&0xffffffff)
            else: result=x>>31
        elif op&127==43:
            if i==0xa604: result=get(m,gp-0x76c)
            else: raise ValueError(hex(i))
        elif kind==0: result=x+(y<<((op>>25)&3))
        elif kind==2:
            top=op>>26
            result=(x&((1<<(top+1))-1))>>arg
        else:
            imm=arg|((op>>2)&32)|((op>>24)&64)
            taken=bool(x&(1<<arg))==bool(op&0x40000000) if kind==7 else (x==imm)==(kind==5)
            d=((op>>20)&0x3e0)|((op>>7)&30)|((op>>21)&1024)
            if taken: m.reg_write(UC_RISCV_REG_PC,pc+d-2048*(d>=1024))
            return
        m.reg_write(rd,result&0xffffffff)
    if stock and not model:
        i=0x9b60
        while i<0xc048:
            if b[i]&127 in (43,91,127):
                hook(i,extended)
                put(m,address(i),0x13)
            i+=2 if b[i]&3!=3 else 4
    if stock:
        i=0x110cc
        while i<0x11814:
            if b[i]&127 in (43,91):
                hook(i,op)
                put(m,address(i),0x13)
            i+=2 if b[i]&3!=3 else 4
    args=UC_RISCV_REG_A0
    def calc(m,pc,size,i):
        a,b,c,d=[m.reg_read(args+k) for k in range(4)]
        x,y=struct.unpack('<dd',struct.pack('<IIII',a,b,c,d))
        if i==0xa5cc:
            m.mem_write(c,struct.pack('<d',math.sin(x)))
            m.mem_write(d,struct.pack('<d',math.cos(x)))
            return
        if i==0x9b60: result=math.pow(x,y)
        elif i==0xa5f0: result=math.sqrt(x)
        lo,hi=struct.unpack('<II',struct.pack('<d',result))
        m.reg_write(args,lo)
        m.reg_write(args+1,hi)
    if model:
        for i in (0xa5cc,0x9b60,0xa5f0): hook(i,calc)
    def generate(mode,gain=1134,freq=1623,q=367,hz=48000):
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        m.reg_write(UC_RISCV_REG_SP,0x140000)
        for j,x in enumerate([0x120000,gain,freq,q,mode,hz]):m.reg_write(args+j,x&0xffffffff)
        try: m.emu_start(address(0x110cc),0x9800,count=150000)
        except Exception:
            print(hex(m.reg_read(UC_RISCV_REG_PC)))
            raise
        assert m.reg_read(UC_RISCV_REG_PC)==0x9800
        return struct.unpack('<5i',m.mem_read(0x120000,20))
    return generate

def test():
    stock,compiled=setup(True,False),setup(False,False)
    reference=setup(True)
    count=0
    for mode in range(9):
        for rate in (44100,48000,88200,96000,176400,192000,352800,384000,705600,768000):
            for gain,freq,q in ((-1536,31,192),(0,1000,256),(1134,1623,367),(768,18000,384)):
                args=mode,gain,freq,q,rate
                a,b=stock(*args),compiled(*args)
                expected=reference(*args)
                assert a==b==expected,(args,a,b,expected)
                count+=1
    print('PASS:',count,'Q28 coefficient sets against stock and Python math reference')
if __name__=='__main__': test()
