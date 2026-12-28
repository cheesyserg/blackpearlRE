// Exercise Pearl Control's actual text, profile and filter codecs.
const fs=require("fs"),assert=require("assert/strict");
const src=fs.readFileSync(__dirname+"/../docs/index.html","utf8").split("<script>")[1].split("let device=")[0];
const {parsePeq,exportPeq,nativeRow,packProfile,unpackProfile,pcmRates,encode}=
 new Function(src+";return {parsePeq,exportPeq,nativeRow,packProfile,unpackProfile,pcmRates,encode}")();
const {bands,preamp}=parsePeq("\ufeffPreamp: -6.3 dB\r\n# test\r\nFilter 1: ON LSC Fc 105 Hz Gain +5.5 dB Q 0.707\r\nFilter 2: OFF None\nFilter 3: ON PK Fc 953.8 Hz Gain -3 dB Q 1,5\nFilter: ON HSQ Fc 8000 Hz Gain 2 dB Q .9");
assert.equal(preamp,-6.3);
assert.deepEqual(bands,[{type:"LSQ",hz:105,gain:1408,q:181},{type:"PK",hz:954,gain:-768,q:384},{type:"HSQ",hz:8000,gain:512,q:230}]);
assert.deepEqual(parsePeq(exportPeq(bands,7)),{preamp:-7,bands});
const packed=packProfile("EQ",bands,7);
assert.deepEqual(unpackProfile(packed).peaks.map(b=>({type:"PK",...b})),bands);
assert.deepEqual([...packed.slice(58,60)],[181,32]);
assert.deepEqual([...packed.slice(64,66)],[128,1]);
assert.deepEqual([...encode("version").slice(19,23)],[80,69,81,63]);
packed[59]=96;assert.throws(()=>unpackProfile(packed));
for(const type of ["LS","HS"])assert.equal(parsePeq("Filter: ON "+type+" Fc 80 Hz Gain -3 dB").bands[0].q,181);
for(const bad of ["HP Fc 20 Hz","PK Fc 20 Hz Gain 3 dB","PK Fc 19 Hz Gain 1 dB Q 1","HSC Fc 3000 Hz Gain 13 dB Q 1","LSQ Fc 50 Hz Gain 1 dB Q 0"])
 assert.throws(()=>parsePeq(exportPeq(bands,7)+"\nFilter 4: ON "+bad),/Line 5/);
assert.throws(()=>parsePeq("Preamp: +3 dB"),/Preamp/);
assert.throws(()=>parsePeq("Filter 1: OFF None"),/No enabled/);
// Evaluate a bilinear transform of the analog shelf independently of the biquad.
let worst=0;
for(const fs of pcmRates)for(const type of ["LSQ","HSQ"])for(const q of [128,181,256,512])
 for(const gain of [-1536,1536,3072])for(const hz of [105,1000,8000]){
  const row=nativeRow({type,hz,gain,q},fs);
  assert(row.every(n=>n>=-2147483648&&n<=2147483647));
  const [b,c,d,e,f]=row.map(n=>n/2**28),A=10**(gain/10240);
  for(const freq of [20,hz/2,hz,hz*1.5,20000]){
   const w=2*Math.PI*freq/fs,x=Math.tan(w/2)/Math.tan(Math.PI*hz/fs),y=Math.sqrt(A)*x*256/q;
   const ratio=Math.hypot(A-x*x,y)/Math.hypot(1-A*x*x,y);
   const expected=A*(type==="LSQ"?ratio:1/ratio);
   const mag=Math.hypot((b+d)*Math.cos(w)+c,(b-d)*Math.sin(w))/Math.hypot((1-f)*Math.cos(w)-e,(1+f)*Math.sin(w));
   worst=Math.max(worst,Math.abs(20*Math.log10(mag/expected)));
  }
 }
assert(worst<.05,worst);
console.log("PASS PEQ text, profile, shelf Q across 8 rates. Max error",worst.toFixed(4),"dB in test sweep");
