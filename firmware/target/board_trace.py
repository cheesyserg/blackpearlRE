"""Compare board, capture and enumeration entry points against stock RV32."""
from audio_test import *
from unicorn import UC_HOOK_MEM_READ

# Selected GP-relative operations. The IN configuration limit operation
# is modeled as unsigned min. Compare resulting EP0 context after return.
gp_load={0x887f:-0x77c,0x883f:-0x780,0x8dbf:-0x728,0x8d9f:-0x728,0x8e7f:-0x71c,0x75db:0x15f5c,0x8d5f:-0x72c,
         0x8ddf:-0x724,0x8dff:-0x722,0x76db:0x15f6c,0x923f:-0x6e0,0x74bb:0x15f4a,0xe783:-0x6988,0x3f4b:0x153f4,0x3f8b:0x153f8,0x89bf:-0x766,0x89df:-0x764,0x899f:-0x768,0x833f:-0x7d0,0x837f:-0x7cc,0x83bf:-0x7c8,0x83ff:-0x7c4,
         0x122f:0x17122,0x136f:0x17136,0x14af:0x1714a,0x15ef:0x1715e,0x172f:0x17172,
         0x949f:-0x6b8,0x971f:-0x690,0x999f:-0x668,0x9c1f:-0x640,0x9e9f:-0x618,
         0x751b:0x15f50,0x8c3f:-0x740,0xaabf:-0x558,0x8a3f:-0x760,
         0x4acb:0x154ac,0x47db:0x15c7c,0x3b5b:0x15bb4,0x7ccb:0x157cc,0x574b:0x15574,
         0x704b:0x15704,0x63cb:0x1563c,0x2edb:0x15aec,0x95b:0x15894,0x225b:0x15a24,0x15db:0x1595c,
         0x2d47:0x1b2d4,0x2c47:0x1b2c4,0x2fc7:0x1b2fc,0x8bff:-0x744,
         0x3fcb:0x153fc,0x400b:0x15400,0x404b:0x15404,0x408b:0x15408,0x40cb:0x1540c,0xab5f:-0x54c,0x28e7:0x1b28e,0x4a0b:0x154a0,0x4a4b:0x154a4,0x8c9f:-0x738,
         0x494b:0x15494,0x3f0b:0x153f0,0x8eff:-0x714,0x91bf:-0x6e8,0x2be7:0x1b2be,
         0x480b:0x15480,0x74db:0x15f4c,0x929f:-0x6d8,0x2ae7:0x1b2ae,0x3087:0x1b308,0x2847:0x1b284,0x3487:0x1b348,0x3dcb:0x153dc,0x078d:0x16078,0x144d:0x16144,
    0x434d:0x16434,0x2dcd:0x162dc,0xd003:-0x6b00,0xcf03:-0x6b10,0xce03:-0x6b20,0x939f:-0x6c8,0x86df:-0x794,
    0x88ff:-0x774,0x893f:-0x770,0x741b:0x15f40,0x8abf:-0x758,0x8a7f:-0x75c,0x8b3f:-0x750,0x8aff:-0x754,0x200f:0x17200,
    0x913f:-0x6f0,0x889f:-0x778,0xfb0f:-0x850,0x2747:0x1b274,
    0x3c8b:0x153c8,0x2807:0x1b280,0x2607:0x1b260,0x2787:0x1b278,
    0x877f:-0x78c,0x2647:0x1b264,0x2587:0x1b258,0x3c4b:0x153c4,
    0x27c7:0x1b27c,0xf603:-0x68a0,0x2727:0x1b272,0xf1c3:-0x68e4,
    0xed83:-0x6928,0xe943:-0x696c,0x905f:-0x6fc,0x90ff:-0x6f4,
    0x3d4b:0x153d4,0x3d8b:0x153d8,0x769b:0x15f68,0x490b:0x15490,
    0x468b:0x15468,0xa9bf:-0x568,0x43cb:0x1543c,0x2f87:0x1b2f8,
    0x765b:0x15f64,0x6b45:0x126b4,0x771b:0x15f70,0x2447:0x1b244,
    0x2e47:0x1b2e4,0x8f9f:-0x708,0x2f07:0x1b2f0,0x8b7f:-0x74c,0x8bbf:-0x748}
gp_store={0x12106:-0x728,0x12298:-0x766,0x122b0:-0x71c,0x12324:-0x720,0x1233e:-0x71f,
          0x12346:-0x72c,0x1235e:-0x724,0x12372:-0x722,0x12428:-0x722,0x124f0:-0x724,0x12518:-0x722,0x12520:-0x6e4,0x44ba:-0x710,0x100ba:-0x767,0x100c2:-0x764,0x100ca:-0x766,0x100f2:-0x767,
          0x100fa:-0x764,0x10102:-0x766,0x1013c:-0x788,0x8ae0:-0x6f0,0x10780:-0x6e8,0x10784:-0x6ec,0x108a0:-0x73c,
          0x108f4:0x153fc,0x10904:0x15400,0x10914:0x15404,0x10924:0x1540c,0x10934:0x15408,0x4624:0x1b280,0x471e:0x1b27c,0x4aa0:0x1b278,
          0x61f4:0x1b280,0x6240:0x1b278,0x6254:0x1b27c,0x1677c:-0x778,0x1692a:-0x6dc,0x169c8:-0x6f0,0x169e4:-0x6f4,0x16a0a:-0x6f0,
          0x16ada:0x15494,0x16b80:0x15468,0x16be4:0x15438,0x16bfc:0x15438,0x16d02:0x15420}
for a in (0x16ac0,0x16aea,0x16b0e,0x16b4c): gp_store[a]=0x15f68
for a in (0x16ac8,0x16af0,0x16b14,0x16b54): gp_store[a]=0x1546c
for a in (0x16ace,0x16afc,0x16b1c,0x16b5a): gp_store[a]=0x15490
for a in (0x16b96,0x16bac,0x16c08): gp_store[a]=0x1543c
for a in (0x16bde,0x16bf6): gp_store[a]=0x15f70
for a in (0x16d5e,0x16d96): gp_store[a]=-0x708

for offset,sites in [(-0x714,[0x162b8,0x1649c,0x164bc]),(-0x6ec,[0x162ca]),
                     (0x15468,[0x1638a,0x16390]),(0x154a4,[0x161ec,0x163b2]),
                     (0x154a0,[0x163c2,0x163da]),(0x15480,[0x1651c])]:
    for site in sites: gp_store[site]=offset

gp_load.update({0x87df:-0x784,0x64cd:0x1664c,0x8d3f:-0x730,0x8cff:-0x734})
for offset,sites in [
    (0x154a8,[0x313c,0x3144,0x3150,0x31ec,0x346c,0x11a90]),
    (0x15404,[0x3176,0x31d2,0x3232,0x3248,0x32c6,0x32dc]),
    (0x153fc,[0x31ba,0x3266,0x327c]),(0x15400,[0x319a,0x329a,0x32b0]),
    (-0x730,[0x32e4,0x11ab2]),(-0x734,[0x33ac,0x11baa]),
    (-0x768,[0x3308,0x33d0,0x11af4,0x11bee]),(-0x764,[0x3310,0x33d8,0x11afc,0x11bf6]),
    (-0x766,[0x3314,0x33dc,0x11b18,0x11c10]),(-0x767,[0x331c,0x33e2,0x11b1e,0x11c16]),
    (-0x72c,[0x3398,0x3454,0x11b96,0x11c8e]),(-0x78c,[0x348c]),(0x15f49,[0x3494])]:
    for site in sites: gp_store[site]=offset

gp_load.update({0x71dd:0x16f1c,0x01ad:0x1601a,0x654d:0x16654,0x656d:0x16656,0x01cd:0x1601c,0x018d:0x16018,
    0xda03:-0x6a60,0xfb0b:-0x2850,0xfb07:-0x4850,0xfb03:-0x6850,0x2003:0x19200,0x65cd:0x1665c,
    0x11ef:0x1711e,0x8c7f:-0x73c,0x74fb:0x15f4e,0x41cb:0x1541c,0x753b:0x15f52,
    0x8e1f:-0x720,0x624d:0x16624})
gp_store.update({0x11826:0x1601a,0x11830:-0x738,0x11854:-0x738,0x11a20:-0x737,0x1801e:0x15f52,0x181d0:0x16658,0x1831a:0x15f4a,0x1837c:0x15418,
    0x18384:0x15410,0x183bc:0x15414,0x18408:0x1541c,0x18424:0x15f4f,0x18438:0x1541c,
    0x18450:0x15494,0x18454:0x15498,0x1845c:0x15f58,0x145ae:-0x71f,0x145b4:0x16624})

def vendor(m,b,log,stock,bands=False):
    def step(m,pc,size,i):
        op=int.from_bytes(b[i:i+4],'little')
        kind=(op>>12)&7
        src=m.reg_read(UC_RISCV_REG_ZERO+((op>>15)&31))
        arg=(op>>20)&31
        val=m.reg_read(UC_RISCV_REG_ZERO+arg)
        if i in gp_store:
            p=gp+gp_store[i]
            n=1 if op&127==11 else 2 if kind==0 else 4
            val &= (1<<(8*n))-1
            m.mem_write(p,val.to_bytes(n,'little'))
            log.append((p,n,val))
            return
        if op&127==91:
            if kind>=5:
                imm=arg|((op>>2)&32)|((op>>24)&64)
                taken=bool(src&(1<<arg))==bool(op&0x40000000) if kind==7 else (src==imm)==(kind==5)
                d=extend(((op>>20)&0x3e0)|((op>>7)&30)|((op>>21)&1024),11)
                if taken: m.reg_write(UC_RISCV_REG_PC,pc+d)
                return
            if kind==0: result=src+(val<<((op>>25)&3))
            else:
                top=op>>26
                if top>=arg:
                    result=(src&((1<<(top+1))-1))>>arg
                    if kind==3: result=extend(result,top+1-arg)
                else:
                    # Reverse indices inferred from adjacent field masks.
                    low=top or arg
                    result=(src<<low)&((1<<(arg+1))-1)
        elif op&127==127:
            if i in (0x7c6c,0x7c90,0x13ece): result=min(extend(src,32),extend(val,32))
            elif i in (0x13792,0x7c70,0x13ed2): result=max(extend(src,32),extend(val,32))
            elif i in (0x13812,0x13942): result=m.reg_read(UC_RISCV_REG_A2)-src*val
            elif i in (0x11838,0x11860,0x1821c,0x182b0,0x1848c,0x18496,0x18560,0x1856a,0x18660):
                result=m.reg_read(UC_RISCV_REG_ZERO+((op>>7)&31))+src*val
            elif i in (0x11abe,0x11bb6,0x13930):
                result=extend(src,32)*extend(val,32)
                m.reg_write(UC_RISCV_REG_T2 if i==0x13930 else UC_RISCV_REG_A3,(result>>32)&0xffffffff)
            elif i in (0x11ace,0x11bc6): result=m.reg_read(UC_RISCV_REG_A5)-src*val
            elif i==0x13d36: result=m.reg_read(UC_RISCV_REG_A6)+src*val
            elif i in (0x9370,0x946c,0x96b2,0x9710): result=m.reg_read(UC_RISCV_REG_ZERO+((op>>7)&31))-src*val
            elif i==0x16518: result=m.reg_read(UC_RISCV_REG_S2)-src*val
            elif i in (0x17124,0x17140,0x17158): result=(src<<16)|(val&65535)
            else: result=min(src,val)
        else:
            if op>>16 in (0x656d,0x654d) and kind==1:
                m.reg_write(UC_RISCV_REG_ZERO+((op>>7)&31),extend(get(m,gp+gp_load[op>>16])&65535,16)&0xffffffff)
                return
            p=gp+gp_load[op>>16]
            if kind==1: result=p
            elif op&127==11:
                result=m.mem_read(p+(kind==6),1)[0]
                if kind==0: result=extend(result,8)
            elif kind==5: result=get(m,p)&65535
            else: result=get(m,p)
        m.reg_write(UC_RISCV_REG_ZERO+((op>>7)&31),result&0xffffffff)
    for i,end in ((0x11814,0x11a84),(0x13ebc,0x13f14),(0x17ea8,0x17fb8),(0x17fb8,0x18880),(0x13f14,0x145dc),(0x1377c,0x139c4),
                  (0x15194,0x154f8),(0x765c,0x7f10),(0x8088,0x8840),(0xfec4,0xff34),(0x13bb8,0x13bf4),(0x3138,0x35e4),(0x11a84,0x11cc4),(0x13d08,0x13ebc),(0x150c8,0x1516c),(0x8fb4,0x9990),(0x99b8,0x99ec),(0x9a2c,0x9a68),(0x72bc,0x7420),(0x744c,0x765c),(0x145dc,0x145f4),(0x14610,0x146b4),(0x14918,0x14c84),(0x14cf4,0x14fcc),(0x11cc4,0x121a0),(0x12274,0x1253c),(0x139c4,0x13ba8),(0x4150,0x4554),(0x2e54,0x3138),(0xff34,0x101b0),(0x131b8,0x1377c),(0x128b0,0x12d1c),(0x8958,0x8a3c),(0x8890,0x88cc),(0x188fc,0x189b0),(0x101b0,0x10654),(0x10ec4,0x11090),(0x9990,0x99b8),(0x99ec,0x9a2c),(0x8a3c,0x8b8c),(0x106d0,0x10944),(0x121a0,0x1222c),(0x18bc4,0x18c16),
                  (0x15da4,0x15e8c),(0x15fd8,0x165b0),(0x8b8c,0x8c58),(0x8c84,0x8d04),(0x17010,0x1708c),(0x170fc,0x1726c),(0x165b0,0x16716),(0x1074,0x12e4),(0x15638,0x15a64),(0x17b24,0x17c34),(0x1f74,0x21ac),(0x412c,0x4150),(0x7f40,0x7f90),(0x6a60,0x72bc),(0x10654,0x106d0),(0x10944,0x10ad0),(0x15b0,0x1640),(0x60,0xa4),
                  (0x4554,0x5018),(0x5468,0x6262),(0x8d04,0x8f00),(0x1553c,0x1554c),(0x145f4,0x14610),(0x148a0,0x14918),(0x154f8,0x1553c),
                  (0x1554c,0x15638),(0x16718,0x16db4),(0x17290,0x1756c),(0x17610,0x176f4)):
        if not bands and i==0x11814: continue
        if not stock and i not in (0x60,0x6a60): continue
        while i<end:
            if b[i]&127 in (11,43,91,127):
                pc=address(i)
                put(m,pc,0x13)
                m.hook_add(UC_HOOK_CODE,step,i,begin=pc,end=pc)
            i+=4 if b[i]&3==3 else 2

def board(stock,serial=False,buttons=False,bands=False):
    b=(target.parent/'stock.bin' if stock else target/'black-pearl-hybrid.bin').read_bytes()
    m=player(b,False)
    m.mem_map(0x20140000,0x40000)
    m.mem_map(0x12000000,4096)
    m.mem_map(0x20120000,4096)
    m.mem_map(0x20130000,0x9000)
    m.mem_map(0x21002000,8192)
    m.mem_map(0x21005000,4096)
    m.mem_map(0x21010000,4096)
    m.mem_map(0x21000000,4096)
    m.mem_map(0x21004000,4096)
    log=[]
    vendor(m,b,log,stock,bands)
    # Compare the actual operand of each preserved limiter. Both copies
    # use a5. Use the same passthrough model for arithmetic downstream.
    limiter=address(b.index(bytes.fromhex("ff87d7e5")))
    put(m,limiter,0x13)
    m.hook_add(UC_HOOK_CODE,lambda m,*args: log.append(("limit",m.reg_read(UC_RISCV_REG_A5))),
               begin=limiter,end=limiter)
    def ready(m,access,ptr,size,val,ctx): put(m,ptr,0)
    m.hook_add(UC_HOOK_MEM_READ,ready,begin=0x20160008,end=0x2016000b)
    # Observe CSR writes in instruction order without assuming hardware effects.
    def csr(m,pc,size,value):
        log.append(('csr7cc',value))
    for value in (7,23):
        raw=(0x7cc05073|(value<<15)).to_bytes(4,'little')
        i=b.index(raw,0x67d8,0x6890)
        pc=address(i)
        put(m,pc,0x13)
        m.hook_add(UC_HOOK_CODE,csr,value,begin=pc,end=pc)
    def call(m,pc,size,params):
        i,n=params
        args=[m.reg_read(UC_RISCV_REG_A0+j) for j in range(min(n,8))]
        args.extend(get(m,m.reg_read(UC_RISCV_REG_SP)+4*j) for j in range(n-8))
        if i==0x189e4:
            data=bytes(m.mem_read(args[1],2*args[0]))
            m.mem_write(args[1],bytes(x^0x55 for x in data))
            args[1]=data.hex()
        if i==0x176f4: args=[bytes(m.mem_read(args[0],2)+m.mem_read(args[0]+4,13)).hex()]
        if i==0x7ca4: args=[bytes(m.mem_read(args[0],80)).hex()]
        if i==0xf9a8: m.mem_write(args.pop(),bytes([0x93]))
        if i==0x9a68:
            m.mem_write(args[0],bytes(args[2]))
            return
        log.append((hex(i),*args))
        m.reg_write(UC_RISCV_REG_A0,0)
    for i,n in [(0x17554,2),(0x17b68,1),(0x1222c,1),(0x13ebc,4),(0x189e4,4),(0x8f00,5),(0x18a98,4),(0x9358,1),(0x939c,6),(0x96d0,5),(0x7f10,5),
                (0x1503c,14),(0x0f40,4),(0x0f50,3),(0x0f60,3),(0x0f70,0),(0x15a64,3),(0x176f4,1),(0x6890,2),(0x7ca4,1),(0x14cbc,1),(0x8fb4,3),(0x8290,1),(0x8620,6),(0xf948,3),(0xf9a8,3),(0x14c84,1),
                (0x15e8c,2),(0x0f00,1),(0x15194,2),(0x1532c,3),
                (0x16ee4,1),(0x9a68,3),]:
        if bands and i==0x13ebc: continue
        if not buttons and i in (0x17554,0x17b68,0x1222c): continue
        if buttons and i in (0x1503c,0x7ca4,0x8290,0x8620,0x15194,0x1532c): continue
        if serial and 0x8fb4<=i<0x9990: continue
        pc=address(i)
        put(m,pc,0x8067)
        m.hook_add(UC_HOOK_CODE,call,(i,n),begin=pc,end=pc)
    start,end=(0x188fc,0x18954) if stock else (0x101b0,0x103f4)
    wfi=address(b.index(bytes.fromhex("73005010"),start,end))
    put(m,wfi,0x13)
    m.hook_add(UC_HOOK_CODE,lambda *args: log.append(("wfi",)),begin=wfi,end=wfi)
    def trace(m,access,p,n,val,ctx):
        if not 0x130000<=p<0x140000: log.append((p,n,val))
    m.hook_add(UC_HOOK_MEM_WRITE,trace)
    return m,log

def test():
    pair=board(True),board(False)
    count=0
    ctx=gp+0x1b228
    p=0x120000
    def check(i,args,fields):
        nonlocal count
        for m,log in pair:
            for ptr,v in fields.items(): put(m,ptr,v)
            sp=0x13ffe0 if len(args)>8 else 0x140000
            m.reg_write(UC_RISCV_REG_SP,sp)
            for j,v in enumerate(args[:8]): m.reg_write(UC_RISCV_REG_A0+j,v)
            for j,v in enumerate(args[8:]): put(m,sp+4*j,v)
            m.reg_write(UC_RISCV_REG_RA,0x9800)
            log.clear()
            try: m.emu_start(address(i),0x9800,count=100000)
            except Exception:
                print('fault',hex(i),args,hex(m.reg_read(UC_RISCV_REG_PC)))
                raise
            assert m.reg_read(UC_RISCV_REG_PC)==0x9800,(hex(i),hex(m.reg_read(UC_RISCV_REG_PC)))
            assert m.reg_read(UC_RISCV_REG_SP)==sp,(hex(i),args,hex(m.reg_read(UC_RISCV_REG_SP)))
            if i in (0x4360,0x43e0,0x4554,0x6150,0x5468,0x596c,0x6080) or (i==0x16718 and get(m,p)>>16==256):
                # Builders change store widths and order. Compare the exact
                # set of RAM bytes written and their final values.
                touched=sorted({a+j for row in log if isinstance(row[0],int)
                                for a,n in [row[:2]] for j in range(n)})
                log[:]=[row for row in log if not isinstance(row[0],int)]
                log.extend((hex(a),m.mem_read(a,1)[0]) for a in touched)
                if i not in (0x4360,0x43e0,0x16718): log.append(('speed',m.reg_read(UC_RISCV_REG_A0)))
            if i==0x16718:
                log[:]=[row for row in log if row[0]!=ctx+12]
                log.append(('EP0',bytes(m.mem_read(ctx,26)).hex()))
            if i in (0x11c9c,0x14b10,0x72bc,0x7640,0x75e0,0x8fb4,0x99b8,0x9814,0x139c4,0x13a60,0x13af8,0x120ec,0x11de4,0x8a50,0x8a78,0x15a10,0x8d04,0x8d10,0x8d1c,0x8d3c,0x8e5c,0x148a0,0x1f74,0x172a0,0x172bc,0x172d8,0x172e4,0x172f0,0x17314,0x17334,0x17350): log.append(('return',m.reg_read(UC_RISCV_REG_A0)))
        a,b=[item[1] for item in pair]
        if i==0x8d84 and args[4]==3:
            # Stock emits three byte stores per sample. v14 emits one
            # zero-padded word. Stereo swaps must also have zero padding.
            merged=[]
            j=0
            for sample in range(args[2]//3):
                addr=a[j][0]-1
                assert addr%4==0
                assert [(x,n) for x,n,v in a[j:j+3]]==[(addr+k,1) for k in (1,2,3)]
                word=sum(a[j+k][2]<<(8+8*k) for k in range(3))
                merged.append((addr,4,word))
                j+=3
                if sample%2 and fields[args[3]+44] in (1,2):
                    for dest in (addr,addr-4):
                        x,n,v=a[j]
                        assert (x,n)==(dest,4)
                        merged.append((x,n,v&0xffffff00))
                        j+=1
            assert j==len(a)
            a=merged
        if i==0x15a10 and args[1]==256*4:
            # Stock counts matching words in an 8-bit register. Exactly 256
            # matches must now return true instead of wrapping back to 0.
            marker=0x96969696 if args[2]>1 else 0
            if all(v==marker for v in fields.values()):
                assert a[-1]==('return',0) and b[-1]==('return',1)
                a[-1]=('return',1)
        if i==0x43e0:
            # v6 starts in standard mode, with six rather than eight playback clocks.
            field=hex(gp+0x15f64+82)
            assert (field,8) in a and (field,6) in b
            a[a.index((field,8))]=(field,6)
        if a!=b:
            j=next((j for j,t in enumerate(zip(a,b)) if t[0]!=t[1]),min(len(a),len(b)))
            raise AssertionError((count,hex(i),args,list(fields.items())[-3:],j,a[j:j+3],b[j:j+3]))
        count+=1
    main_pair=pair
    pair=board(True,True),board(False,True)
    from timer_cases import button_cases
    original_pair=pair
    pair=board(True,buttons=True),board(False,buttons=True)
    button_cases(check,p)
    pair=original_pair
    from timer_cases import serial_cases
    serial_cases(check,p)
    pair=main_pair
    from timer_cases import timer_cases
    timer_cases(check,p)
    from timer_cases import sense_cases
    sense_cases(check,p)
    for pin,on in product(range(40),range(2)):
        check(0x4150,(pin,on,213),{})
    for on,level in product(range(2),(0,1,127,255)):
        check(0x4250,(102,127,251,on,level),{})
        check(0x4300,(15,on),{gp+0x15f4b:1,gp-0x6988:level})
    check(0x4360,(p,),{})
    check(0x43e0,(),{})
    for color,state,invert in product(range(8),range(3),range(2)):
        check(0x2e54,(color,state,invert),{})
    for entry in (0xff34,0xffbc,0xffd8,0xfff4):
        check(entry,(p,),{})
    for code,mode,playing in product(range(11),range(4),range(3)):
        check(0x10010,(p,0,gp-0x768,playing),{p+44:mode,gp-0x768:code|(playing<<8)|((mode*30)<<16),gp-0x764:100})
    for ch in (5,6):
        check(0x8958,(ch,p,p+256),{})
    check(0x88cc,(p,128),{})
    for entry,rate,bits,mode in product((0x128b0,0x131b8),(44100,48000,96000),(16,24),(0,5)):
        for tick in range(48 if rate==44100 else 2):
            fields={p+12:mode,0x106480:0x40b06666,gp+0x1543c:mode,p+136:1,gp+0x15f70:bits,gp+0x1b28e:256,
                    0x10647c:0x42306666,0x106448:0,0x10644c:0x40000000,0x106450:0,0x106454:0x40080000}
            if not tick: fields.update({p+j:0 for j in range(24,56,4)})
            fields.update({p+2048+4*j:(j*0x17ff22+tick) for j in range(24)})
            check(entry,(p,p+128,rate,bits,p+2048),fields)
    check(0xfe18,(),{})
    for hz in (0,60000000,60000001,90000000,90000001,240000000,240000001,360000000):
        check(0xfe78,(hz,),{0x20090000:0xffffffff})
        check(0x13bf4,(hz,),{})
    for flag in (0,1):
        check(0x8890,(flag,3),{0x21004004:0xffffffff})
        check(0x15008,(flag,),{})
        check(0x14fcc,(flag,),{})
    for hz in (44100,48000,88200,96000,176400,192000,352800,384000,705600,768000,8000):
        check(0x10ec4,(p,8,10,hz,0),{})
    lv,fmt,ops=p+128,p+256,p+512
    callbacks={ops+j:address(0x0f00) for j in (12,16,32)}
    callbacks.update({ops+20:address(0x0f40),ops+24:address(0x0f50),ops+28:address(0x0f60),
                      gp-0x740:address(0x0f70),gp-0x760:address(0x0f70),gp-0x558:address(0x0f00)})
    for mode,flag in product(range(4),range(2)):
        for req in (1,255,2):
            check(0x101b0,(p,lv,fmt,ops),{**callbacks,p+40:req,p+44:mode,fmt:48000,fmt+4:24,
                  fmt+50:0xfff0e800,fmt+194:0x12340000,gp+0x15f51:flag})
        for running in (0,1):
            check(0x103f4,(p,lv,ops),{**callbacks,p:running,p+44:mode,ops+4:flag,lv+32:1,
                  lv+36:7,lv+40:9,0x20003000:65535})
    for event,flag,profile in product((0,1,2,3),range(2),(0,3)):
        check(0x10504,(p,lv,0,fmt),{p+8:event,p+4:flag,fmt:profile,0x80080:address(0x0f00)})
    for enabled in (0,1):
        check(0x60,(),{0x20000010:enabled<<17,0x20000024:12,0x4c000008:0x48001000,0x4c000010:123})
        check(0x60,(),{0x20000010:enabled<<17,0x20000024:12,0x4c000008:0x48001000,0x4c000010:4096})
        check(0x2b40,(enabled,),{})
        check(0x10a74,(),{gp+0x15f4e:enabled})
        check(0x10a38,(p,p+4),{gp-0x774:enabled,gp-0x770:2})
    check(0x2d1c,(p,0,1,address(0x2a38),address(0x2a68),address(0x2a88),1,2,3,4,5,6),{})
    check(0x15b0,(p,),{gp-0x6c8:0xfffe1234,gp-0x794:0x2010102})
    for n in range(8):
        check(0x18bc4,(),{0x20140010:n})
        check(0x18c00,(),{0x20150010:n})
    for n in range(3):
        check(0x121a0,(n,),{})
        check(0x121f0,(n*100,),{})
        check(0x8a3c,(n,),{0x20170010+256*n:0xff})
        for entry in (0x8a50,0x8a78,0x8aa0):
            check(entry,(n,127),{0x200a0004:1<<22,0x200b0004:1<<8})
        check(0x10810,(p,p+4),{p:n,p+4:n})
    check(0x1084c,(),{0x20000000:0x1234})
    for n in range(32):
        check(0x108bc,(p,),{gp+0x153fc+4*j:3 if n&(1<<j) else 0 for j in range(5)})
    for mode,v in product(range(5),(500,501,899,900,901)):
        check(0x107a4,(0,p,v),{p:mode,p+4:1,p+28:0})
    check(0xfdb0,(p,),{})
    check(0xfdf8,(p,),{})
    for state in range(4):
        cfg=p+128
        check(0x106d0,(stream,p,cfg),{stream:state,stream+44:1,fmt:44100,
              gp-0x744:address(0x0f00),**{cfg+j:address(0x0f00) for j in (12,16,32,36)}})
    check(0x8ad4,(),{gp+0x1b28e:256,gp+0x1b2be:4096,gp+0x1b2ae:128})
    ring=gp-0x54c
    for speed,mode,flag,waited,marker in product((0,1),(0,2),(0,1,254,255),(0,1000),(0,1,5,250)):
        check(0x15da4,(stream,fmt),{stream+24:0,stream+40:flag,stream+44:mode,
              stream+48:waited,fmt+4:24,gp-0x78c:speed,ring:marker<<24,ring+4:marker<<24,
              ring+8:(255-marker)<<24,ring+12:(255-marker)<<24})
    for init,ep in product((0,1),(1,3)):
        check(0x15fd8,(p,init),{p:p+128,p+4:48,p+8:ep,fmt+12:24,gp+0x1b28e:256,
              gp+0x1b290:64,usb+16:0x56781234,usb+12:3<<16})
    for speed,hz,bits,init,offset,value,eq in product((0,1),(48000,768000,1411200),(16,24,32),(0,1),(0,4798),(0,0x76543210),(0,1)):
        check(0x16110,(p,init),{p+4:3072,p+8:0,p+12:7,usb+12:3<<16,usb+20:1<<16,usb+24:24,
              usb+60:value,gp+0x1b2be:4096,gp+0x1b2c0:1088,stream:3,stream+24:offset*(bits//8),
              stream+40:0,stream+44:0,stream+48:1000,stream+56:0,stream+60:0,fmt:hz,fmt+4:bits,
              gp-0x78c:speed,gp-0x714:8000,gp-0x6e8:0,gp-0x737:eq,gp+0x153f4:0xc0000000,gp+0x153f8:0xf1234567})
    for value in (0,1,2,127):
        fields={0x20006000:0xeafceafc,0x2000600c:0x789abcd0,usb+4:0x12345678,usb+8:0xfedcba98}
        for i in (0x8b8c,0x8bbc,0x8bf0,0x8c24,0x8c84,0x170fc,0x17130,0x17148,
                  0x17160,0x17194,0x171c8,0x17208,0x17224,0x17240):
            check(i,(value,),fields)
    for ep,init,length in product((5,6),(0,1),(0,4,64)):
        check(0x165b0,(p,init),{p:p+128,p+4:64,p+8:0,p+12:ep,gp-0x6d4:p+128,
              gp+0x1b2ae:128,gp+0x1b2b0:576,usb+12:1<<16,usb+24:length,
              usb+16:0x12345678,usb+20:0xfedcba98,usb+32+ep*4:0x10101010})
    for family,status in product(range(3),(0,2,64,66)):
        check(0x1094,(family,p),{0x200a0004:1<<22,0x200a0014:status,
                     **{p+4*j:j+1 for j in range(8)}})
    for mode in (0,1,2):
        check(0x17b68,(mode,),{usb:0xffff})
        check(0x15638,(0,p),{p:4 if mode else 0})
        check(0x156b8,(),{0x20170018:mode<<5})
    for port,value in product(range(3),(0,1,4)):
        for entry in (0x156d4,0x1573c,0x15788,0x157d4,0x15820,0x15854,0x15894):
            check(entry,(port,value,3),{0x200a0000:0xfedcba98,0x200b0000:0x12345678})
    for bits,n in product((16,24,32),(2,3,8,32)):
        for entry in (0x158e8,0x1599c,0x159cc):
            check(entry,(p,bits,n),{p+4*j:(j*0x13579bdf)^0xf0ff55aa for j in range(n)})
    for mode,n,v in product((0,1,2),(0,1,8,255,256),(0,0x96969696,1)):
        check(0x15a10,(p,n*4,mode),{p+4*j:v for j in range(n)})
    timer=0x12000000
    for low,delay in product((0,1,0xfffffff0,0xffffffff),(0,1,16,0x80000000)):
        check(0x665c,(delay,),{timer:low,timer+4:12})
    def rollover(m,access,ptr,n,val,state):
        state.append(ptr)
        if len(state)==3:
            put(m,timer,7)
            put(m,timer+4,13)
    for m,log in pair:
        m.hook_add(UC_HOOK_MEM_READ,rollover,[],begin=timer,end=timer+7)
    check(0x665c,(25,),{timer:0xffffffff,timer+4:12})
    for m,log in pair:
        assert get(m,timer+8)==32 and get(m,timer+12)==13
    adc=0x20120000
    for mask,seed in product(range(16),(0,0xffffffff,0x55aa55aa)):
        regs={adc+j:seed for j in range(0,0x98,4)}
        regs.update({0x21000004:seed,0x21004000:seed,0x20003000:seed,0x20002000:seed})
        cfg=[1,6,5,4,3,mask&1,8,1,0,0]+[(j+1 if mask&(1<<j) else 0) for j in range(4)]
        cfg+=[6,3,1,5,2,1,4,1,5,1,mask%5,(mask+1)%5,1,0,1]
        check(0x6e98,(p,),{**regs,**{p+4*j:v for j,v in enumerate(cfg)}})
        check(0x720c,(mask%6,),regs)
        check(0x6ae4,(p,),{**regs,p:3,p+4:mask%6,p+8:1})
        check(0x6d84,(mask%2,mask%5,seed&1),regs)
        check(0x6c8c,(mask%4,seed&1),regs)
    for ch,src,dst in product(range(8),(0,2,4,5,6),(0,2,4,5,6)):
        cfg=[(src<<28)+32,1+ch,4,ch%4,1,15,2,0,1,
             (dst<<28)+64,4,3,3-ch%4,0,14,1,1,0,1,48+ch,ch,ch%2]
        check(0x67d8,(ch,p),{p+j*4:v for j,v in enumerate(cfg)})
    for i,offset,slot in [(0x109a8,4,-0x758),(0x109cc,8,-0x75c),(0x109f0,4,-0x750),(0x10a14,8,-0x754)]:
        for pending,callback in product((0,1,3),(0,address(0x0f00))):
            check(i,(p,),{p+offset:pending,gp+slot:callback})
    for play,capture,busy,countdown in product((0,1,2),(0,5),(0,1),(0,3,4,255)):
        check(0x10944,(p,p+80,p+128,0,0),{p:play,p+92:capture,gp+0x15f40:busy,p+64:countdown})
    for mode,state in product(range(4),range(5)):
        check(0x10978,(p,),{p+44:mode,p+56:state})
    for chip,clock,source,stereo,route,mode,option in product(range(2),range(2),range(2),
                                                            range(2),range(4),range(3),range(2)):
        check(0x1f74,(chip,p),{p:clock,p+4:source,p+8:stereo,p+12:route,p+16:mode,p+20:option})
    for i in (0x24e8,0x2588,0x2a38,0x2a68,0x2a88):
        for enabled in (0,1): check(i,(enabled,),{})
    for i,pin,mode in product((0x7f40,0x7f64,0x412c,0x145f4),(2,6,35,39,40),range(4)):
        check(i,(pin,mode),{0x20110000+4*pin:0x5555})
    for channel in range(5):
        check(0x148a0,(channel,),{0x2101004c:0x1ff,**{0x21010050+4*j:100+j for j in range(9)}})
    for i in (0x2d94,0x2dc8,0x2dfc,0x2e0c,0x2e38): check(i,(p,),{})
    for state in range(6):
        check(0x10654,(p,fmt),{p+12:state,gp-0x748:0,gp-0x74c:0,fmt+8:48000,fmt+12:16})
    for bits,hz in product((16,24),(44100,48000,96000,192000)):
        check(0x1554c,(1,p,0,0,hz,bits),{p+12:2})
        check(0x17610,(p,),{p:1,p+4:128,p+12:0x110000,p+16:bits})
        for speed in (0,1):
            check(0x17404,(p,hz,bits),{gp-0x78c:speed,usb+16:0,gp+0x1b2f8:1})
    for value in (0,1,0x55,0xff):
        registers={usb+j:0xabcd1234 for j in (0,12,16,20,24,28,96,100)}
        registers.update({gp+0x15f6c:48000,gp+0x15f70:16,gp-0x78c:1,gp+0x1b2f8:1})
        for entry in (0x17290,0x172a0,0x172ac,0x172bc,0x172c8,0x172d8,0x172e4,0x172f0,
                      0x172fc,0x17314,0x17320,0x17334,0x17340,0x17350,0x1735c,0x1736c,
                      0x174dc):
            check(entry,(value,),registers)
        for pending in (0,1):
            check(0x1747c,(value,),{**registers,usb+16:pending<<16,usb+12:3<<16})
        check(0x17520,(p,p+16,value),{})
        check(0x1753c,(p,p+16,value),{})
        check(0x17554,(p+16,value),{})
    for value in (0,1,4,8,15,16,24,32,64,128,256,512,1024,1025,2048,4096,8192):
        registers={usb+j:0x12345678 for j in range(0,32,4)}
        for entry in (0x8d04,0x8d10,0x8d1c,0x8d28,0x8d3c,0x8d48,0x8d5c,0x8e5c):
            check(entry,(value,),registers)
        check(0x1553c,(p,),{p:value})
        check(0x8e44,(p,3,value,256,2),{})
    check(0x8ee8,(p,p+64),{})
    for width,mode,size in product((2,3,4),range(4),(1,12,31)):
        check(0x8d84,(p,p+256,size,p+64,width),
              {p+12:3,p+64+24:width*2,p+64+44:mode,usb+44:0xfedcba98,
               **{p+256+4*i:0x11110000+i for i in range(20)}})
    for entry,group,audio,hs,indices in product((0x4554,0x6150),range(6),(0,1),(0,16),
                                               ((1,2,3,0),(11,22,33,44))):
        profile={gp+0x153c4:group,gp+0x153c8:audio,usb:hs<<8}
        profile.update({gp+0x153d0+4*j:v for j,v in enumerate(indices)})
        check(entry,(),profile)
    for speed,state in product((0,1),range(4)):
        dev=gp+0x1b264
        config=0x120200
        fields={ctx:0,ctx+4:1,ctx+8:speed,ctx+12:0,ctx+16:0,ctx+24:0,
                gp-0x6f0:state,gp-0x6f4:config,gp-0x78c:speed,gp-0x568:address(0x0f00),
                gp+0x153d4:2,gp+0x153d8:3,gp+0x153c8:0,gp-0x778:state,
                dev+14:0x1030201,gp+0x1b260:1,gp+0x1b280:config,gp+0x1b278:config,
                config:0x01550209,config+4:0x104,gp+0x1b24c:p+64,gp+0x1b2f8:1,
                stream:1,stream+40:0,gp+0x1543c:5,fmt+4:0,fmt+8:48000,fmt+12:0,usb+16:0}
        def request(t,r,v,index,n):
            check(0x16718,(ctx,p),{**fields,p:t|(r<<8)|(v<<16),p+4:index|(n<<16)})
        for kind in (1,2,3,6,7,0x22):
            for n in (8,255):
                request(0x81 if kind==0x22 else 0x80,6,kind<<8,0,n)
        for idx in range(1,5): request(0x80,6,0x300+idx,0,255)
        for r in (0,1,2,3,5,8,9,10,12):
            request(0 if r in (1,3,5,9) else 128,r,1 if r in (3,5,9) else 0,2 if r==10 else 0,2)
        for interface,alt in product((2,3),range(5)): request(1,11,alt,interface,0)
    print('PASS:',count,'routing, timer, DMA, board, capture and enumeration traces')
if __name__=='__main__': test()
