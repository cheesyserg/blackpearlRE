"""Differential RV32 tests with peripheral and callback boundaries modeled."""
from emulate import *
from unicorn import UC_HOOK_MEM_WRITE

# GP-relative operations indexed by upper halfword and operation kind.
addresses = {0x765b:0x15f64,0x468b:0x15468,0x899f:-0x768,0xab5f:-0x54c,
             0x3f0b:0x153f0,0x4b55:0x12cb4,0x430b:0x15430,0x420b:0x15420,
             0x3e4b:0x153e4,0x2d47:0x1b2d4,0x2c47:0x1b2c4,0x2f07:0x1b2f0,
             0x8f1f:-0x710}
words = {0x8eff:-0x714,0x8ebf:-0x718,0x913f:-0x6f0,0x877f:-0x78c,
         0x91bf:-0x6e8,0x3e8b:0x153e8,0x47cb:0x1547c}
stores = {0x10d44:-0x718,0x17cf0:0x15424,0x17d28:0x15428,0x17e70:-0x6e8}
for off in (0x153fc,0x15400,0x15404,0x15408,0x1540c,0x15420,0x15428):
    words[((off&4095)<<4)|11]=off
for i,off in enumerate((0x153fc,0x15400,0x15404,0x1540c,0x15408)):
    for j in (0,8): stores[0x17df6+i*16+j]=off
branches = {
    0x10d00:0x10d94,0x10d0c:0x10dc0,0x10d16:0x10d24,0x10d2a:0x10d48,
    0x10d4e:0x10d60,0x10d68:0x10e34,0x10d74:0x10e60,0x10d7e:0x10d8c,
    0x17c6c:0x17d0c,0x17c70:0x17d70,0x17c74:0x17dd4,0x17c78:0x17de4,
    0x17c7c:0x17cbc,0x17cbc:0x17cdc,0x17cdc:0x17cf4,0x17cf4:0x17e5c,
    0x17cfc:0x17e44,0x17d00:0x17e80,0x17d04:0x17e68,0x17d24:0x17d50,
    0x17d38:0x17d60,0x17d88:0x17db8,0x17e5c:0x17e74,0x17e64:0x17e9c}
for i in range(5):
    for j in range(2): branches[0x17c84+i*12+j*4]=0x17df4+i*16+j*8

addresses.update({0x929f:-0x6d8,0x2e47:0x1b2e4,0xa89f:-0x578,0x3c4b:0x153c4,
                  0x87df:-0x784,0x885f:-0x77c,0x881f:-0x780,0xe843:-0x697c,0x64cd:0x1664c})
words.update({0x3e4b:0x153e4,0x765b:0x15f64})
branches.update({0x10af0:0x10bec,0x10bcc:0x10bf8,0x10bd0:0x10c14})

def vendor(m,data,log):
    def step(m,pc,size,op):
        pos=pc+ram_offset
        kind=(op>>12)&7
        src=m.reg_read(UC_RISCV_REG_ZERO+((op>>15)&31))
        arg=(op>>20)&31
        key=op>>16
        if pos in branches:
            taken=src==arg if kind==5 else bool(src&(1<<arg))==bool(op&(1<<30))
            if taken: m.reg_write(UC_RISCV_REG_PC,branches[pos]-ram_offset)
            return
        if pos in stores:
            log.append((gp+stores[pos],4,m.reg_read(UC_RISCV_REG_ZERO+arg)))
            put(m,gp+stores[pos],m.reg_read(UC_RISCV_REG_ZERO+arg))
            return
        if pos in (0x10c0c,0x10c20):
            m.mem_write(gp-0x72c,bytes(1))
            log.append((gp-0x72c,1,0))
            return
        if pos==0x10ba4: value=src+2*m.reg_read(UC_RISCV_REG_A5)
        elif pos==0x17246: value=src&0xffffff
        elif kind==1: value=gp+addresses[key]
        elif op&127==11:
            value=m.mem_read(gp+{0x75fb:0x15f5e,0x8d5f:-0x72c,0x74db:0x15f4c,0x74fb:0x15f4f,0x468b:0x15468,0x889f:-0x778}[key],1)[0]
        else: value=get(m,gp+words[key])
        m.reg_write(UC_RISCV_REG_ZERO+((op>>7)&31),value)
    for i,end in [(0xfd70,0xfdae),(0x10ad0,0x10c28),(0x10cf4,0x10e98),(0x17246,0x1724a),(0x17c34,0x17ea6)]:
        while i<end:
            if data[i]&127 in (11,43,91,127):
                pc=i-ram_offset
                m.hook_add(UC_HOOK_CODE,step,get(m,pc),begin=pc,end=pc)
                put(m,pc,0x13)
            i+=4 if data[i]&3==3 else 2

# File offsets and number of meaningful argument registers.
calls={0x17ea8:2,0x109f0:1,0x10a14:1,0x101b0:4,0x106d0:3,0x10504:4,
       0x10654:2,0x109cc:1,0x109a8:1,0x103f4:3,0x108bc:1,0x14a98:2,0x10944:5,
       0x10978:1,0x13f14:1,0x11a20:1,0x14590:0,0x14cbc:1,0x10010:4,0x2e54:3,0x17900:7,0x178bc:1,0x15638:2,
       0x1554c:6,0x8ad4:0,0x16ee4:1,0x501c:4,0x6264:4,
       0x16110:2,0x165b0:2,0x128b0:5,0x131b8:5,0x1756c:1,0x9500:1}

def setup(stock,led_path=False):
    data=(target.parent/'stock.bin' if stock else target/'black-pearl-hybrid.bin').read_bytes()
    m=player(data,False)
    m.mem_map(0x21000000,4096)
    log=[]
    m.mem_map(0x20140000,0x20000)
    if stock:
        vendor(m,data,log)
        def port_branch(m,pc,size,ctx):
            if pc==flash+0x99a4 and m.reg_read(UC_RISCV_REG_A2)==1:
                m.reg_write(UC_RISCV_REG_PC,flash+0x99ac)
            if pc==flash+0x9a0c and m.reg_read(UC_RISCV_REG_A0)!=1:
                m.reg_write(UC_RISCV_REG_PC,flash+0x9a08)
        for pc in (flash+0x99a4,flash+0x9a0c):
            put(m,pc,0x13)
            m.hook_add(UC_HOOK_CODE,port_branch,begin=pc,end=pc)
    def callback(m,pc,size,n):
        log.append((pc,tuple(m.reg_read(UC_RISCV_REG_A0+i) for i in range(n))))
    for file,n in calls.items():
        if led_path and file in (0x17ea8,0x10010,0x2e54): continue
        pc=file-ram_offset if file>=ram_offset else flash+file
        put(m,pc,0x8067)  # ret
        m.hook_add(UC_HOOK_CODE,callback,n,begin=pc,end=pc)
    put(m,0x80080,flash+0x9500)
    def write(m,access,p,size,v,ctx):
        if 0x130000<=p<0x140000: return
        log.append((p,size,v))
        if p==0x20021008: pending[0]&=~v
    pending=[0]
    def status(m,access,p,size,v,ctx):
        put(m,p,pending[0])
    from unicorn import UC_HOOK_MEM_READ
    m.hook_add(UC_HOOK_MEM_WRITE,write)
    m.hook_add(UC_HOOK_MEM_READ,status,begin=0x20021008,end=0x20021008)
    return m,log,pending

def status_led_test():
    # Exercise real C report processing and LED output in the same tick.
    m,log,_=setup(False,led_path=True)
    put(m,0x1222c-ram_offset,0x8067)  # skip deferred settings timer
    ctx=gp-0x6d8
    report=0x120000
    pads=(0x20110084,0x2011000c,0x20110014)
    put(m,gp-0x6f0,2)
    put(m,gp+0x153e4,0)
    put(m,gp-0x72c,0)
    put(m,ctx+4,report)
    for state,mode,lit in ((0,0,2),(1,0,0),(1,1,1),(1,2,1)):
        for enabled,effect in ((1,0),(0,7),(0,0),(1,0)):
            put(m,stream,state)
            put(m,stream+44,mode)
            put(m,gp-0x768,effect)
            put(m,ctx,2)
            m.mem_write(report,bytes([0x4b,1,24,1,enabled])+bytes(59))
            m.reg_write(UC_RISCV_REG_RA,0x9600)
            run(m,0x428,0x9600)
            assert get(m,ctx)==1
            expected=[0x210]*3
            if enabled: expected[lit]=0x10
            assert [get(m,p) for p in pads]==expected,(state,mode,enabled,log[-5:])
    print('PASS: 16 HID status LED transitions through the application tick')

def test():
    status_led_test()
    pair=setup(True),setup(False)
    count=0
    def compare(pc,inputs,args=(),mask=0,stop=0x9600):
        nonlocal count
        for m,log,pending in pair:
            for p,v in inputs.items(): put(m,p,v)
            pending[0]=mask
            log.clear()
            for j,v in enumerate(args): m.reg_write(UC_RISCV_REG_A0+j,v)
            m.reg_write(UC_RISCV_REG_RA,0x9600)
            run(m,pc,stop)
            assert pending[0]==0
        expected=list(pair[0][1])
        if pc==0x428 and not inputs[gp+0x15f4f]:
            # Stock drives all channels low here. Require high on this board.
            j=expected.index((flash+0x2e54,(0,0,1)))
            expected[j]=(flash+0x2e54,(0,0,0))
        assert expected==pair[1][1],(count,inputs,expected,pair[1][1])
        count+=1
    for port in (0,1,2):
        compare(flash+0x99ec,{0x20003000:0xffffffff,0x20002000:0xffffffff},(port,))
    for port in (0,1):
        for enable in (0,1,2):
            compare(flash+0x9990,{0x20140008+(port<<16):0xff},(port,5,enable))
    for ep in range(18):
        compare(0x1726c-ram_offset,{0x200d000c:0xffffffff},(ep,))
    for ch in range(8):
        for on in (0,1):
            compare(flash+0x6890,{},(ch,on))
            compare(flash+0x68c0,{0x2000801c:0x55},(ch,1,on))
    for enabled in (0,1):
        for state in (0,1,2,3):
            for event in range(5):
                d={gp+0x15f4f:enabled,stream:3,gp-0x6f0:state,gp-0x72c:event,
                   gp+0x153e4:0,gp+0x15f5e:event}
                compare(0x428,d)
    compare(0x1188,{gp-0x6f0:2,gp+0x153e4:1},stop=0xff9c-ram_offset)
    for mask in range(256):
        for tick in (0,1):
            compare(0x13ac,{gp-0x714:tick,gp-0x718:0},mask=mask)
    for state in range(4):
        for profile in range(3):
            for bus in range(8):
                for tx in (0,1,2,8,10,64,75):
                    d={0x200d0000:tx<<16,0x200d0004:160,0x200d0008:bus<<16,
                       gp-0x6f0:state,gp-0x78c:profile,gp+0x15428:state,
                       gp+0x15420:1,gp+0x1547c:bus&1,gp+0x153e8:bus&2}
                    for j in range(5): d[gp+0x153fc+4*j]=(1,5,2)[(bus+j)%3]
                    compare(0x82ec,d)
    print('PASS:',count,'stock vs hybrid callback and write traces')

if __name__=='__main__': test()
