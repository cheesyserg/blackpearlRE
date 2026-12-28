"""Compare application, USB and DAC machine code using modeled peripherals."""
from emulate import *
from unicorn import UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from itertools import product

def address(i):
    return flash+i if i<ram_offset else i-ram_offset

# Andes operations observed in the original routines. GP offsets from
# the disassembly, keyed by instruction address or immediate encoding.
gp_addr={0x468b:0x15468,0x430b:0x15430,0x420b:0x15420,0x3f0b:0x153f0,
         0xa89f:-0x578,0x64cd:0x1664c,0x741b:0x15f40,0x765b:0x15f64,
         0x749b:0x15f48,0x88df:-0x774,0x891f:-0x770,0x715b:0x15f14,
         0x691b:0x15e90,0x6e9b:0x15ee8,0x6bdb:0x15ebc,0x665b:0x15e64,
         0x639b:0x15e38,0x60db:0x15e0c,0x3c4b:0x153c4,0x2287:0x1b228,
         0xe403:-0x69c0,0x8fdf:-0x704,0x2fc7:0x1b2fc}
gp_word={0x428b:0x15428,0xa8bf:-0x578,0x877f:-0x78c,0x3c4b:0x153c4,
         0x2287:0x1b228,0x913f:-0x6f0}
gp_byte={0x2836:0x1541c,0x2850:0x15f52,0x2974:0x1541c,0x298e:0x15f52,
         0x16f04:0x1b241,0x16f10:0x1b240,0x16f76:0x1b241,0x16f88:0x1b241,0x16f98:0x1b240}
stores={0xfafc+4*i:-0x740-4*i for i in range(9)}
stores.update({0x16e28:0x153e4,0xfb98:-0x78c,0xfcc2:0x15f4c,0x16f60:-0x6f4,0x16f7e:-0x6f0,
               0x16f8e:-0x6f0,0x16fcc:0x1b228,0x16fe0:0x1b228})
branch={0xfca4:0xfcfc,0xfcb0:0xfd08,0xfd44:0xfcb4,0x16ca:0x16d2,0x1716:0x1850,
        0x171a:0x18e8,0x171e:0x19ac,0x17b6:0x19ac,0x1850:0x19ac,0x2a10:0x2a28,
        0x2a14:0x2a30,0x16ee4:0x16f4c,0x16f00:0x16f18,0x16f28:0x16fc4,
        0x16f2c:0x16fd4,0x16f3c:0x17004,0x16f84:0x16f10,0x16f94:0x16fa8,
        0x16fd0:0x16fe4,0x1705c:0x1707c,0x17068:0x17088,0x1707c:0x17088,
        0x170cc:0x170ec,0x170d8:0x170f8,0x170ec:0x170f8,0x1758c:0x175a0,
        0x7fb4:0x7fbc,0x7ff4:0x7ffc,0x8074:0x807c,0x8038:0x805c,
        0x146e0:0x14708,0x14738:0x14768,0x147d4:0x147f8,0x14820:0x14844}

branch.update({0x16dc0:0x16de0,0x16dc4:0x16dfc,0x16e00:0x16e24,0x16e04:0x16e38,0x16e08:0x16e2c,0x16dc0:0x16de0,0x16dc4:0x16dfc,0x16de4:0x16df4})

branch.update({0x16dc0:0x16de0,0x16dc4:0x16dfc,0x16e00:0x16e24,0x16e04:0x16e38,0x16e08:0x16e2c,
    0x12550:0x125ec,0x12554:0x12624,0x12558:0x12578,0x12560:0x125fc,
    0x1257a:0x125a4,0x1257e:0x125f4,0x12588:0x125f4,0x12594:0x125e4,
    0x12598:0x125f4,0x125ac:0x125f4,0x125b6:0x125d4,0x125ba:0x125f4,
    0x125c2:0x125dc,0x125c6:0x125f4,0x125f0:0x12604,0x125f8:0x12564,
    0x1260a:0x1261c,0x1260e:0x125f4,0x1262a:0x125f4,
    0x12d30:0x12db8,0x12d34:0x12d3c,0x12d3c:0x12d4c,0x12d44:0x12de0,
    0x12d80:0x12d8c,0x12d9a:0x12da8,0x12dbe:0x12dd4,0x12dd8:0x12de0,
    0x1317c:0x13184,0x1319c:0x131a4})
def model(m,b,log):
    def step(m,pc,size,i):
        op=int.from_bytes(b[i:i+4],'little')
        key=op>>16
        src=m.reg_read(UC_RISCV_REG_ZERO+((op>>15)&31))
        arg=(op>>20)&31
        val=m.reg_read(UC_RISCV_REG_ZERO+arg)
        kind=(op>>12)&7
        if op==0x46eb4e2b: stores[i]=0x1547c
        if i in stores:
            p=gp+stores[i]
            n=1 if i==0xfcc2 else 4
            log.append((p,n,val))
            m.mem_write(p,val.to_bytes(n,'little'))
            return
        if i in (0x16dc0,0x16dc4): arg=32 if i==0x16dc0 else 64
        if i in branch:
            take=(src==arg if kind==5 else src!=arg if kind==6
                  else bool(src&(1<<arg))==bool(op&0x40000000))
            if take: m.reg_write(UC_RISCV_REG_PC,address(branch[i]))
            return
        if i in (0x12544,0x12d24): result=(src&127)-(src&128)
        elif i in gp_byte: result=m.mem_read(gp+gp_byte[i],1)[0]
        elif i in (0xf97e,0xf9de): result=src&65535
        elif key in (0xca7,0xce6,0xce7): result=src+4*val
        elif kind==1: result=gp+gp_addr[key]
        elif key in gp_word: result=get(m,gp+gp_word[key])
        else:
            # Status polling loops see an immediately completed transaction.
            assert kind==7 and src&(1<<arg),hex(i)
            return
        m.reg_write(UC_RISCV_REG_ZERO+((op>>7)&31),result)
    for i,end in ((0x1640,0x19c0),(0x26bc,0x2a38),(0x7f90,0x8088),
                  (0xf948,0xfd70),(0x1253c,0x12638),(0x12d1c,0x12de8),(0x13178,0x131b8),(0x146b4,0x14848),(0x16db4,0x16e38),(0x16e7c,0x170fc),(0x1756c,0x175b8)):
        while i<end:
            if b[i]&127 in (11,43,91,127):
                p=address(i)
                put(m,p,0x13)
                m.hook_add(UC_HOOK_CODE,step,i,begin=p,end=p)
            i+=4 if b[i]&3==3 else 2

calls={0xfe18:0,0xfdb0:1,0x2d94:1,0x2dfc:1,0x2e0c:1,0x2d1c:12,0x14118:1,
       0x144d4:1,0x43e0:0,0xff34:1,0x1084c:0,0x8698:2,0x10848:2,0x10a38:2,
       0x121a0:1,0x150c8:1,0x34b8:5,0xffbc:1,0x7398:3,0x14c84:1,0x148a0:1,
       0x2e38:1,0x1491c:2,0x17b68:1,0x11a20:1,0x9500:1,0x145f4:2,0x7f64:2,
       0x19c0:2,0x21fc:2,0x222c:1,0x2408:1,0x1f74:2,0x2628:2,0x23d0:1,
       0x1e98:3,0x24b8:2,0x15e8c:2,0x8d28:1,0x16718:2}
usb=0x200d0000
def setup(stock):
    b=(target.parent/'stock.bin' if stock else target/'black-pearl-hybrid.bin').read_bytes()
    m=player(b,False)
    log=[]
    if stock: model(m,b,log)
    def call(m,pc,size,i):
        args=[m.reg_read(UC_RISCV_REG_A0+j) if j<8 else
              get(m,m.reg_read(UC_RISCV_REG_SP)+(j-8)*4) for j in range(calls[i])]
        if i in (0x19c0,0x1f74): args[1]=bytes(m.mem_read(args[1],24)).hex()
        if not stock and i==0x17b68:
            # The default serial and name must already be ready before attach.
            for off,text in [(0x1002ac,"330243E8250828S"),(0x1002f0,"Black Pearl Standard")]:
                assert bytes(m.mem_read(off+2,len(text)*2))==text.encode('utf-16-le')
        log.append((i,*args))
        if i==0x148a0: m.reg_write(UC_RISCV_REG_A0,get(m,0x120000))
    for i in calls:
        pc=address(i)
        put(m,pc,0x8067)
        m.hook_add(UC_HOOK_CODE,call,i,begin=pc,end=pc)
    # New preset load is tested against simulated ROM in tests/check_reports.py.
    if not stock:
        m.mem_map(0x21010000,4096)
        put(m,0x4800b23a,0x8067)
        put(m,0x480054e4,0x8067)
    put(m,0x80080,address(0x9500))
    def trace(m,access,p,n,val,ctx):
        # Mode-specific strings are verified by the EP0 checks in rate_test.py.
        if not stock and (0x1002ac<=p<0x100334): return
        if not 0x130000<=p<0x140000: log.append((p,n,val))
    def ready(m,access,p,n,val,ctx): put(m,p,3)
    def read(m,access,p,n,val,ctx): log.append(('read',p,n))
    m.hook_add(UC_HOOK_MEM_WRITE,trace)
    m.hook_add(UC_HOOK_MEM_READ,read,begin=usb+32,end=usb+63)
    for p in (0x2007000c,0x2008000c):
        m.hook_add(UC_HOOK_MEM_READ,ready,begin=p,end=p)
    return m,log

def test():
    pair=setup(True),setup(False)
    count=0
    def check(i,args=(),values=None):
        nonlocal count
        for m,log in pair:
            for p,v in (values or {}).items(): put(m,p,v)
            for j,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+j,v)
            m.reg_write(UC_RISCV_REG_RA,0x9800)
            log.clear()
            m.emu_start(address(i),0x9800,count=30000)
            assert m.reg_read(UC_RISCV_REG_PC)==0x9800
        a,b=[item[1] for item in pair]
        if i==0x12d1c and values.get(0x120100)==0x01000121 and values[0x120104]==0xa00:
            # A zero-length mute setup used to arm a left-volume transfer.
            # v15 accepts a one-byte mute and leaves malformed setups idle.
            assert a[0]==(gp+0x1547c,4,3) and not get(pair[1][0],gp+0x1547c)
            a=a[1:]
        if i==0xfa3c and not values[gp+0x15428]:
            # GPIO15 is briefly configured then restored after ADC setup.
            k=next(j for j,x in enumerate(b) if x[0]==0x2011003c)
            assert b[k][2]==0xe0 and b[k+1]==(0x14c84,3)
            assert b[k+5][0]==0x2011003c
            assert all(0x128000<=x[0]<0x132000 for x in b[k+2:k+5])
            b=b[:k]+b[k+6:]
        if a!=b:
            j=next((j for j,t in enumerate(zip(a,b)) if t[0]!=t[1]),min(len(a),len(b)))
            raise AssertionError((hex(i),args,values,j,a[j:j+3],b[j:j+3]))
        count+=1
    for bits,sample,profile in product((0,1<<20,1<<21),(5,6,899,900),(0,1)):
        check(0xfa3c,(),{gp+0x15428:0,gp+0x153c4:3,0x120000:sample,
                         gp+0x15f49:profile,0x20110110:bits|32768,gp-0x578:profile})
    check(0xfa3c,(),{gp+0x15428:1})
    for port in (0,1,2):
        for i,args in [(0x7f90,(1,)),(0x7fdc,(24000000,100000)),(0x8014,(134,)),
                       (0x146b4,(49,)),(0x1470c,(51,0)),(0x147b0,(1,)),(0x147fc,())]:
            check(i,(port,*args))
    for dev in (49,51):
        check(0xf948,(dev,0x180009,0xe1))
        check(0xf9a8,(dev,0x90003,0x120100),{0x20070014:0x1ac})
    for mode,source,profile in product((0,1,2),(0,1),(1,2,3,4)):
        check(0x1640,(0,0x120000),{0x120000:mode,0x120004:source,0x120008:profile})
    for mode in range(3):
        for hz in (44100,48000,88200,96000,176400,192000,352800,384000,705600,768000):
            check(0x2a04,(hz,mode,11,22),{gp+0x1541c:mode,gp+0x15f52:hz==44100})
    for ep,n,align in product((0,3,7),(0,1,2,3,4,5,7,8,63,64,65,256),range(4)):
        for i in (0x17010,0x1708c):
            check(i,(ep,n,0x120100+align),{usb+32+4*ep:0x87654321})
    ctx=gp+0x1b228
    for n in (0,1,63,64,65,128):
        check(0x16e7c,(ctx,),{ctx:2,ctx+12:n,ctx+16:0x120100})
    for busy in (0,1):
        check(0x1756c,(gp-0x710,),{usb+16:busy<<16,usb+12:5<<16})
    check(0x16ee4,(1,))
    for status,profile,request in product((0,1,4,5,16,17,21),range(3),(0,0x20,0x60,0x40,0xf40,0x7740)):
        check(0x16ee4,(0,),{usb+16:status<<16,usb+32:request,ctx:0,ctx+24:0xff00,
                            gp-0x78c:profile})
    for state,pending,test_mode in product((0,1,2),(0,7,255),(0,1,8)):
        check(0x16ee4,(0,),{usb+16:0,ctx:0,ctx+24:pending<<8|test_mode,gp-0x6f0:state})
    for entry,req,index,value,ready in product((0x1253c,0x12d1c),(1,4,9,10,99),
            (1,7,0x100,0xa00,0xe00,0x1b00,0x2300,0x2400),(0x100,0x201,0x202),(0,1)):
        recipient=2 if index<256 else 1
        check(entry,(ctx,0x120100),{usb+16:ready<<16,0x120100:0x20|recipient|req<<8|value<<16,
                                    0x120104:index,gp+0x1547c:0})
    # Both profiles now tail-call C. The original keeps its stack frame.
    for entry,continuation,reg in ((0x1253c,0x12638,UC_RISCV_REG_A4),
                                   (0x12d1c,0x12dcc,UC_RISCV_REG_A5)):
        for request_type in (0xa0,0xa1,0xa2):
            for m,_ in pair:
                put(m,0x120100,request_type)
                m.reg_write(UC_RISCV_REG_A0,ctx)
                m.reg_write(UC_RISCV_REG_A1,0x120100)
                m.reg_write(UC_RISCV_REG_RA,0x9800)
                run(m,address(entry),address(continuation))
                if m is pair[0][0]:
                    assert m.reg_read(reg)==request_type
                    assert m.reg_read(UC_RISCV_REG_SP)==0x13fff0
                    assert get(m,0x13fffc)==0x9800
                else:
                    assert m.reg_read(UC_RISCV_REG_SP)==0x140000
                    assert m.reg_read(UC_RISCV_REG_RA)==0x9800
                assert m.reg_read(UC_RISCV_REG_A0)==ctx
                assert m.reg_read(UC_RISCV_REG_A1)==0x120100
                m.reg_write(UC_RISCV_REG_SP,0x140000)
            count+=1
    print('PASS:'   ,count,'startup, I2C, DAC and USB traces')
if __name__=='__main__': test()
