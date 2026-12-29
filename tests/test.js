// Node generates an isolated browser test page. No real DAC connection is used.
const fs=require("fs"),path=require("path");
const src=fs.readFileSync(path.join(__dirname,"../docs/index.html"),"utf8");
async function tests(){
 const assert=(x,msg)=>{if(!x)throw Error(msg)};
 const wait=async()=>{for(let i=0;busy&&i<500;i++)await sleep(20);assert(!busy,"Timeout")};
 try{
  const hid=!!navigator.hid;
  const offline=$("bands").querySelector('input[type=range]');
  offline.value=3;offline.dispatchEvent(new Event("input"));
  $("demo").click();await wait();
  assert(draft[0].gain===768&&draftDirty,"keep offline draft on connect");
  assert($("level").textContent==="−18","demo level");
  assert([...$("filters").children].map(b=>b.querySelector("strong").textContent).join()==="FAST-LL,FAST-PC,SLOW-LL,SLOW-PC,NON OS","PCM filter order");
  $("mode").children[1].click();
  assert(edit.mode===1&&simulation.mode===0&&$("mode").children[1].getAttribute("aria-pressed")==="true","stage Class H");
  $("discard").click();
  assert(edit.mode===0&&$("mode").children[0].getAttribute("aria-pressed")==="true","restore Class AB");
  assert($("bands").children.length===10,"ten EQ columns");
  const visibleBands=()=>[...$("bands").children].filter(el=>!el.hidden);
  const originalDraft=JSON.stringify(draft);
  $("skip").click();
  assert(visibleBands().length===6&&draft.length===10,"six DSP faders, ten stored");
  $("discard").click();
  assert(visibleBands().length===10&&JSON.stringify(draft)===originalDraft,"restore Standard draft");
  $("extended").click();
  assert(visibleBands().length===5&&$("saveEq").disabled&&!$("bankSave").disabled,"save Extended slot before Apply");
  const editFifth=gain=>{
   const el=visibleBands()[4].querySelector("input[type=range]");
   assert(!el.disabled,"fifth fader enabled");
   el.value=gain;el.dispatchEvent(new Event("input"));
  };
  editFifth(4);
  $("padEdit").value=8;$("padEdit").dispatchEvent(new Event("input"));
  assert(plot.response(12000)>3&&draft.length===5,"Extended draft plotted");
  $("bankName").value="Five";$("bankSave").click();await wait();
  const five=unpackPreset(demoBank[0]);
  assert(five.fx.skip===2&&five.fx.peqOn===1&&five.fx.headroom===8&&five.bands[4].gain===1024&&base.skip===1,"save draft without switching playback");
  $("extended").click();$("extended").click();
  assert(draft.length===5&&draft[4].gain===1024&&$("padEdit").value==="8","restore Extended draft");
  $("discard").click();
  assert(visibleBands().length===10&&JSON.stringify(draft)===originalDraft,"discard preserves original draft");
  const fader=$("bands").querySelector('input[type=range]');
  fader.value=4.5;fader.dispatchEvent(new Event("input"));
  assert(draft[0].gain===1152&&!$("saveEq").disabled,"EQ edit");
  $("saveEq").click();await wait();
  assert(peaks[0].gain===1152&&!draftDirty&&loaded,"EQ readback");
  assert(!$("status"),"duplicate status");
  const eqFile=new File(["Preamp: -5.2 dB\nFilter 1: ON LSC Fc 105 Hz Gain 5 dB Q 0.707"],"test.txt");
  await $("peqFile").onchange({target:{files:[eqFile]}});
  assert(draft[0].q===181&&draft[0].type==="LSQ"&&$("padEdit").value==="6"&&peaks[0].gain===1152,"stage PEQ");
  $("saveEq").click();await wait();
  assert(peaks[0].type==="LSQ"&&peaks[0].q===181&&!draftDirty,"demo shelf readback");
  const eqLocked=()=>{
   const controls=document.querySelectorAll(".channels input,.channels select,.channels button");
   assert([...controls].every(el=>el.disabled),"locked EQ controls");
   for(const id of ["saveEq","restoreEq","reset","sort","loadPeq","peqFile","headroom","peqOn"])
    assert($(id).disabled,"locked "+id);
   assert(!$("peqOn").checked&&!$("skipHint").textContent.includes("PEQ")&&$("fxInfo").hidden,"bypass hides PEQ guidance");
   assert(!$("ratePolicy").textContent.includes("bands")&&!$("profileInfo").textContent.includes("PEQ on"),"bypass status");
   assert(!$("export").disabled,"export available");
   assert($("peak").textContent==="0 dB"&&[20,105,1000,20000].every(hz=>plot.response(hz)===0),"flat graph and probe");
  };
  const gain=$("bands").querySelector("input[type=range]");
  assert(base.skip===1&&!gain.disabled,"Bypass effects still allows EQ");
  gain.value=7;gain.dispatchEvent(new Event("input"));
  const before=exportPeq(draft,$("padEdit").value);
  const curve=plot.response(105);
  assert(curve>3&&draftDirty,"non-flat draft");
  $("bypass").click();eqLocked();
  assert($("responseLabel").textContent==="Pure bypass preview","pending bypass");
  $("discard").click();
  assert(!gain.disabled&&plot.response(105)===curve,"discard restores graph");
  assert($("skipHint").textContent.includes("PEQ remains available")&&!$("fxInfo").hidden,"restore effects-only guidance");
  // A file read started before bypass must not replace the draft afterwards.
  const reading=$("peqFile").onchange({target:{files:[eqFile]}});
  $("bypass").click();await reading;
  $("apply").click();await wait();eqLocked();
  assert($("responseLabel").textContent==="Pure bypass active","applied bypass");
  $("reset").click();$("saveEq").click();
  assert(exportPeq(draft,$("padEdit").value)===before&&peaks[0].gain===1280,"preserve draft and saved preset");
  $("bypass").click();
  $("apply").click();await wait();
  assert(!gain.disabled&&!$("saveEq").disabled&&!$("loadPeq").disabled&&plot.response(105)===curve,"unlock after readback");
  $("restoreEq").click();
  $("independent").click();$("apply").click();await wait();
  assert(base.independent===1&&!$("dacLevel").disabled&&$("play").disabled,"independent");
  $("up").click();$("apply").click();await wait();
  assert(simulation.dacLevel===-49.5,"half dB step");
  $("independent").click();$("apply").click();await wait();
  $("up").click();$("filters").children[3].click();$("led").click();
  assert(changes().length===3,"pending");
  $("discard").click();assert(!changes().length,"discard");
  $("down").click();$("apply").click();await wait();
  assert(simulation.play===-19,"demo apply");
  $("dre").children[1].click();$("apply").click();await wait();
  assert(simulation.dre===1,"demo DRE off");
  assert($("bankSlot").options.length===32&&$("equalizer").contains($("effects")),"DSP page");
  change("preamp",8);change("preamp",9);
  await sleep(240);
  assert(simulation.preamp===9&&base.preamp===0&&live.size===1,"demo preview in RAM");
  $("discard").click();await wait();
  assert(simulation.preamp===0&&!live.size,"preview rollback");
  $("bankName").value="Bright";change("tube",42);
  $("bankSave").click();await wait();
  assert(bankNames[0]==="Bright","save "+$("message").textContent);
  window.prompt=()=>"32";$("bankCopy").click();await wait();
  $("bankName").value="Second";$("bankRename").click();await wait();
  assert(bankNames[31]==="Second"&&bankNames[0]==="Bright","copy and rename");
  $("reset").click();change("tube",15);$("bankLoad").click();await wait();
  assert(base.tube===42&&draft[0].type==="LSQ"&&base.play===-19&&base.dre===1,"recall "+$("message").textContent);
  const imported={...unpackPreset(demoBank[31]),name:"Imported"};
  const json=new File([JSON.stringify(imported)],"preset.json");
  await $("bankFile").onchange({target:{files:[json]}});await wait();
  assert(bankNames[31]==="Imported","JSON import");
  $("demo").click();
  assert(!demo&&$("apply").disabled,"closed");
  for(const k of Object.keys(fields)){
   const [,lo,hi,step]=fields[k];
   for(let v=lo;v<=hi;v+=step){
    const msg=encode(k,v);
    assert(msg.length===63&&msg[0]===1&&decode(k,new DataView(msg.buffer))===v,k);
   }
  }
  assert(encode("play",-3)[4]===253&&encode("right",-1.5)[5]===254&&encode("right",-1.5)[6]===128,"byte order");
  const dev=new EventTarget();
  let writes=0,fx=[0,0,100,0,100,0,0,60,100,70,16,1,100,6,0,0,0,0,0],profiles=[];
  let packets=0,previewWrites=0;
  const volatileBoard=[];
  let levelReads=0,dropReads=0,lateLevel=false,savedReads=0,dropSaved=0,savedWrites=0;
  let dropBank=0,staleBank=false,bankWrites=0;
  const levelTimes=[];
  const missed=new Map([[12,2]]);
  let dropReceipt=false;
  const library=Array.from({length:32},()=>new Uint8Array(192));
  let slots=[],commits=[],levels=[0,100];
  const store={2:[0,250],3:[0,244],17:[2],24:[1],25:[1],29:[0],12:[48,46,53]};
  Object.assign(dev,{collections:[{outputReports:[{reportId:75}]}],async open(){dev.opened=true},async close(){dev.opened=false},
  async sendReport(id,msg){
   assert(id===75&&msg.length===63,"report format");
   packets++;
   if(msg[0]===128&&missed.get(msg[1])){
    missed.set(msg[1],missed.get(msg[1])-1);return
   }
   if(dropReceipt&&msg[0]===128&&msg[1]===31&&msg[4]===19&&commits.length>beforePreview){
    dropReceipt=false;return
   }
   if(msg[1]===35){
    const index=msg[4],view=new DataView(msg.buffer);
    assert(view.getUint32(27,true)===previewTag&&index<5,"preview tag");
    if(msg[0]===1){
     if(index===4)levelTimes.push(performance.now());
     previewWrites++;volatileBoard[index]=msg[3];return
    }
    if(index===4){
     levelReads++;
     if(dropReads>0){dropReads--;return}
     if(lateLevel){
      lateLevel=false;
      msg[3]=12;view.setUint32(31,previewTag,true);
      setTimeout(()=>dev.dispatchEvent(Object.assign(new Event("inputreport"),{reportId:75,data:view})),500);
      return;
     }
     await sleep(35);
    }
    msg[3]=volatileBoard[index]??[store[17][0]-1,store[29][0],store[24][0],fx[0],levels[1]][index];
    view.setUint32(31,previewTag,true);
   }else if(msg[1]===30&&new DataView(msg.buffer).getUint32(27,true)===previewTag){
    if(msg[0]===1){previewWrites++;volatileBoard[5]=msg[3];return}
   }else if(msg[1]===34){
    assert(new DataView(msg.buffer).getUint32(47,true)===volumeTag,"volume tag");
    if(msg[0]===1){savedWrites++;levels[msg[4]]=msg[3];return}
    if(msg[4]===1){
     savedReads++;
     if(dropSaved>0){dropSaved--;return}
    }
    msg[3]=levels[msg[4]];
    new DataView(msg.buffer).setUint32(51,volumeTag,true);
   }else if(msg[1]===32&&msg[4]>=128){
    const v=new DataView(msg.buffer),a=library[msg[4]-128],j=msg[5];
    assert(v.getUint32(39,true)===bankTag&&j<=6,"bank protocol");
    if(msg[0]===1){
     bankWrites++;
     if(j===6)assert(v.getUint32(7,true)===bankHash(a),"bank digest");
     else a.set(msg.slice(7,39),32*j);
     return;
    }
    if(dropBank>0){dropBank--;return}
    msg.set(a.slice(32*j,32*j+32),7);v.setUint32(43,bankTag,true);
    if(staleBank){
     staleBank=false;
     const old=msg.slice(),view=new DataView(old.buffer);
     view.setUint16(57,v.getUint16(57,true)-1,true);old[7]=1;old[8]=88;
     dev.dispatchEvent(Object.assign(new Event("inputreport"),{reportId:75,data:view}));
    }
   }else if(msg[1]===31||msg[1]===32){
    const i=msg[4];
    if(msg[0]===1){
     if(msg[1]===31){
      if(i===0)delete volatileBoard[3];
      const value=new DataView(msg.buffer).getUint16(7,true);
      if(i===19)commits.push(value);
      if(i===18){
       assert((commits.at(-1)&3)===value,"mode must be saved before USB reset");
       slots[Number(fx[18]===2)]={profiles,active:fx[5],pad:fx[13]};
       const slot=slots[Number(value===2)]||{profiles:[],active:0,pad:6};
       profiles=slot.profiles;fx[5]=slot.active;fx[13]=slot.pad;
      }
      fx[i]=value;
     }else if(i<4)profiles[i]=msg.slice(7,39);
     return
    }
    if(msg[1]===31)new DataView(msg.buffer).setUint16(7,fx[i],true);else msg[3]=profiles.length;
    msg[5]=profiles.length===4?1:0;
    if(msg[1]===32)msg.set(profiles[i],7);
    if(msg[1]===31)new DataView(msg.buffer).setUint32(27,48000,true);
    msg.set([68,83,80,7],43);
   }else if(msg[0]===1){writes++;store[msg[1]]=msg.slice(3);return}
   if(msg[1]===30)msg[3]=store[30][0];
   else if(msg[1]!==22&&msg[1]<31)msg.set(store[msg[1]],3);
   if(msg[1]===30){if(volatileBoard[5]!==undefined&&new DataView(msg.buffer).getUint32(27,true)===previewTag)msg[3]=volatileBoard[5];msg[2]=3;msg[4]=2;msg[5]=3;msg.set([68,82,69,1],15)}
   const event=new Event("inputreport");Object.assign(event,{reportId:75,data:new DataView(msg.buffer)});dev.dispatchEvent(event);
  }});
  Object.defineProperty(navigator,"hid",{value:{requestDevice:async()=>[dev]}});
  window.confirm=()=>true;
  $("connect").click();await wait();
  assert(missed.get(12)===0&&device?.opened,"retry two missing version replies");
  assert($("independent").disabled,"legacy independent disabled");
  missed.set(3,1);
  assert(base.play===-12&&writes===0,"connect "+$("message").textContent);
  $("led").click();$("up").click();$("apply").click();await wait();
  assert(!missed.get(3)&&writes===2&&base.play===-11&&base.led===0&&!changes().length,"readback");
  assert($("dre").children.length===2&&$("dre").children[1].disabled,"legacy firmware");
  store[12]=[48,46,53,...Array(9).fill(0),68,82,69,1];
  store[30]=[0];
  $("refresh").click();await wait();
  $("dre").children[1].click();$("apply").click();await wait();
  assert(writes===3&&base.dre===1&&$("dreResult").textContent.includes("DAC 2 matched"),"DRE "+$("dreResult").textContent);
  assert($("bypass").disabled,"old DSP firmware");
  $("mode").children[1].click();$("filters").children[4].click();
  let promptText="";
  window.confirm=text=>{promptText=text;return true};
  $("apply").click();await wait();
  assert(base.mode===1&&store[29][0]===1&&base.filter===5&&store[17][0]===5,"amp and PCM readback");
  assert(promptText.includes("Class AB → Class H")&&promptText.includes("NON OS"),"named device confirmation");
  window.confirm=()=>true;
  store[12].push(...Array(24).fill(0),68,83,80,7);
  $("refresh").click();await wait();
  assert($("extended").disabled&&$("ratePolicy").textContent.includes("6 bands")&&!$("bypass").disabled&&$("peqOn").disabled,"DSP negotiation");
  await $("peqFile").onchange({target:{files:[eqFile]}});
  assert($("saveEq").disabled&&$("editorHint").textContent.includes("v16"),"v15 shelf guard");
  const select=$("bands").querySelector("select");
  select.value="PK";select.dispatchEvent(new Event("change"));
  assert(!$("saveEq").disabled&&draft[0].q===181,"legacy peak enabled");
  $("restoreEq").click();
  assert(!commits.length&&!profiles.length,"read settings or import wrote flash");
  assert(visibleBands().length===6,"DSP after reconnect");
  for(const i of [0,2,3,5,7,8,9])draft[i].gain=256;
  drawEditor();
  assert(visibleBands().map(el=>[...$("bands").children].indexOf(el)).join()==="0,2,3,5,7,8","skip flat filters");
  $("skip").click();
  assert(visibleBands().length===10&&draft[9].gain===256,"hidden bands preserved");
  $("discard").click();resetEditor();
  $("dre").children[0].click();$("apply").click();await wait();
  assert(commits.length===1&&base.dre===0&&$("message").textContent.includes("choice saved"),"v7 DRE save");
  $("reset").click();$("saveEq").click();await wait();
  assert(!$("peqOn").disabled&&profiles.length===4,"PEQ "+$("message").textContent);
  $("peqOn").click();change("tube",2);$("apply").click();await wait();
  assert(fx[5]===1&&fx[1]===2&&base.peqOn===1,"PEQ + tube");
  for(const [k,v] of Object.entries({bassMode:1,bass:125,analog:3,delay:1950,bassHz:90,side:0,crossHz:65,crossTime:21,tubeMix:65,headroom:8})){
    $(k).value=v;$(k).dispatchEvent(new Event("input"));
  }
  $("apply").click();await wait();
  assert(commits.length===3,"one snapshot per apply");
  assert(base.bassMode===1&&fx[7]===90&&fx[13]===8&&fx[11]===0&&fx[14]===3&&fx[4]===1950&&$("bassHz").disabled,"advanced controls");
  dev.productName="Black Pearl DSP";
  $("skip").click();
  assert($("ratePolicy").textContent.includes("Black Pearl Standard"),"new output preview");
  assert($("tube").disabled&&$("analog").disabled&&$("bass").disabled&&!$("peqOn").disabled&&!$("dre").children[0].disabled,"selective bypass");
  $("apply").click();await wait();
  assert(!device&&fx[18]===1&&$("message").textContent.includes("Black Pearl Standard"),"USB mode handoff");
  dev.productName="Black Pearl Standard";
  $("connect").click();await wait();
  assert(profileName==="Custom PEQ"&&$("profileInfo").textContent.includes("PEQ on"),"PEQ reconnect");
  assert(base.skip===1&&base.peqOn===1&&$("ratePolicy").textContent.includes("192")&&!$("extended").disabled,"rate selection");
  $("extended").click();
  assert(visibleBands().length===5,"immediate Extended layout");
  editFifth(-2);
  $("apply").click();await wait();
  assert(!device&&fx[18]===2&&$("message").textContent.includes("Black Pearl Extended"),"extended rate handoff");
  dev.productName="Black Pearl Extended";
  $("connect").click();await wait();
  assert($("extended").checked&&$("skip").checked&&$("ratePolicy").textContent.includes("384 kHz · 5 bands"),"extended readback");
  assert(visibleBands().length===5&&draftDirty&&draft[4].gain===-512,"five Extended faders retain draft through USB reconnect");
  assert(!loaded&&!base.peqOn&&$("profileInfo").textContent.includes("Extended PEQ"),"extended starts empty");
  const content=Array.from({length:10},(_,j)=>"Filter: ON PK Fc "+(200+j*100)+" Hz Gain 1 dB Q 1").join("\n");
  window.prompt=()=>"2,4,6,8,10";
  const extendedFile=new File([content],"high.txt");
  await $("peqFile").onchange({target:{files:[extendedFile]}});
  $("saveEq").click();await wait();
  assert(peaks.length===5&&peaks[0].hz===300&&peaks[4].hz===1100,"extended import "+$("message").textContent);
  $("extended").click();
  assert(visibleBands().length===bandLimit(),"preview both directions");
  if(edit.skip<base.skip)assert($("ratePolicy").textContent.includes("Black Pearl Standard")&&!$("winAudio").hidden,"Windows format warning");
  $("apply").click();await wait();$("connect").click();await wait();
  assert(profileName==="Custom PEQ"&&base.peqOn===1,"preserved standard");
  $("extended").click();
  assert(visibleBands().length===bandLimit(),"preview both directions");
  if(edit.skip<base.skip)assert($("ratePolicy").textContent.includes("Black Pearl Standard")&&!$("winAudio").hidden,"Windows format warning");
  $("apply").click();await wait();$("connect").click();await wait();
  assert(profileName==="Custom PEQ"&&peaks.length===5,"preserved extended");
  $("bypass").click();$("apply").click();await wait();
  assert(base.bypass===1&&$("tube").disabled&&$("peqOn").disabled,"bypass");
  eqLocked();
  store[12].push(0,0,0,0,86,79,76,1);
  store[12].splice(20,4,80,69,81,1);
  $("refresh").click();await wait();
  assert(hasShelves&&$("version").textContent.includes("Shelf EQ"),"shelf capability");
  eqLocked();
  assert(!$("independent").disabled&&!savedReads&&base.dacLevel===undefined,"linked mode skips hardware level");
  dropSaved=1;
  $("independent").click();$("apply").click();await wait();
  assert(savedWrites===1&&savedReads===2,"mode read retry without repeat write");
  dropSaved=1;
  assert(levels[0]===1&&$("play").disabled&&!$("dacLevel").disabled,"volume handshake");
  $("down").click();$("apply").click();await wait();
  assert(savedWrites===2&&savedReads===4,"Apply retries only the level read");
  assert(levels[1]===101&&base.dacLevel===-50.5,"hardware level verification");
  assert($("bankSave").disabled,"v17 preset guard");
  store[12].push(0,0,0,0,66,80,56,1);
  $("refresh").click();await wait();
  assert(hasBank&&!$("bankSave").disabled,"v18 capability");
  $("bypass").click();$("apply").click();await wait();
  assert(!hasPreview,"v18 must not auto-write board settings");
  $("mode").children[0].click();await sleep(100);
  assert(!previewWrites&&store[29][0]===1,"legacy preview guard");
  $("discard").click();
  store[12].splice(28,4,80,82,86,1);
  $("refresh").click();await wait();
  assert(hasPreview,"v19 preview negotiated");
  const previousWrites=writes;
  for(let j=0;j<100;j++)change("filter",j%4+1);
  change("mode",0);
  await sleep(150);
  assert(volatileBoard[0]===3&&volatileBoard[1]===0&&previewWrites===2&&writes===previousWrites,"coalesced preview only");
  $("discard").click();await wait();
  assert(volatileBoard[0]===4&&volatileBoard[1]===1&&writes===previousWrites,"volatile restore");
  change("filter",2);change("mode",0);$("apply").click();await wait();
  assert(writes===previousWrites+2&&store[17][0]===2&&store[29][0]===0&&!live.size,"explicit board save");
  assert(!hasExtendedPreview,"old preview compatibility");
  store[12].splice(32,4,76,69,68,1);
  $("refresh").click();await wait();
  assert(hasExtendedPreview,"new preview capabilities");
  dropSaved=3;
  $("refresh").click();await wait();
  assert(device?.opened&&volumeReadBlocked&&!$("refresh").disabled&&$("dacLevel").disabled&&!pending,"lost saved reads stay connected");
  dropReads=1;
  $("refresh").click();await wait();
  assert(device?.opened&&!volumeReadBlocked&&!$("dacLevel").disabled&&base.dacLevel===-50.5&&!dropReads,"recover saved and preview reads");
  const previousBankWrites=bankWrites;
  dropBank=3;$("refresh").click();await wait();
  assert(device?.opened&&bankIssue&&$("bankSave").disabled&&!$("dacLevel").disabled&&!$("refresh").disabled,"bank outage is isolated");
  dropBank=1;staleBank=true;$("refresh").click();await wait();
  assert(device?.opened&&!bankIssue&&!dropBank&&!staleBank&&!bankNames[0]&&!$("bankSave").disabled&&bankWrites===previousBankWrites,"retry bank reads and reject stale replies");
  const initialWrites=writes,initialPreview=previewWrites,initialCommits=commits.length;
  for(let i=0;i<100;i++)change("dacLevel",-40-i%19);
  change("dacLevel",-55);
  for(const k of ["led","bypass","dre"])change(k,1-base[k]);
  await sleep(200);
  assert(volatileBoard[4]===110&&levels[1]===101&&previewWrites===initialPreview+4,"coalesced level preview");
  assert(live.size===4&&writes===initialWrites&&commits.length===initialCommits,"RAM only "+JSON.stringify([...live])+" "+$("message").textContent);
  $("discard").click();await wait();
  assert(!live.size&&volatileBoard[4]===101&&volatileBoard[2]===base.led&&volatileBoard[3]===base.bypass&&volatileBoard[5]===base.dre,"restore extended preview");
  levelTimes.length=0;levelReads=0;
  for(let i=0;i<45;i++){
   change("dacLevel",-40-i%18);
   await sleep(8);
  }
  change("dacLevel",-57);await flushPreview();
  assert(levelTimes.length>1&&levelTimes.length<15&&levelTimes.slice(1).every((t,i)=>t-levelTimes[i]>=65),"paced cross-frame writes");
  assert(levelReads===1&&volatileBoard[4]===114&&live.get("dacLevel")===-57,"one final level read");
  levelTimes.length=0;levelReads=0;lateLevel=true;
  change("dacLevel",-56);await flushPreview();
  assert(device?.opened&&levelTimes.length===1&&levelReads===2&&live.get("dacLevel")===-56,"late reply ignored, retry only read");
  dropReads=2;
  change("dacLevel",-55);await flushPreview();
  assert(device?.opened&&!pending&&!previewJob&&$("message").textContent.includes("unconfirmed"),"missing level replies keep session open");
  change("dacLevel",-54);await flushPreview();
  assert(device?.opened&&live.get("dacLevel")===-54,"slider recovers");
  $("discard").click();await wait();
  assert(!live.size&&levels[1]===101&&volatileBoard[4]===101&&commits.length===initialCommits,"discard after missing reply");
  const startPackets=packets;
  for(let j=0;j<100;j++)editFifth(j%12);
  editFifth(-3);await sleep(100);
  assert(packets===startPackets,"PEQ drag must not send HID packets");
  $("bankSlot").value="12";selectSlot();$("bankName").value="Extended edit";dropBank=1;
  $("bankSave").click();await wait();
  assert(!dropBank&&bankWrites===previousBankWrites+7,"retry readback without repeating writes");
  const storedFive=unpackPreset(library[12]);
  assert(storedFive.bands.length===5&&storedFive.bands[4].gain===-768&&storedFive.fx.skip===2,"edit and save active Extended over HID");
  $("restoreEq").click();
  const beforePreview=commits.length,original=base.preamp;
  change("preamp",4);change("preamp",8);change("preamp",11);
  await sleep(360);
  assert(fx[17]===11&&base.preamp===original&&commits.length===beforePreview,"RAM changes only");
  change("preamp",13);await sleep(170);
  $("discard").click();await wait();
  assert(fx[17]===original&&!changes().length&&commits.length===beforePreview,"discard during preview");
  change("headroom",10);await sleep(230);
  assert(fx[13]!==10&&!live.size,"headroom remains explicit");
  $("discard").click();
  dropReceipt=true;
  change("preamp",7);$("apply").click();await wait();
  assert(!dropReceipt&&commits.length===beforePreview+1&&base.preamp===7&&fx[17]===7&&!live.size,"apply preview once");
  change("preamp",9);await sleep(350);
  $("refresh").click();await wait();
  assert(base.preamp===7&&fx[17]===7&&!live.size,"refresh cancels preview");
  $("bypass").click();$("apply").click();await wait();
  $("bankSlot").value="31";selectSlot();
  $("bankName").value="🎧".repeat(16);
  $("bankSave").click();await wait();
  assert(unpackPreset(library[31]).fx.skip===2,"hardware save");
  $("connect").click();$("connect").click();await wait();
  assert($("bankName").value==="🎧".repeat(16),"name on reconnect");
  const click=HTMLAnchorElement.prototype.click;
  let download;
  HTMLAnchorElement.prototype.click=function(){download=this.href};
  $("bankExport").click();await wait();
  HTMLAnchorElement.prototype.click=click;
  assert((await (await fetch(download)).json()).bands.length===5,"export JSON");
  $("bankLoad").click();await wait();
  assert(base.bypass===1&&base.dacLevel===-50.5&&peaks.length===5&&$("message").textContent.includes("Recalled"),"HID recall "+$("message").textContent);
  const standardPreset=unpackPreset(library[31]);
  standardPreset.fx.skip=0;standardPreset.fx.bypass=0;
  standardPreset.name="Effects";
  library[30]=packPreset(standardPreset);
  $("refresh").click();await wait();
  $("bankSlot").value="30";selectSlot();
  $("bankLoad").click();await wait();
  assert(!device&&fx[18]===0&&pendingRecall,"preset triggers mode switch");
  dev.productName="Black Pearl DSP";
  $("connect").click();await wait();
  assert(!pendingRecall&&!base.bypass&&!$("skip").checked&&!$("extended").checked&&visibleBands().length===6&&profileName==="Effects","resume DSP recall "+$("message").textContent);
  $("bankSlot").value="31";selectSlot();
  $("bankLoad").click();await wait();
  dev.productName="Black Pearl Extended";
  $("connect").click();await wait();
  assert(base.bypass&&$("skip").checked&&$("extended").checked&&visibleBands().length===5&&!pendingRecall,"restore bypass and Extended "+$("message").textContent);
  $("connect").click();assert(!device,"close");
  document.title="PASS demo + HID simulation + codec. Native WebHID "+hid;
 }catch(e){document.title="FAIL "+e.message}
}
fs.writeFileSync(path.join(__dirname,"smoke.html"),src.replace("</script>","("+tests.toString()+")();</script>"));

// A generated test page uses only a simulated HID service and BIN.
const simulatedStartup=String.raw`
 const updaterFixture=new EventTarget();
 Object.defineProperty(navigator,"hid",{value:updaterFixture});
 window.confirm=()=>true;
`;
async function updateBrowserTest(raw){
 try{
  const assert=(pass,label)=>{if(!pass)throw Error(label+" "+$("fwStatus").textContent)};
  const bin=Uint8Array.from(atob(raw),c=>c.charCodeAt(0)),fw=PearlFirmware;
  const rom=new EventTarget();
  const reports=[{reportId:0,items:[{reportSize:8,reportCount:512}]}];
  const mem=bin.slice();mem.set([7,77,101,108],0x3f000);
  let pos=0,end=0,reboots=0,writes=0,reset=0;
  function mock(dev,attrs){
   return Object.assign(dev,attrs,{async open(){dev.opened=true},async close(){dev.opened=false}});
  }
  mock(rom,{...fw.ROM,collections:[{inputReports:reports,outputReports:reports}],
   async sendReport(id,a){
    const d=new DataView(a.buffer),cmd=d.getUint16(4,true),n=d.getUint16(8,true);
    let result=new Uint8Array();
    if(cmd===0x110)result=new Uint8Array(44);
    if(cmd===0x120||cmd===0x122){
     pos=d.getUint32(14,true)-0x48000000;end=pos+d.getUint32(18,true);
    }
    if(cmd===0x121){
     writes++;mem.set(a.subarray(14,14+n),pos);pos+=n;result=Uint8Array.of(0);
    }
    if(cmd===0x123){result=mem.slice(pos,Math.min(pos+256,end));pos+=result.length}
    if(cmd===0x124)reboots++;
    const packet=fw.packet(cmd+256,result);
    rom.dispatchEvent(Object.assign(new Event("inputreport"),{reportId:0,data:new DataView(packet.buffer)}));
   }
  });
  const app=mock(new EventTarget(),{...fw.APP,collections:[{outputReports:[{reportId:75,items:[{reportSize:8,reportCount:63}]}]}],
   async sendReport(id,a){assert(id===75&&a[0]===1&&a[1]===255,"restart report");reset++}});
  navigator.hid.requestDevice=async opts=>[opts.filters[0].vendorId===fw.ROM.vendorId?rom:app];
  document.querySelector('[data-page="firmware"]').click();
  const file=new File([bin],"test.bin");
  $("fwFile").onchange({target:{files:[file]}});
  async function wait(id){
   for(let i=0;i<200&&$(id).disabled;i++)await sleep(10);
   assert(!$(id).disabled,"unavailable "+id);
  }
  await wait("fwEnter");$("fwEnter").click();
  await wait("fwInspect");assert(reset===1,"reset count");$("fwInspect").click();
  await wait("fwReady");assert(!writes&&$("fwInstall").disabled&&!$("fwClean").checked,"read-only check");
  assert($("fwBoard").textContent.includes("CPU verified by SHA-256")&&!$("fwExit").hidden,"alternate record");
  assert($("fwStatus").textContent.includes("already installed"),"matching CPU");
  $("fwReady").click();
  window.confirm=()=>false;
  $("fwInstall").click();await wait("fwInstall");assert(!writes,"cancel");
  window.confirm=()=>true;
  $("fwInstall").click();await wait("fwClear");
  assert(writes===497&&reboots===1&&mem.slice(0,fw.CPU).every((v,i)=>v===bin[i])&&mem[0x3f000]===7,"installation");
  assert($("fwBar").value===1,"progress");
  mem[0x393b4+19]=0;mem[0x3d001]=12;
  $("fwInspect").click();await wait("fwReady");$("fwReady").click();
  $("fwClean").click();
  assert(!$("fwReady").checked&&$("fwInstall").disabled&&!$("resetWarning").hidden,"renew consent");
  $("fwReady").click();
  assert($("resetApp").disabled,"app reload disabled during USB20 session");
  window.confirm=message=>{assert(message.includes("CLEAN INSTALL"),"explicit warning");return false};
  $("fwInstall").click();await wait("fwInstall");
  assert(writes===497&&reboots===1,"cancel clean install");
  window.confirm=()=>true;
  $("fwInstall").click();await wait("fwClear");
  assert(writes===1042&&reboots===2&&mem.slice(0x38000,0x3e000).every(v=>v===255)&&mem[0x3f000]===7,"clean install");
  assert(!$("fwClean").checked&&$("fwStatus").textContent.includes("settings cleared"),"clean install status");
  window.confirm=()=>false;$("resetApp").click();
  assert(!window.reloadCount,"cancel web app reset");
  window.confirm=()=>true;$("resetApp").click();
  assert(window.reloadCount===1&&writes===1042&&reboots===2,"app reset only");
  document.title="PASS simulated USB20 update, clean install and web app reset";
 }catch(error){document.title="FAIL "+error.message}
}
const encoded=fs.readFileSync(path.join(__dirname,"../docs/firmware/Black-Pearl-0.5-v17-dre.bin")).toString("base64");
fs.writeFileSync(path.join(__dirname,"updater-smoke.html"),src.replace("location.reload()","window.reloadCount=(window.reloadCount||0)+1").replace("<script>","<script>"+simulatedStartup).replace("</script>","("+updateBrowserTest.toString()+")("+JSON.stringify(encoded)+");</script>"));
