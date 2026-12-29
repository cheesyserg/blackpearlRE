"""Exercise the web app's actual JavaScript codec against the compiled RV32 service."""
import re,json,sys,subprocess,shutil
from pathlib import Path
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'firmware'/'target'))
from peripheral_test import fixture,address,put,gp,UC_RISCV_REG_SP,UC_RISCV_REG_RA,UC_RISCV_REG_A0,UC_RISCV_REG_A1,UC_RISCV_REG_PC
codec=(root.parent/'docs/index.html').read_text(encoding='utf8').split('<script>')[1].split('let device=')[0]
def js(code,values=None):
    return json.loads(subprocess.check_output([shutil.which('node') or 'node.exe','-e',codec+code],input=json.dumps(values).encode()))
cases=js("""
let cases=[["version","0.5",null,[...encode("version")]]];
for(const k of Object.keys(fields)){
 const [,lo,hi,step]=fields[k];
 for(let v=lo;v<=hi;v+=step)cases.push([k,v,[...encode(k,v)],[...encode(k)]]);
}
console.log(JSON.stringify(cases))
""")
m,log=fixture(False,True,True)
for pc in (0x81dc,0x81fc,0x533c): put(m,pc,0x8067)
put(m,gp-0x568,0)
packet,ctx,report=0x120000,0x121000,0x122000
put(m,gp+0x15f86,0x8800)
def send(data):
    m.mem_write(report,bytes([0x4b]+data))
    put(m,ctx,2)
    put(m,ctx+4,report)
    for r,v in ((UC_RISCV_REG_A0,packet),(UC_RISCV_REG_A1,ctx),(UC_RISCV_REG_SP,0x140000),(UC_RISCV_REG_RA,0x9800)):
        m.reg_write(r,v)
    log.clear()
    m.emu_start(address(0x17ea8),0x9800,count=8000000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800
    if data[0]==128:
        assert ('0x1753c',packet,report,64) in log
    return list(m.mem_read(report+1,63))
# Exercise actual PEQ encoding, capability negotiation and transfer.
version=send(cases[0][3])
assert version[23:27]==[80,69,81,1]
old_version=cases[0][3].copy()
old_version[19:23]=bytes(4)
assert send(old_version)[23:27]==[0]*4
assert version[43:47]==[68,83,80,7] and version[51:55]==[86,79,76,1]
from unicorn import UC_HOOK_CODE
put(m,0x20090008,32)
put(m,gp+0x15f4c,1)
writes=[]
def program(m,pc,size,arg):
    off,src,n=[m.reg_read(UC_RISCV_REG_A0+i) for i in range(3)]
    off=log[-1][1]
    assert (0x20000<=off<0x30000 and off%4096==0 and n==780) or (off in (0x3a000,0x3b000) and n==128) or (off in (0x3c000,0x3d000) and n==52)
    writes.append(off)
    m.mem_write(0x48000000+off,bytes(m.mem_read(src,n)))
m.hook_add(UC_HOOK_CODE,program,begin=0x82200,end=0x82200)
assert version[35:39]==[76,69,68,1]
assert version[31:35]==[80,82,86,1]
preview_cases=js("""
console.log(JSON.stringify([["filter",4],["mode",1],["led",0]].map(([k,v])=>[
 [...boardPacket(k,v)],[...boardPacket(k)],[...encode(k)],[...encode(k,v)]
])))
""")
for i,(preview,read,normal,commit) in enumerate(preview_cases):
    before=send(normal)[3]
    send(preview)
    response=send(read)
    assert response[31:35]==[80,82,86,1] and response[3]==preview[3]
    assert send(normal)[3]==before and not writes
    for offset,val in [(3,5 if not i else 2),(4,255),(27,0)]:
        bad=preview.copy()
        bad[3]=0
        bad[offset]=val
        send(bad)
        assert send(read)[3]==preview[3] and not writes
    send(commit)
    assert send(normal)[3]==commit[3] and send(read)[3]==preview[3]
print("PASS device preview negotiation, bounds and explicit filter/amp/LED commit")
assert version[59:63]==[66,80,56,1]
bank=js("""
const fx=Object.fromEntries(fxKeys.map(k=>[k,fields[k][1]]));
console.log(JSON.stringify(Array.from({length:32},(_,slot)=>{
 const data=packPreset({format:"Black Pearl DSP 1",name:"Slot "+slot,fx:{...fx,tube:slot},bands:[{hz:100+slot,gain:512,q:256}]});
 return [[...data],Array.from({length:7},(_,i)=>[...bankPacket(slot,i,data)]),Array.from({length:6},(_,i)=>[...bankPacket(slot,i)])];
})))
""")
probe=bank[0][2][0].copy()
probe[57:59]=[0xab,0xcd]
assert send(probe)[57:59]==[0xab,0xcd]
def read_slot(i):
    return sum([send(r)[7:39] for r in bank[i][2]],[])
assert not any(read_slot(31))
for j in (0,1,3,4,5,6): send(bank[0][1][j])
bad=bank[0][1][-1].copy()
bad[7]^=1
for r in bank[0][1][:-1]+[bad]: send(r)
for r in bank[0][1]:
    invalid=r.copy()
    invalid[4]=160
    send(invalid)
assert not writes
for i,(_,blocks,_) in enumerate(bank):
    for r in blocks: send(r)
    assert writes[-1]==0x20000+(i//4*2+1-i%2)*4096
assert len(writes)==32
for i,(data,_,_) in enumerate(bank): assert read_slot(i)==data,i
m.mem_write(0x48000000+writes[-1],bytes(100))
assert not any(read_slot(31))
for i in range(31): assert read_slot(i)==bank[i][0]
writes.clear()
print("PASS all 32 DSP slots, transfer bounds, checksum, interrupted save and previous generation")
packets,reads,on,query=js(r"""
const peaks=[{hz:1000,gain:768,q:256}];
const data=packProfile("test.peq",peaks,6);
console.log(JSON.stringify([Array.from({length:5},(_,i)=>[...profilePacket(i,data)]),Array.from({length:4},(_,i)=>[...profilePacket(i)]),[...encode("peqOn",1)],[...encode("peqOn")]]))
""")
for i in (0,1,3,4):send(packets[i])
assert send(query)[5]==0
for packet_data in packets:send(packet_data)
for i,read in enumerate(reads):
    response=send(read)
    assert response[5]==1 and response[7:39-(8 if i==3 else 0)]==packets[i][7:39-(8 if i==3 else 0)]
send(on)
from coefficient_test import setup
import struct
reference=setup(False,False)
for i,hz in enumerate((44100,48000,88200,96000,176400,192000,352800,384000)):
    actual=struct.unpack('<5i',m.mem_read(gp+0x15bb4-200*i,20))
    assert actual==reference(2,768,1000,256,hz),(hz,actual)
    assert struct.unpack('<5i',m.mem_read(gp+0x15bb4-200*i+20,20))==(1<<28,0,0,0,0)
standard,extended=js('console.log(JSON.stringify([[...encode("skip",1)],[...encode("skip",2)]]))')
primary=bytes(m.mem_read(0x4803a000,128))
writes.clear()
send(extended)
assert not writes and not send(query)[5] and not m.mem_read(gp-0x737,1)[0]
from copy import deepcopy
other=deepcopy(packets)
other[0][7:15]=b"high.peq"
for i in range(6):
    for j,v in enumerate(struct.pack('<HHh',500+i*200,256,512)):
        pos=56+6*i+j
        other[pos//32][7+pos%32]=v
other[3][27]=6
for block in other: send(block)
assert not writes and not send(query)[5]
other[3][27]=5
for block in other: send(block)
send(on)
assert writes==[0x3b000,0x3b000] and send(query)[7]==1
assert primary==bytes(m.mem_read(0x4803a000,128))
for i in range(5):
    assert struct.unpack('<5i',m.mem_read(gp+0x1563c+20*i,20))==reference(2,512,500+200*i,256,384000)
writes.clear()
for request,name in ((standard,b'test.peq'),(extended,b'high.peq'),(standard,b'test.peq')):
    send(request)
    assert not writes and send(query)[7]==1 and bytes(send(reads[0])[7:15])==name
print("PASS separate flash presets, five-band limit, 384 kHz coefficient bank and read-only mode switching")
# Exercise explicit-Q shelf upload and real RV32 coefficient generation
# before the later control sweep stubs the coefficient bank builder.
off,shelves,expected=js(r"""
const {bands}=parsePeq("Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.707\nFilter 2: ON HSC Fc 7500 Hz Gain -3 dB Q 1.25\nFilter 3: ON PK Fc 3000 Hz Gain -3 dB Q 2\nFilter 4: ON HSC Fc 20 Hz Gain 12 dB Q 0.5");
const data=packProfile("Shelves",bands,7);
console.log(JSON.stringify([[...encode("peqOn",0)],Array.from({length:5},(_,i)=>[...profilePacket(i,data)]),pcmRates.map(fs=>bands.map(b=>nativeRow(b,fs)))]))
""")
send(extended)
send(off)
writes.clear()
for offset,word in [(58,3<<13|181),(58,1<<13|25),(58,2<<13|7681),(60,12*256+1)]:
    bad=deepcopy(shelves)
    pos=7+offset%32
    bad[offset//32][pos:pos+2]=struct.pack('<H',word)
    for block in bad:send(block)
    assert not writes,(offset,word)
for block in shelves:send(block)
send(on)
assert send(query)[7]==1 and writes==[0x3b000,0x3b000]
send(standard)
assert bytes(m.mem_read(0x4803a000,128))==primary
send(extended)
assert send(query)[7]==1
def verify_shelves():
    saved=b"".join(bytes(send(read)[7:39]) for read in reads)
    draft=b"".join(bytes(block[7:39]) for block in shelves[:4])
    assert saved[:117]==draft[:117] and saved[117]==1 and saved[118:120]==draft[118:120]
verify_shelves()
for i,rate_rows in enumerate(expected):
    for j,row in enumerate(rate_rows):
        actual=struct.unpack('<5i',m.mem_read(gp+0x15bb4-200*i+20*j,20))
        assert max(abs(x-y) for x,y in zip(actual,row))<=1,(i,j,actual,row)
send(standard)
writes.clear()
print("PASS shelf negotiation, validation, flash reload and Q28 coefficients at eight rates")
# Further control sweeps only need flash and control state.
put(m,0x20d8,0x8067)
m.ctl_flush_tb()
assert send(query)[7]==1
def reboot():
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.emu_start(0x480054e4,0x9800,count=30000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800
m.mem_write(0x4803a000,b'X')
reboot()
assert send(query)[5:8]==[0,0,0]
m.mem_write(0x4803a000,b't')
reboot()
assert send(query)[7]==1 and bytes(send(reads[0])[7:15])==b"test.peq"
results=[]
for name,value,write,read in cases:
    if name=='play' and value==-60:
        send(next(w for k,v,w,r in cases if k=='independent' and v==0))
    if write: send(write)
    results.append([name,value,send(read)])
print(js("""
const results=JSON.parse(require("fs").readFileSync(0,"utf8"));
for(const [k,v,response] of results){
 const measured=decode(k,new DataView(Uint8Array.from(response).buffer));
 if(measured!==v)throw Error(k+" "+v+" returned "+measured);
}
console.log(JSON.stringify("PASS "+results.length+" app-to-firmware round trips"))
""",results))

# Model cold-start SRAM copies and the two ROM flash sectors. A mode
# change saves its requested mode before the USB disconnect.
assert not writes or all(off in (0x3a000,0x3b000) for off in writes)
writes.clear()
saves,receipt,dre_read,dre_off,dre_stock=js("""
console.log(JSON.stringify([[6,10,12,14].map(v=>[...savePacket(v)]),[...savePacket()],[...encode("dre")],[...encode("dre",1)],[...encode("dre",0)]]))
""")
def value(data):
    return int.from_bytes(bytes(send(data)[7:9]),'little')
def cold_start():
    image=(root.parent/'firmware/target/black-pearl-hybrid.bin').read_bytes()
    layout=(root.parent/'firmware/target/firmware.map').read_text()
    sections=re.findall(r'^ \.(?:dre_state|vol_state|fx_state|preview_state)\s+0x(\w+)\s+0x(\w+)',layout,re.M)
    assert len(sections)>=6
    for addr,size in sections:
        pc,n=int(addr,16),int(size,16)
        m.mem_write(pc,image[0xf948+pc:0xf948+pc+n])
    put(m,gp+0x15f64+80,6<<16)
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    m.reg_write(UC_RISCV_REG_SP,0x140000)
    m.emu_start(0x4800b23a,0x9800,count=100000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800
    m.reg_write(UC_RISCV_REG_RA,0x9800)
    m.emu_start(0x8d50,0x9800,count=3000)
    assert m.reg_read(UC_RISCV_REG_PC)==0x9800
    mode=value(controls[18][1]) if 'controls' in globals() else 1
    assert bytes(m.mem_read(0x1002ac+30,2))=="DSX"[mode].encode('utf-16-le')
    reboot()
cold_start()
assert value(next(r for k,v,w,r in cases if k=='skip'))==1 and send(dre_read)[3]==0
assert not writes
controls=js("""
console.log(JSON.stringify(fxKeys.map((k,i)=>[[...encode(k,[1,45,115,12,178,0,1,75,63,55,14,0,72,6,2,1,1,9,2][i])],[...encode(k)]])))
""")
for i,(write,read) in enumerate(controls):
    if i not in (5,13,18):
        send(write)
        assert send(read)[7:9]==write[7:9]
        assert not writes, "RAM preview unexpectedly wrote flash"
print("PASS live DSP edits verified in RAM without flash writes")
temp=js("""
console.log(JSON.stringify(["dre","bypass","dacLevel"].map((k,i)=>[[...boardPacket(k,[1,0,-57][i])],[...boardPacket(k)]])))
""")
for i in (0,1):
    send(temp[i][0])
    assert send(temp[i][1])[3]==temp[i][0][3] and not writes
assert send(dre_read)[3]==0 and send(controls[0][1])[7]==1
send(dre_off)
send(saves[0])
assert value(receipt)==6 and writes==[0x3c000],writes
cold_start()
assert send(dre_read)[3:6]==[1,1,0]
verify_shelves()
assert m.mem_read(gp+0x15f64+82,2)==bytes([8,0])
for i,(write,read) in enumerate(controls):
    if i not in (5,13):assert send(read)[7:9]==write[7:9],i
send(js('console.log(JSON.stringify([...boardPacket("dre",0)]))'))
assert send(temp[0][1])[3]==0 and send(dre_read)[3]==1
send(saves[1])
assert value(receipt)==10 and writes==[0x3c000]
send(dre_stock)
send(saves[2])
assert value(receipt)==12 and writes==[0x3c000,0x3d000]
cold_start()
assert send(dre_read)[3:6]==[0,0,0] and value(controls[18][1])==0
assert m.mem_read(gp+0x15f64+82,2)==bytes([4,0])
m.mem_write(0x4803d000,bytes(4))
cold_start()
assert send(dre_read)[3:6]==[1,1,0] and value(controls[18][1])==2
assert writes==[0x3c000,0x3d000]
mode_on,mode_off,get_mode,level,get_level=js("""
console.log(JSON.stringify([[...encode("independent",1)],[...encode("independent",0)],
 [...encode("independent")],[...encode("dacLevel",-24.5)],[...encode("dacLevel")]]))
""")
send(mode_on)
send(level)
for i,request in enumerate((get_mode,get_level)):
    request[7:9]=[0x87+i,0x56]
    assert send(request)[7:9]==request[7:9]
assert send(get_level)[3]==49 and send(get_mode)[3]==1
send(saves[1])
send(mode_off)
assert send(get_mode)[3]==0
cold_start()
assert send(get_mode)[3]==1 and send(get_level)[3]==80
level[3]=115
send(level)
send(temp[2][0])
temp[2][1][7:9]=[0x34,0x12]
level_reply=send(temp[2][1])
assert level_reply[7:9]==[0x34,0x12] and level_reply[3]==114 and send(get_level)[3]==115
send(saves[1])
send(mode_off)
cold_start()
assert send(get_mode)[3]==1 and send(get_level)[3]==115
send(mode_off)
send(saves[1])
send(mode_on)
cold_start()
assert send(get_mode)[3]==0
print("PASS independent level, startup cap, quiet restore and return to linked volume")
print("PASS DSP and DRE cold start, independent PEQ, USB mode, duplicate save suppression and fallback")

# Boot with erased records and again with the regenerated board record.
settings=bytearray([255])*0x6000
for boot in range(2):
    m,log=fixture(False,True,True)
    m.mem_write(0x1064b0,bytes(0x121f90-0x1064b0))
    put(m,0x20090008,32)
    m.mem_write(0x48038000,bytes(settings))
    for pc,dst in ((0x47d0,gp+0x1664c),(0x4b8c,gp+0x15f40)):
        m.reg_write(UC_RISCV_REG_A0,dst)
        m.reg_write(UC_RISCV_REG_RA,0x9800)
        m.reg_write(UC_RISCV_REG_SP,0x140000)
        m.emu_start(pc,0x9800,count=1000000)
        assert m.reg_read(UC_RISCV_REG_PC)==0x9800
    programmed=[entry for entry in log if entry[0]=='0x82200']
    assert len(programmed)==1-boot
    for _,offset,raw,n in programmed:
        assert (offset,n)==(0x393b4,40)
        settings[0x13b4:0x13dc]=bytes.fromhex(raw)
    cold_start()
    assert send(next(r for k,v,w,r in cases if k=='led'))[3]==1
    assert send(next(r for k,v,w,r in cases if k=='filter'))[3]==1
    assert send(get_mode)[3]==0 and send(dre_read)[3]==0
    assert value(controls[18][1])==1 and send(query)[5]==0
print("PASS clean boot and reboot with LED enabled, filter 1, linked volume, Stock DRE, Standard playback and no custom preset")
