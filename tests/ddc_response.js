// Test the actual browser translator against independent octave-width peaks.
const fs=require('fs'),assert=require('assert');
const codec=fs.readFileSync(__dirname+'/../docs/index.html','utf8').split('<script>')[1].split('let device=')[0];
const {parseVdc,packProfile,unpackProfile,nativeRow,estimatePad}=new Function(codec+';return {parseVdc,packProfile,unpackProfile,nativeRow,estimatePad}')();
function section(hz,width,db,rate){
 const w=2*Math.PI*hz/rate,s=Math.sin(w),A=10**(db/40);
 const alpha=s*Math.sinh(Math.LN2*width*w/(2*s)),k=2*Math.cos(w);
 return [1+alpha*A,-k,1-alpha*A,k,alpha/A-1].map(x=>x/(1+alpha/A));
}
function profile(bands){
 return [44100,48000].map(rate=>'SR_'+rate+':'+bands.flatMap(b=>section(...b,rate)).join(',')).join('\n');
}
const bands=[20,62,125,250,500,1000,2000,4000,8000,16000].map((hz,i)=>[hz,.6,i%2?3:-4]);
const peaks=parseVdc(profile(bands));
assert.equal(peaks.length,10);
peaks.forEach((p,i)=>{
 const [hz,width,db]=bands[i];
 assert.equal(p.hz,hz);assert.equal(p.gain,db*256);
 const ref=section(hz,width,db,48000);
 const row=nativeRow(p,48000);
 row.forEach((x,k)=>assert(Math.abs(x/2**28-ref[k])<.002));
 for(const rate of [44100,48000,88200,96000,176400,192000,352800,384000]){
  const [,,,a,b]=nativeRow(p,rate);
  assert(Math.abs(b)<2**28&&Math.abs(a)<2**28-b);
 }
});
const name='?? test.vdc';
assert.deepEqual(unpackProfile(packProfile(name,peaks,6)),{name,peaks});
assert.throws(()=>packProfile('a'.repeat(57),peaks,6));
assert(estimatePad(peaks)>=3);
assert.deepEqual(parseVdc(profile([[200,.7,0]])),[]);
assert.throws(()=>parseVdc(profile([...bands,bands[0]])));
assert.throws(()=>parseVdc(profile([[200,.7,19]])));
assert.throws(()=>parseVdc('SR_44100:1,0,0,0,1\nSR_48000:1,0,0,0,0'));
assert.throws(()=>parseVdc('SR_44100:0.5,0,0,0,0\nSR_48000:0.5,0,0,0,0'));
assert.throws(()=>parseVdc(profile([[200,.7,4]]).split('\n')[0]+'\n'+profile([[220,.7,4]]).split('\n')[1]));
console.log("PASS 10 octave-bandwidth peaks, 8 rates, metadata, invalid filters and flat preset");
