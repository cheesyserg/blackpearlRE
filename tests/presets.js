const assert=require("node:assert/strict");
const codec=require("node:fs").readFileSync(__dirname+"/../docs/index.html","utf8").split("<script>")[1].split("let device=")[0];
const {packPreset,unpackPreset,bankPacket,fx}=new Function(codec+`
 return {packPreset,unpackPreset,bankPacket,fx:Object.fromEntries(fxKeys.map(k=>[k,fields[k][2]]))}`)();
const p={format:"Black Pearl DSP 1",name:"🎧".repeat(16),fx,bands:[{hz:125,q:128,gain:1024,type:"LSQ"}]};
const a=packPreset(p);
assert.deepEqual(unpackPreset(a),p);
assert.deepEqual(unpackPreset(packPreset(JSON.parse(JSON.stringify(p)))),p);
for(const patch of [{name:" "},{name:p.name+"A"},{format:"other"},{fx:{...fx,skip:3}},
 {bands:Array(6).fill(p.bands[0])},...["q","gain","hz"].map(k=>({bands:[{...p.bands[0],[k]:65540}]}))])
 assert.throws(()=>packPreset({...p,...patch}));
for(let j=0;j<192;j++){const b=a.slice();b[j]^=1;assert.throws(()=>unpackPreset(b))}
for(const i of [-1,32,0.5])assert.throws(()=>bankPacket(i,0));
console.log("PASS preset JSON, Unicode names, mode and filter bounds, integrity and slot limits");
