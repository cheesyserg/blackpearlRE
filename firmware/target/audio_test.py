"""Stock vs compiled RV32 audio paths. Run with Unicorn 2.1.4."""
from device_test import address, target, player, gp, usb, put, get, fmt, stream, product
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.riscv_const import *

# GP-relative immediates used by the original (offsets from 0x106c18).
offsets={0x29e7:0x1b29e,0x2b67:0x1b2b6,0x2847:0x1b284,0x038d:0x16038,0x29cd:0x1629c,0x290d:0x16290,0x02cd:0x1602c,
         0x656d:0x16656,0x018d:0x16018,0x929f:-0x6d8,0x8f1f:-0x710,
         0x877f:-0x78c,0x8eff:-0x714,0x468b:0x15468,0x480b:0x15480,
         0x494b:0x15494,0x3c4b:0x153c4,0x74bb:0x15f4a}
for n in range(0x15f00,0x16000,2):
    offsets[((n&2047)<<4)|27]=n
stores={0x51d0:0x15434,0x648c:0x15434,0x6388:-0x710,0x1795e:0x15468,
        0x17978:0x15468,0x17998:-0x714,0x12fc2:0x16290,0x13016:0x16290}

def extend(x,bits):
    return (x^(1<<(bits-1)))-(1<<(bits-1))

def andes(m,b,log,stock):
    def step(m,pc,size,i):
        op=int.from_bytes(b[i:i+4],'little')
        kind=(op>>12)&7
        rd=UC_RISCV_REG_ZERO+((op>>7)&31)
        src=m.reg_read(UC_RISCV_REG_ZERO+((op>>15)&31))
        arg=(op>>20)&31
        val=m.reg_read(UC_RISCV_REG_ZERO+arg)
        if op&127==91 and kind>=5:
            imm=arg|((op>>2)&32)|((op>>24)&64)
            if kind==7:
                taken=bool(src&(1<<arg))==bool(op&0x40000000)
                delta=extend(((op>>20)&0x3e0)|((op>>7)&30)|((op>>21)&1024),11)
            else:
                taken=(src==imm)==(kind==5)
                delta=extend(((op>>20)&0x3e0)|((op>>7)&30)|((op>>21)&1024),11)
            if taken: m.reg_write(UC_RISCV_REG_PC,pc+delta)
            return
        if i in stores:
            n=1 if i in (0x12fc2,0x13016) else 4
            p=gp+stores[i]
            log.append((p,n,val))
            m.mem_write(p,val.to_bytes(n,'little'))
            return
        if i==0x1264a: x=(src&255)*4
        elif op&127==127: x=m.reg_read(rd)-src*val
        elif op&127==91:
            if kind==0: x=src+4*val
            elif kind==3: x=extend(src&65535 if arg==0 else src&255,16 if arg==0 and (op>>26)==15 else 8)
            elif i in (0x1c38,0x1c58,0x15f34,0x15f70): x=(src>>8)&255
            else: x=src&65535
        else:
            p=gp+offsets[op>>16]
            if op&127==11: x=p if kind==1 else m.mem_read(p,1)[0]
            elif kind==2: x=get(m,p)
            else: x=int.from_bytes(m.mem_read(p,2),'little',signed=kind==1)
        m.reg_write(rd,x&0xffffffff)
    for i,end in ((0x19c0,0x1f74),(0x2ab8,0x2cbc),(0x15e8c,0x15fd8),(0x501c,0x5468),(0x6264,0x6640),
                  (0x7f10,0x7f40),(0x1253c,0x128b0),(0x12d1c,0x131b8),
                  (0x175b8,0x17610),(0x176f4,0x17b24)):
        while i<end:
            if stock and b[i]&127 in (11,43,91,127):
                pc=address(i)
                put(m,pc,0x13)
                m.hook_add(UC_HOOK_CODE,step,i,begin=pc,end=pc)
            i+=4 if b[i]&3==3 else 2

def setup(stock):
    image=(target.parent/'stock.bin' if stock else target/'black-pearl-hybrid.bin').read_bytes()
    m=player(image,False)
    log=[]
    andes(m,image,log,stock)
    # Both images use the same virtual DAC, FIFO and stream consumers.
    def call(m,pc,size,result):
        i,count=result
        args=[m.reg_read(UC_RISCV_REG_A0+j) for j in range(count)]
        if i==0xf9a8:
            m.mem_write(args.pop(),bytes([0xd5]))
        if i==0x17010:
            m.mem_write(args[2],bytes(m.mem_read(0x120400,args[1])))
        log.append((hex(i),*args))
        m.reg_write(UC_RISCV_REG_A0,0)
    for i,count in [(0xf948,3),(0xf9a8,3),(0x17010,3),(0x1377c,4),(0x1756c,1),
                    (0x14c84,1),(0x1708c,3),(0x8e5c,1),(0x172fc,1),(0x17340,1),(0x8d48,1),(0x15da4,2),(0x159cc,3),(0x15a64,3)]:
        pc=address(i)
        put(m,pc,0x8067)
        m.hook_add(UC_HOOK_CODE,call,(i,count),begin=pc,end=pc)
    def trace(m,access,p,n,val,ctx):
        if not 0x130000<=p<0x140000: log.append((p,n,val))
    m.hook_add(UC_HOOK_MEM_WRITE,trace)
    return m,log

def test():
    pair=setup(True),setup(False)
    count=0
    def check(i,args,fields):
        nonlocal count
        for m,log in pair:
            for p,v in fields.items(): put(m,p,v)
            for j,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+j,v)
            m.reg_write(UC_RISCV_REG_RA,0x9800)
            log.clear()
            try: m.emu_start(address(i),0x9800,count=2000000)
            except Exception:
                print('fault',hex(i),args,fields,hex(m.reg_read(UC_RISCV_REG_PC)))
                raise
            assert m.reg_read(UC_RISCV_REG_PC)==0x9800,(hex(i),hex(m.reg_read(UC_RISCV_REG_PC)))
            assert m.reg_read(UC_RISCV_REG_SP)==0x140000
        a,b=[item[1] for item in pair]
        if i==0x12d1c and fields.get(args[1])==0x10002a1 and fields[args[1]+4]==(98<<16|257):
            # The default v6 clock range now contains six 12-byte entries.
            assert a[0]==(args[0]+12,4,98)
            a[0]=(args[0]+12,4,74)
        if a!=b:
            j=next((j for j,t in enumerate(zip(a,b)) if t[0]!=t[1]),min(len(a),len(b)))
            raise AssertionError((count,hex(i),args,fields,j,a[j:j+3],b[j:j+3]))
        count+=1
    p=0x120000
    for chip in range(2):
        for i in (0x21ac,0x21d4,0x21fc,0x222c,0x23d0,0x2408,0x2468,0x2490,0x24b8,0x2628):
            check(i,(chip,69),{})
        for f in range(6): check(0x2b70,(chip,f),{})
        for i,v,side in product((0x2ab8,0x2af8),(0,119,120,255),range(2)):
            check(i,(chip,v,side),{})
        for mode,code in product(range(2),range(4)): check(0x1e98,(chip,mode,code),{})
        for rate,filter_id in product(range(11),range(5)):
            check(0x19c0,(chip,p),{p:0,p+4:1,p+8:1,p+12:2,p+16:rate,p+20:0,gp+0x15f4a:filter_id})
    for i in (0x1253c,0x12d1c):
        for req,index,value,n in ([(0x81,7,256,3),(0x81,129,256,3)] if i==0x1253c else
                                 [(1,257,256,4),(1,257,512,1),(1,0x1b01,256,4),(1,0x1b01,512,1),
                                  (2,257,256,98),(2,0x1b01,256,26)]):
            check(i,(p,p+32),{p+32:(0xa2 if index<256 else 0xa1)|req<<8|value<<16,
                              p+36:index|n<<16,usb+16:65536,fmt:48000,fmt+8:44100})
        for unit,channel in product((10,14),(1,2)):
            for req in ((0x81,0x82,0x83,0x84) if i==0x1253c else (1,2)):
                n=8 if req==2 else 2
                check(i,(p,p+32),{p+32:0xa1|req<<8|(512+channel)<<16,p+36:1|unit<<8|n<<16,
                      usb+16:65536,fmt+48:0x23451234,fmt+52:0x56784567})
    for entry,selector,n,ready in product((0x501c,0x6264),(0,6,8,9,10,11),(0,3,4,9,64),(0,1)):
        check(entry,(stream,fmt,p,p+32),{stream+20:selector,p+4:1,p+8:p+512,usb+24:n,
              usb+16:ready<<16,0x120400:0x78563412,gp-0x6d4:p+128})
    for i in (0x501c,0x6264):
        for selector in ([1,2,3,4,5,7,8,9,10] if i==0x501c else [1,2,3,4,5,7,10]):
            for ready in (0,1):
                check(i,(stream,fmt,p,p+32),{stream+20:selector,p+4:0,usb+24:4 if selector<=2 else 2,
                      usb+16:ready<<16,usb+12:4<<16,0x120400:48000 if selector<=2 else 0xf800,
                      fmt:44100,fmt+8:44100,fmt+34:0xc400,gp-0x6d4:p+100,gp+0x16656:0,
                      gp+0x16018:0,fmt+194:0,p+68:0,p+72:0})
    for ep,n,init in product((3,6,1),(4,0xffffffff),(0,1)):
        check(0x15e8c,(p,init),{p:p+100,p+4:n,p+8:ep,usb+12:0,usb+16:0x12345678,usb+4:0,
                                gp+0x1b29e:0x8040004,gp+0x1b2b6:0x8080008})
    for ep,direction,bits in product((1,7),range(2),(16,24,32)):
        if direction and bits==32: continue  # original leaves descriptor fields unset
        check(0x176f4,(p,),{p:ep|(direction<<8),p+4:2048,p+8:usb+32+4*ep,p+12:0x110000,p+16:bits})
    # No reference assertion for 32-bit IN. Stock never initializes all
    # fields on this branch. Check the new explicit word layout independently.
    m=pair[1][0]
    for ep in (1,7):
        for offset,val in enumerate((ep|256,2048,0x110000,usb+32+4*ep,32)):
            put(m,p+4*offset,val)
        m.reg_write(UC_RISCV_REG_A0,p)
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        m.emu_start(address(0x176f4),0x9800,count=5000)
        assert m.reg_read(UC_RISCV_REG_PC)==0x9800
        request=ep+15
        cfg=(3<<26)|(request<<20)|(1<<16)|(7<<12)|(3<<10)|(request<<4)|2
        assert [get(m,0x20020100+n*4) for n in range(6)]==[0x110000,3,usb+32+4*ep,3,2047,cfg]
    print('PASS: two explicit 32-bit IN DMA layout checks')
    for busy in (0,1): check(0x178bc,(1,),{usb+16:busy<<16,usb+12:4<<16})
    for bits,hz,tail,profile,pos in product((16,24,32),(48000,1411200),(0,12),(0,1),(0,4500)):
        check(0x17900,(7,stream,0,hz,bits,0x110000,0),{usb+12:3<<16,usb+24:tail,usb+20:0x31234,
              stream:1,stream+12:4800,stream+24:pos*(bits//8),stream+44:0,fmt+4:bits,
              gp-0x78c:profile,gp-0x714:1000,usb+60:0x12345678})
    print('PASS:',count,'audio register, request, payload and DMA traces')
if __name__=='__main__': test()
