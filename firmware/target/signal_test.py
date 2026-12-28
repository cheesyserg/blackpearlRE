"""Compare Andes primitive inputs, state, output words and flash boot branches."""
from emulate import *
from random import Random
from itertools import product

def timing(image,stock,flags,valid=True):
    m=machine(image)
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    put(m,0x4c00000c,flags)
    put(m,0x20003024,0x18)
    put(m,0x20090008,32)
    if not valid: put(m,0x4c000004,0)
    if stock:
        # Only model the two extractions and lane branch before the ROM call.
        for off in (0x1306,0x1316,0x1354): put(m,flash+off,0x13)
        def field(m,pc,size,_):
            if pc==flash+0x1306 and (flags&192)==64:
                m.reg_write(UC_RISCV_REG_PC,flash+0x1316)
            if pc==flash+0x1316: m.reg_write(UC_RISCV_REG_S0,(flags>>5)&1)
            if pc==flash+0x1354: m.reg_write(UC_RISCV_REG_A0,m.reg_read(UC_RISCV_REG_A0)>>3&3)
        m.hook_add(UC_HOOK_CODE,field,begin=flash+0x1306,end=flash+0x1354)
    if not valid:
        run(m,flash+0x12e4,flash+0x6640)
        return
    run(m,flash+0x12e4,0x80318)
    def args(n): return [m.reg_read(UC_RISCV_REG_A0+i) for i in range(n)]
    assert args(3)==[0,flash+0x1368,168]
    m.mem_write(0,image[0x1368:0x1410])
    run(m,m.reg_read(UC_RISCV_REG_RA),0)
    parameters=args(4)
    if stock:
        for i,k in enumerate((1,2,4)):
            pc=0x3c+4*i
            put(m,pc,0x13)
            def branch(m,addr,size,pair):
                code,next_pc=pair
                if m.reg_read(UC_RISCV_REG_A3)==code: m.reg_write(UC_RISCV_REG_PC,next_pc)
            m.hook_add(UC_HOOK_CODE,branch,(k,(0x8c,0x7c,0x48)[i]),begin=pc,end=pc)
    model_cycles(m)
    m.ctl_flush_tb()
    rom=[]
    if parameters[3]==4:
        run(m,0,0x81a82)
        rom=args(4)
        run(m,m.reg_read(UC_RISCV_REG_RA),flash+0x6640)
    else: run(m,0,flash+0x6640)
    return parameters,rom,get(m,0x20090000),m.reg_read(UC_RISCV_REG_SP)

def dsp(image,stock):
    m=machine(image)
    log=[]
    def step(m,pc,size,word):
        read=lambda reg:m.reg_read(UC_RISCV_REG_ZERO+reg)
        write=lambda reg,v:m.reg_write(UC_RISCV_REG_ZERO+reg,v&0xffffffff)
        signed=lambda v:(v^0x80000000)-0x80000000
        x=read((word>>15)&31)
        if word==0xd48e167f:
            log.append(('shift',x))
            write(12,(signed(x)+128)>>8)
        else:
            y=read((word>>20)&31)
            acc=read(10)|(read(11)<<32)
            log.append((acc,x,y))
            acc+=signed(x)*signed(y)
            write(10,acc)
            write(11,acc>>32)
    count=0
    a,b=(0x8f00,0x8fb4) if stock else (0x6264,0x6640)
    for i in range(a,b,2):
        word=int.from_bytes(image[i:i+4],'little')
        if word==0xd48e167f or word&0xfe007fff==0x8400157f:
            put(m,flash+i,0x13)
            m.hook_add(UC_HOOK_CODE,step,word,begin=flash+i,end=flash+i)
            count+=1
    assert count==6
    def execute(data,coeff,state,inplace):
        src=0x110000
        out=src if inplace else src+4096
        for ptr,raw in [(src,data),(src+8192,coeff),(src+8212,state)]:
            m.mem_write(ptr,raw)
        log.clear()
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        m.reg_write(UC_RISCV_REG_SP,0x140000)
        for i,arg in enumerate((len(data)//4,src,out,src+8192,src+8212)):
            m.reg_write(UC_RISCV_REG_A0+i,arg)
        run(m,flash+0x8f00,0x9800)
        assert m.reg_read(UC_RISCV_REG_SP)==0x140000
        return log.copy(),m.mem_read(out,len(data)),m.mem_read(src+8212,20)
    return execute

def equalizer(image,stock,return_machine=False):
    m=player(image,False)
    base=UC_RISCV_REG_ZERO
    log=[]
    def operate(m,pc,size,op):
        read=lambda r:m.reg_read(base+r)
        write=lambda r,v:m.reg_write(base+r,v&0xffffffff)
        signed=lambda v:(v^0x80000000)-0x80000000
        rd=(op>>7)&31
        rs=(op>>15)&31
        second=(op>>20)&31
        x=read(rs)
        if op&127==91:
            if (op>>12)&7==0: write(rd,x+(read(second)<<((op>>25)&3)))
            else: write(rd,x&((1<<((op>>26)+1))-1))
        elif op>>25==66:
            y=read(second)
            acc=read(rd)|(read(rd+1)<<32)
            log.append(('mac',acc,x,y))
            acc+=signed(x)*signed(y)
            write(rd,acc)
            write(rd+1,acc>>32)
        else:
            acc=x|(read(rs+1)<<32)
            log.append(('shift',acc,second))
            write(rd,acc>>second)
    spans=[(0x189e4,0x18bc4)] if stock else [(0x12dcc,0x131b8),(0x17b68,0x17c34)]
    for start,end in spans:
        i=start
        while i<end:
            op=int.from_bytes(image[i:i+4],'little')
            if op&127 in (127,91):
                pc=i-ram_offset
                put(m,pc,0x13)
                m.hook_add(UC_HOOK_CODE,operate,op,begin=pc,end=pc)
            i+=4 if op&3==3 else 2
    if return_machine: return m
    def execute(stereo,n,data,coeff,history):
        src=0x110000
        for ptr,raw in ((src,data),(src+4096,coeff),(src+8192,history)):
            m.mem_write(ptr,raw)
        log.clear()
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        m.reg_write(UC_RISCV_REG_SP,0x140000)
        for i,arg in enumerate((n,src,src+4096,src+8192)):
            m.reg_write(UC_RISCV_REG_A0+i,arg)
        run(m,(0x18a98 if stereo else 0x189e4)-ram_offset,0x9800)
        assert len(log)==6*n*(1+stereo)
        return sorted(log),m.mem_read(src,len(data)),m.mem_read(src+8192,len(history))
    return execute

def test():
    stock=(target.parent/'stock.bin').read_bytes()
    hybrid=(target/'black-pearl-hybrid.bin').read_bytes()
    for flags in range(0,256,32):
        a,b=timing(stock,True,flags),timing(hybrid,False,flags)
        assert a==b,(flags,a,b)
    timing(stock,True,0,False)
    timing(hybrid,False,0,False)
    print('PASS: 9 flash boot scenarios including relocated timing code')
    orig,new=dsp(stock,True),dsp(hybrid,False)
    rng=Random(0x43131)
    count=0
    for n,inplace,k in product((1,3,16,32),(False,True),range(12)):
        p=0x38038+20*k
        coeff=stock[p:p+20] if k<10 else rng.randbytes(20)
        args=(rng.randbytes(4*n),coeff,rng.randbytes(20),inplace)
        a,b=orig(*args),new(*args)
        assert a==b,(n,inplace,k,a[0][:6],b[0][:6])
        count+=1
    print('PASS:',count,'modeled biquad operand traces, outputs and histories')

    orig,new=equalizer(stock,True),equalizer(hybrid,False)
    count=0
    for stereo,n,band in product((0,1),(1,3,10,24),range(12)):
        k=0x38038+20*band
        coeff=stock[k:k+20] if band<10 else rng.randbytes(20)
        args=stereo,n,rng.randbytes(n*(8 if stereo else 2)),coeff,rng.randbytes(40 if stereo else 20)
        a,b=orig(*args),new(*args)
        assert a==b,(stereo,n,band,a[1][:12],b[1][:12],a[2][:20],b[2][:20])
        count+=1
    print('PASS:',count,'mono and stereo EQ paths with modeled Andes arithmetic')

if __name__=='__main__': test()
