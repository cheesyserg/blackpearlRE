// Exercise the embedded updater against a separate simulated HID bootloader.
// No physical USB device is requested by these tests. Run with Node 22+.
"use strict";
const assert=require("node:assert/strict");
const {crc32}=require("node:zlib");
const {readFileSync}=require("node:fs");
const path=require("node:path");
const src=readFileSync(path.join(__dirname,"../docs/index.html"),"utf8");
const core=src.slice(src.indexOf("const PearlFirmware="),src.indexOf("const updater="));
const hid=new EventTarget();
const bytes=new Uint8Array(readFileSync(path.join(__dirname,"../docs/firmware/Black-Pearl-0.5-v19-live-controls.bin")));
const digest="3deb0aaeaae3c640a99c53484f698f8fadf28caf50cc2a2afd3afdd2e788fdf3";
let asset={name:"Black-Pearl-0.5-v19-live-controls.bin",id:123,state:"uploaded",size:262144,digest:"sha256:"+digest};
let requests=[];
const fakeFetch=async url=>{
 requests.push(url);
 if(url.endsWith("releases/latest"))return Response.json({tag_name:"v19",assets:[asset]});
 if(url.includes("github.io"))return new Response("",{status:404});
 return new Response(bytes);
};
const fw=new Function("navigator","fetch",core+";return PearlFirmware")({hid},fakeFetch);
function response(cmd,body){
 const b=Buffer.alloc(512);
 b.write("BUXX");b.writeUInt16LE(cmd+0x100,4);
 b.writeUInt16LE(body.length,8);
 b.writeUInt32LE(crc32(b.subarray(0,10)),10);
 if(body.length){b.set(body,14);b.writeUInt32LE(crc32(Buffer.from(body)),14+body.length)}
 return b;
}
class Boot extends EventTarget{
 constructor(){
  super();
  Object.assign(this,fw.ROM);
  const reports=[{reportId:0,items:[{reportSize:8,reportCount:512}]}];
  this.collections=[{inputReports:reports,outputReports:reports}];
  this.flash=bytes.slice();this.writes=0;this.reboots=0;
 }
 async sendReport(id,data){
  assert.equal(id,0);assert.equal(data.length,512);
  const b=Buffer.from(data),cmd=b.readUInt16LE(4),n=b.readUInt16LE(8);
  assert.equal(b.toString("ascii",0,4),"BUXX");
  assert.equal(b[6],0);assert.equal(b[7],+(cmd===0x110));
  assert.equal(b.readUInt32LE(10),crc32(b.subarray(0,10)));
  const body=b.subarray(14,14+n);
  if(n)assert.equal(b.readUInt32LE(14+n),crc32(body));
  assert(b.subarray(n?18+n:14).every(x=>x===0));
  let out=[];
  if(cmd===0x110)out=Buffer.alloc(44);
  else if(cmd===0x122||cmd===0x120){
   assert.equal(n,16);assert.equal(body.readUInt32LE(8),256);
   this.pos=body.readUInt32LE(0)-0x48000000;this.left=body.readUInt32LE(4);
   if(cmd===0x120){
    if(this.pos===0)assert.equal(this.left,0x1f0d0);
    else{
     assert(this.pos>=0x38000&&this.pos<0x3e000&&this.pos%4096===0);
     assert.equal(this.left,4096);
    }
    this.flash.fill(0xff,this.pos,this.pos+this.left);
   }
  }else if(cmd===0x123){
   assert(this.left>0);
   out=this.flash.slice(this.pos,this.pos+Math.min(this.left,256));
   if(this.mismatch&&this.writes&&this.pos===512)out[5]^=1;
   this.pos+=out.length;this.left-=out.length;
  }else if(cmd===0x121){
   assert.equal(n,Math.min(256,this.left));
   this.flash.set(body,this.pos);
   this.writes++;this.pos+=n;this.left-=n;
   out=[this.refuse?1:0];
  }else if(cmd===0x124)this.reboots++;
  else assert.fail("Unexpected command");
  const ack=response(cmd,out);
  if(this.badCrc)ack[10]^=1;
  if(this.disconnected){
   hid.dispatchEvent(Object.assign(new Event("disconnect"),{device:this}));return;
  }
  this.dispatchEvent(Object.assign(new Event("inputreport"),{
   reportId:0,data:new DataView(ack.buffer,ack.byteOffset,ack.length)
  }));
 }
}
async function cleanInstallTests(image){
 const dev=new Boot(),send=(cmd,data)=>fw.exchange(dev,cmd,data);
 dev.flash[0x37000]^=1;
 await assert.rejects(fw.cleanInstall(send,image),/EXT/);
 dev.flash[0x37000]^=1;
 dev.flash[128]^=1;
 await assert.rejects(fw.cleanInstall(send,image),/does not match/);
 dev.flash[128]^=1;
 const unknown=bytes.slice();
 [unknown[128],unknown[129]]=[unknown[129],unknown[128]];
 await assert.rejects(fw.cleanInstall(send,await fw.validate(unknown)),/recognized/);
 assert.equal(dev.writes,0);
 dev.flash.set([7,77,101,108],0x3f000);
 for(const pos of [0x37fff,0x38bb4,0x39000,0x393b3,0x393dc,0x3a080,0x3b080,0x3c034,0x3d034,0x3e000])dev.flash[pos]=49;
 const expected=dev.flash.slice();
 for(const [offset,len] of [[0x38000,0xbb4],[0x393b4,40],[0x3a000,128],[0x3b000,128],[0x3c000,52],[0x3d000,52]]){
  dev.flash.fill(0,offset,offset+len);
  expected.fill(255,offset,offset+len);
 }
 const before=dev.flash.slice(fw.CPU);
 dev.mismatch=true;
 await assert.rejects(fw.cleanInstall(send,image),/Readback mismatch/);
 assert.deepEqual(dev.flash.slice(fw.CPU),before);
 dev.mismatch=false;dev.writes=0;
 let progress=0;
 await fw.cleanInstall(send,image,(_,n)=>{assert(n>=progress&&n<=1);progress=n});
 assert.equal(progress,1);assert.equal(dev.writes,497+96);
 assert.deepEqual(dev.flash,expected);
 dev.writes=0;
 await fw.cleanInstall(send,image);
 assert.equal(dev.writes,497);
 dev.flash[0x393b4+19]=0;
 const refused=async(cmd,data)=>{
  dev.refuse=cmd===0x121&&dev.pos>=0x38000;
  return send(cmd,data);
 };
 await assert.rejects(fw.cleanInstall(refused,image),/rejected/);
 dev.refuse=false;
 dev.flash=expected.slice();dev.flash[0x38000]=0;
 const broken=async(cmd,data)=>{
  const result=await send(cmd,data);
  if(cmd===0x121&&dev.left===0&&dev.pos===0x39000)dev.flash[0x38000]^=1;
  return result;
 };
 await assert.rejects(fw.cleanInstall(broken,image),/readback failed/);
 assert.equal(dev.reboots,0);
 console.log("PASS clean install, preserved unrelated bytes, skipped blank sectors, EXT and CPU checks, write failures");
}
async function main(){
 const image=await fw.validate(bytes,digest);
 assert.equal(image.version,19);
 await cleanInstallTests(image);
 for(const i of [0,32,44,56,0x1560,0xd828,0x10000,0x37020,0x3f000]){
  const bad=bytes.slice();bad[i]^=1;
  await assert.rejects(fw.validate(bad));
 }
 await assert.rejects(fw.validate(bytes.slice(1)));
 assert.equal((await fw.latest(()=>{})).digest,digest);
 assert.equal(requests.length,3);
 asset.digest="sha256:"+"f".repeat(64);
 await assert.rejects(fw.latest(()=>{}),/SHA-256 mismatch/);
 asset.name="../../wrong.bin";
 await assert.rejects(fw.latest(()=>{}),/matching/);
 const dev=new Boot(),send=(cmd,data)=>fw.exchange(dev,cmd,data);
 fw.checkRom(dev);
 assert.throws(()=>fw.checkRom({...dev,collections:[]}));
 assert.equal(Buffer.from(fw.packet(0x110)).subarray(0,14).toString("hex"),"425558581001000100006db58de8");
 assert.throws(()=>fw.reply(0x120,response(0x121,[0])),/acknowledgement/);
 const bad=response(0x123,[1,2]);bad[14]^=1;
 assert.throws(()=>fw.reply(0x123,bad),/CRC/);
 dev.flash[0x3f000]^=1;
 await assert.rejects(fw.inspect(send,image),/identity/);
 dev.flash[0x3f000]^=1;
 dev.flash[0x37000]^=1;
 await assert.rejects(fw.inspect(send,image),/EXT/);
 dev.flash[0x37000]^=1;
 dev.badCrc=true;await assert.rejects(fw.inspect(send,image),/CRC/);dev.badCrc=false;
 dev.disconnected=true;await assert.rejects(fw.inspect(send,image),/disconnected/);dev.disconnected=false;
 assert.equal((await fw.inspect(send,image)).version,19);
 // CPU-only updates leave some devices with a different final sector.
 // The alternate record never authorizes a write by itself.
 const tailPrefix=[7,77,101,108];
 dev.flash.set(tailPrefix,0x3f000);
 let inspected=0;
 assert.deepEqual(await fw.inspect(send,image,n=>inspected=n),
  {version:19,sum:image.sum,matches:true,verified:true});
 assert.equal(inspected,fw.CPU);
 dev.flash[0x37000]^=1;
 await assert.rejects(fw.inspect(send,image),/EXT/);
 dev.flash[0x37000]^=1;
 dev.flash[44]^=1;
 await assert.rejects(fw.inspect(send,image),/Cannot verify/);
 dev.flash[44]^=1;
 // Swap bytes without changing the additive checksum or header.
 [dev.flash[128],dev.flash[129]]=[dev.flash[129],dev.flash[128]];
 assert.notEqual(dev.flash[128],dev.flash[129]);
 await assert.rejects(fw.inspect(send,image),/does not match/);
 for(const file of [path.join(__dirname,"../docs/firmware/Black-Pearl-0.5-v15-volume.bin"),path.join(__dirname,"../docs/firmware/Black-Pearl-0.5-v18-presets.bin"),...process.argv.slice(2)]){
  const installed=await fw.validate(new Uint8Array(readFileSync(file)));
  dev.flash=installed.bytes.slice();
  dev.flash.set(tailPrefix,0x3f000);
  const current=await fw.inspect(send,image);
  assert(current.verified&&current.sum===installed.sum&&current.matches===(installed.sum===image.sum));
  assert((await fw.inspect(send,installed)).matches);
  const resetDev=new Boot();
  resetDev.flash[0x3a000]=1;
  await fw.cleanInstall((cmd,data)=>fw.exchange(resetDev,cmd,data),installed);
  assert(resetDev.flash.slice(0x38000,0x3e000).every(x=>x===255));
  assert.deepEqual(resetDev.flash.slice(0,fw.CPU),installed.bytes.slice(0,fw.CPU));
  console.log("PASS alternate record, CPU digest and clean install",installed.sum.toString(16));
 }
 dev.flash=bytes.slice();
 assert.equal(dev.reboots,0);
 assert.equal(dev.writes,0);
 const damaged=await fw.validate(bytes);damaged.bytes[7000]^=1;
 await assert.rejects(fw.program(send,damaged,()=>{}),/checksum/);
 assert.equal(dev.writes,0);
 dev.refuse=true;
 await assert.rejects(fw.program(send,image,()=>{}),/rejected/);
 assert.equal(dev.writes,1);assert.equal(dev.reboots,0);
 dev.refuse=false;dev.mismatch=true;
 await assert.rejects(fw.program(send,image,()=>{}),/517/);
 assert.equal(dev.reboots,0);
 dev.mismatch=false;dev.writes=0;dev.flash[0x3c001]=123;
 // Exercise all sixteen erase sectors used by the 32 presets.
 for(let i=0x20000;i<0x30000;i++)dev.flash[i]=(i*17+i%251)&255;
 const tail=dev.flash.slice(fw.CPU);let pct=0;
 await fw.program(send,image,(_,n)=>{assert(n>=pct&&n<=1);pct=n});
 assert.equal(dev.writes,497);assert.equal(pct,1);
 assert.deepEqual(dev.flash.slice(0,fw.CPU),bytes.slice(0,fw.CPU));
 assert.deepEqual(dev.flash.slice(fw.CPU),tail);
 await send(0x124);assert.equal(dev.reboots,1);
 console.log("PASS release digest, file checks, boot identity, 497 HID writes, full readback, settings preservation, rejection, disconnect and CRC errors");
}
main().catch(e=>{console.error(e);process.exitCode=1});
