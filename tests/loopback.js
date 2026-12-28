const fs=require('node:fs'),assert=require('node:assert/strict');
const script=fs.readFileSync(__dirname+'/../docs/loopback.html','utf8').split('<script>')[1].split('</script>')[0];
new Function(script);
const {match,toneBuffer}=new Function(script.slice(script.indexOf('const tones'),script.indexOf('function paint'))+';return {match,toneBuffer}')();
const pattern=[0,1,3,1,0,2,2,3,1,2,2,0,3,2,0,1];
for(const rate of [44100,48000,96000]){
 const signal=toneBuffer(rate,pattern),data=new Float32Array(Math.round(rate*3.6));
 assert.equal(match(data,rate,pattern).hits,0);
 data.set(toneBuffer(rate,pattern.map(()=>2)),Math.round(rate*.45));
 assert(match(data,rate,pattern).hits<14);
 for(let i=0;i<data.length;i++) data[i]=.0005*Math.sin(4374.2*i*i);
 assert(match(data,rate,pattern).hits<14);
 for(let j=0;j<signal.length;j++) data[Math.round(rate*.679)+j]-=.3*signal[j];
 assert.equal(match(data,rate,pattern).hits,16);
}
console.log('PASS: delayed and inverted returns, silence, steady tone and noise at 44.1/48/96 kHz');
