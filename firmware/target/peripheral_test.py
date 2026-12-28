"""Differential tests of the compiled peripheral paths with passive MMIO and ROM recorders."""
from board_trace import *

def fixture(stock,bands=False,design=False):
    m,log=board(stock,buttons=True,bands=bands)
    m.mem_map(0x4c037000,4096)
    m.mem_write(0x4c037000,bytes(m.mem_read(0x48037000,71)))
    def record(m,pc,size,args):
        name,n=args
        values=[m.reg_read(UC_RISCV_REG_A0+j) for j in range(n)]
        if name==0x8225e:
            src,dst,count=values
            m.mem_write(dst,bytes(m.mem_read(0x48000000+src,count)))
            values[1]='buffer'
        if name==0x82200:
            values[1]=bytes(m.mem_read(values[1],values[2])).hex()
        log.append((hex(name),*values))
        m.reg_write(UC_RISCV_REG_A0,0)
    for i,n in [(0x82356,1),(0x8236e,1),(0x8213c,2),(0x82200,3),(0x8225e,3),
                (0x8958,3),(0x8088,1),(0x14848,0),(0x8240,2),(0x1753c,3),
                (0x11814,2),(0x11a20,1),(0x110cc,6)]:
        if design and i==0x110cc: continue
        if bands and i in (0x11814,0x11a20): continue
        pc=i if i>0x80000 else address(i)
        put(m,pc,0x8067)
        m.hook_add(UC_HOOK_CODE,record,(i,n),begin=pc,end=pc)
    return m,log

def service_checks():
    m,log=fixture(False)
    packet,ctx,report=0x120000,0x121000,0x122000
    def run(entry,args,stop=0x9800):
        m.reg_write(UC_RISCV_REG_SP,0x140000)
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        for j,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+j,v)
        log.clear()
        m.emu_start(address(entry),stop,count=10000)
        assert m.reg_read(UC_RISCV_REG_PC)==stop
        if stop==0x9800: assert m.reg_read(UC_RISCV_REG_SP)==0x140000
    count=0
    for request in range(256):
        put(m,gp+0x153e4,0)
        put(m,usb+16,0x1234)
        put(m,report,0x40|(request<<8))
        run(0x16db4,(ctx,report))
        expected=[(gp+0x153e4,4,1)] if request==15 else []
        reply=0x60 if request in (2,8) else 0x40
        assert log==expected+[(usb+16,4,(reply<<16)|0x1234)],(request,log)
        count+=1
    for tag,state,direction,cmd in product((0x4b,0x54),(0,1,2),(1,128,7),(0,13,254)):
        put(m,ctx,state)
        put(m,ctx+4,report)
        put(m,report,tag|(direction<<8)|(cmd<<16))
        run(0x17ea8,(packet,ctx))
        assert log==([(ctx,4,1)] if tag==0x4b else []),log
        assert m.reg_read(UC_RISCV_REG_A0)==0
        count+=1
    put(m,ctx,2)
    put(m,report,0xff014b)
    run(0x17ea8,(packet,ctx),address(0xff9c))
    assert log==[('0x14cbc',10)],log
    print('PASS:',count+1,'USB vendor responses, report completion and reset handoff')

def test():
    service_checks()
    pair=fixture(True),fixture(False)
    count=0
    p=0x120000
    q=p+4096
    def check(i,args,fields,compare_memory=False):
        nonlocal count
        traces=[]
        for m,log in pair:
            for ptr,v in fields.items(): put(m,ptr,v)
            m.reg_write(UC_RISCV_REG_SP,0x140000)
            for j,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+j,v&0xffffffff)
            m.reg_write(UC_RISCV_REG_RA,0x9800)
            log.clear()
            try:
                m.emu_start(address(i),0x9800,count=200000)
            except Exception:
                print('fault',hex(i),args,hex(m.reg_read(UC_RISCV_REG_PC)))
                raise
            assert m.reg_read(UC_RISCV_REG_PC)==0x9800,(hex(i),hex(m.reg_read(UC_RISCV_REG_PC)))
            assert m.reg_read(UC_RISCV_REG_SP)==0x140000
            if compare_memory:
                writes={a+j for a,n,*rest in log if isinstance(a,int) and a<0x140000 for j in range(n)}
                calls=[r for r in log if isinstance(r[0],str) or r[0]>=0x140000]
                traces.append(calls+[(hex(a),m.mem_read(a,1)[0]) for a in sorted(writes)])
            else: traces.append(log[:])
        a,b=traces
        if a!=b:
            j=next((k for k,t in enumerate(zip(a,b)) if t[0]!=t[1]),min(len(a),len(b)))
            raise AssertionError((count,hex(i),args,j,str(a[j:j+3])[:250],str(b[j:j+3])[:250]))
        count+=1
    check(0xfec4,(p,),{})
    check(0x13bb8,(16,),{0x200020f4:2,0x21001020:1})
    for pin,mask in ((15,35),(40,3),(41,3),(42,3),(43,99),(44,99),(45,32)):
        check(0x34b8,(pin,p,0x51c8,mask,0),{gp-0x728:0,0x20010020:1})
    for mode in range(5):
        check(0x8290,(mode,),{})
        check(0x8620,(1,3,4,5,0xabcd,mode),{})
        for on in (0,1):
            check(0x8698,(mode,on),{0x21010044:0xffffffff})
    for rate,bits in product([44100,48000,96000,192000,384000,1234],[16,24,32]):
        check(0x1532c,(p,rate,bits),{})
        check(0x151d4,(p,rate,bits),{})
    for bank in (8,11,22): check(0x15194,(p,bank),{})
    for ch,gain in product(range(5),(-300,-1,0,128,1535,1536,7679,9216,12000,32767)):
        check(0x1377c,(gain,0,0,ch),{gp+0x16654:0,gp+0x1601c:0,0x20120080:0xdeadbeef,0x20120088:0xdabbad00})
        check(0x7c58,(gain,-12000,7200,ch),{gp+0x16656:0,gp+0x16018:0})
    for mode in range(5):
        check(0x7ca4,(p,),{p:0,p+4:48000,p+12:mode,p+64:1,gp+0x15f86:0x8800})
    for i in (0x13f14,0x14444,0x144d4,0x14118):
        # Stock's final bank loop runs beyond the record when this flag is 2.
        fields={0x20090008:32}
        if i==0x14118: fields[0x48038ad0]=1
        check(i,(p,),fields,True)
    for direction,cmd in product([1,128],[1,2,3,4,5,9,10,12,14,17,22,23,24,25,26,29]):
        for v in (0,1,2,3,4):
            if cmd==26 and v: continue
            check(0x17ea8,(p,q),{q:2,q+4:p+64,p+64:75+direction*256+(cmd<<16),
                                 p+68:v+0x81230200,p+92:0x00123456,p+96:0x11223344,
                                 gp+0x15f86:0x8800,0x20090008:32},True)
    # Validate the bounded eight-band copy with original factory data.
    m,log=pair[1]
    put(m,0x48038ad0,0xffff0002)
    marker=0xabcdef01
    put(m,p+0xbb4,marker)
    put(m,0x20090008,32)
    m.reg_write(UC_RISCV_REG_A0,p)
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    log.clear()
    m.emu_start(address(0x14118),0x9800,count=100000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800
    assert m.mem_read(p+0xad0,226)==m.mem_read(0x48038ad0,226)
    assert get(m,p+0xbb4)==marker
    assert all(p<=row[0] and row[0]+row[1]<=p+0xbb4 for row in log
               if isinstance(row[0],int) and 0x100000<=row[0]<0x130000)
    pair=fixture(True,True),fixture(False,True)
    for level,trim in product((-31000,-15360,-1024,-500,-1,0,128,1000),(0,-1280)):
        check(0x13ebc,(level,-30720,0,p),{gp+0x1601a:trim&65535})
    base=gp+0x1665c
    for preset in range(11):
        for m,log in pair:
            m.mem_write(base,bytes(m.mem_read(0x48038010,0xac0)))
        check(0x11a20,(preset,),{gp+0x15f86:0x8800,base+0x988:512,gp-0x738:1})
    print('PASS:',count,'panel, resampler, gain, settings and audio report traces')
if __name__=='__main__': test()
