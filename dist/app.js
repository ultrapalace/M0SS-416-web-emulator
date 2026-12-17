import {drawLegend} from './newstroke.js';
import {binaryBar,isPresetMode,paintPanel,showPresetCancel} from './panel-display.js';
import {model} from './instrument.js';

const $=id=>document.getElementById(id), panel=$('panel'), art=$('panel-art');
// Keep browser editing and callout gestures off the instrument surface.
for(const type of ['contextmenu','selectstart','dragstart']){
 document.querySelector('main').addEventListener(type,event=>event.preventDefault());
}
drawLegend($('wordmark'),{x:1,y:26,text:'M0SS-416',size:24,anchor:'start'});
const ALT=model.alt, ENCODER=model.encoder, PRESETS=model.slots;
const matrixRows=model.routes?.rows??[], matrixColumns=model.routes?.cols??[];
const controls={},leds=[];
function svg(tag,attrs,content){
 const element=document.createElementNS('http://www.w3.org/2000/svg',tag);
 for(const [key,value] of Object.entries(attrs))element.setAttribute(key,value);
 if(content)element.textContent=content;
 art.append(element);
}
function label(x,y,text,size=15,anchor='middle',style='',rotation=0){
 const path=drawLegend(art,{x,y,text,size:size*.76,anchor,style});
 if(rotation)path.setAttribute('transform',`rotate(${rotation},${x},${y}) `+path.getAttribute('transform'));
}
function position(element,x,y){
 element.style.left=(x-30)/500*100+'%';
 element.style.top=(y-26)/878*100+'%';
 panel.append(element);
}
for(const [x1,y1,x2,y2] of model.frameLines)svg('path',{class:'wire',d:`M${x1} ${y1}L${x2} ${y2}`});
for(const [x,y,text,rotation] of model.headings)label(x,y,text,18,'middle','',rotation);

function buttonLegend(id,x,y,name,alternate){
 const side=model.id===309&&model.sideLabels.includes(id);
 const matrixRow=matrixRows.includes(id);
 const curve=model.id===416&&(id===10||id===4);
 if(side){
  if(alternate)label(x+22,y+5,alternate,15,'start');
  if(id===4)label(x,y-20,'LFO',17);
 }else if(matrixRow||curve){
  label(x-23,y+5,name,16,'end');
  if(alternate)label(curve?x-4:x,y+(id===10?-19:25),alternate,curve?11:12,'middle','secondary');
 }else if(model.id===309&&[3,15,27,21,6,18,0,26].includes(id)){
  label(x+23,y+6,name,17,'start');
  label(x,y+24,alternate,12,'middle','secondary');
 }else{
  const size=name.length>7?14:17;
  label(x,y-17,name,size);
  if(alternate)label(x,y+25,alternate,13,'middle','secondary');
 }
}
for(const [id,x,y,name,alternate] of model.buttons){
 buttonLegend(id,x,y,name,alternate);
 const button=document.createElement('button');
 button.className='hardware-button';
 button.dataset.button=id;
 button.title=name+(alternate?' · ALT '+alternate:'')+(matrixRows.includes(id)?' · Matrix source':'');
 button.setAttribute('aria-label',button.title);
 if(id===ALT||matrixRows.includes(id))button.setAttribute('aria-pressed','false');
 button.innerHTML='<span class="switch"></span>';
 position(button,x,y);
 controls[id]=button;
}
function addLED(index,x,y,name,number,placement){
 const led=document.createElement('span');
 led.className='led';
 led.dataset.led=index;
 if(number!==undefined){
  if(placement==='below'||placement==='above'){
   label(x,y+(placement==='below'?29:-17),String(number),18);
  }else{
   led.classList.add('led-index');
   led.textContent=number;
  }
 }
 position(led,x,y);
 leds[index]=led;
 if(name){
  if(placement==='above')label(x,y-23,name,16);
  else label(x+20,y+5,name,15,'start');
 }
 return led;
}
for(const args of model.leds)addLED(...args);
if(model.routes){
 const {cols,rows,sources,names,pixels,xs,ys}=model.routes;
 pixels.forEach((row,r)=>row.forEach((pixel,c)=>{
  addLED(pixel,xs[c],ys[r]).classList.add('matrix-led');
  const button=document.createElement('button');
  button.className='matrix-control';
  button.title=sources[r]+' to '+names[c];
  button.setAttribute('aria-label',button.title);
  position(button,xs[c],ys[r]);
  button.onclick=()=>selectRoute(rows[r],cols[c]);
 }));
}
const knob=document.createElement('div');
knob.id='encoder';knob.className='encoder';knob.tabIndex=0;knob.role='slider';
knob.setAttribute('aria-label','Panel encoder. Press or press and turn.');
knob.setAttribute('aria-orientation','vertical');
knob.setAttribute('aria-valuemin','0');
knob.setAttribute('aria-valuemax','100');
knob.setAttribute('aria-valuenow','0');
knob.innerHTML='<span class="knob-marker"></span>';
position(knob,...model.knob);
panel.style.setProperty('--encoder-x',knob.style.left);
panel.style.setProperty('--encoder-y',knob.style.top);
const turnTab=$('turn-tab');
let ctx,node,gain,startPromise,state,active=false,engineReady=false,angle=-115;
const heldKeys=new Map(),heldButtons=new Set(),latched=new Set();
let altTarget=null;
const flashKey='moss-'+model.id+'-presets-v1';
function formatPreset(slot){
 return 'slot '+String(slot).padStart(2,'0');
}
function toast(t){$('toast').textContent=t;$('toast').classList.add('show');clearTimeout(toast.timer);toast.timer=setTimeout(()=>$('toast').classList.remove('show'),3500);}
async function flashRead(){try{const s=localStorage.getItem(flashKey);if(s)return Uint8Array.from(atob(s),c=>c.charCodeAt(0));}catch(e){toast('Preset storage is unavailable in this browser.');}return null;}
function flashWrite(bytes){try{let s='';for(let i=0;i<bytes.length;i+=8192)s+=String.fromCharCode(...bytes.subarray(i,i+8192));localStorage.setItem(flashKey,btoa(s));}catch(e){$('saved-status').textContent='STORAGE UNAVAILABLE';}}
let resumePromise;
function powerUI(){active=engineReady&&ctx?.state==='running';$('power').classList.toggle('on',active);$('power-label').textContent=active?'Audio on':'Enable audio';$('engine-status').textContent=active?'ENGINE RUNNING':'AUDIO OFF';}
function requestPlaybackAudioSession(forceCycle=false){
 try{
  if(!navigator.audioSession)return;
  if(forceCycle){
   navigator.audioSession.type='ambient';
   setTimeout(()=>{try{navigator.audioSession.type='playback';}catch{}},0);
  }else navigator.audioSession.type='playback';
 }catch{}
}
function unlockIOSAudio(context){
 const oscillator=context.createOscillator(),unlockGain=context.createGain();
 oscillator.frequency.value=20;unlockGain.gain.value=0.00001;
 oscillator.connect(unlockGain).connect(context.destination);
 oscillator.start();oscillator.stop(context.currentTime+0.05);
}
function resumeAudio(context){
 if(context.state==='running')return Promise.resolve();
 if(resumePromise)return resumePromise;
 resumePromise=new Promise((resolve,reject)=>{
  const gestures=['pointerdown','pointerup','touchend','keydown','click'];
  const options={capture:true,passive:true};
  let settled=false;
  const finish=error=>{
   if(settled)return;
   settled=true;
   clearTimeout(timer);
   for(const type of gestures)window.removeEventListener(type,tryResume,options);
   context.removeEventListener('statechange',checkState);
   if(error)reject(error);
   else resolve();
  };
  const checkState=()=>{
   if(context.state==='running')finish();
   else if(context.state==='closed')finish(new Error('Audio was interrupted. Tap Enable audio to retry.'));
  };
  const tryResume=event=>{
   if(settled||(event&&!event.isTrusted))return;
   if(context.state==='running'||context.state==='closed'){checkState();return;}
   // Touch pointerdown is too early to unlock audio. Retry within the trusted release.
   if(navigator.userActivation?.isActive===false)return;
   requestPlaybackAudioSession();
   try{
    unlockIOSAudio(context);
    context.resume().then(checkState,checkState);
   }catch(error){finish(error);}
  };
  const timer=setTimeout(()=>finish(new Error('Audio could not start. Tap Enable audio to retry.')),8000);
  for(const type of gestures)window.addEventListener(type,tryResume,options);
  context.addEventListener('statechange',checkState);
  tryResume();
 }).finally(()=>{resumePromise=null;});
 return resumePromise;
}
async function start(){
 if(engineReady){
  try{await resumeAudio(ctx);powerUI();}
  catch(error){powerUI();toast(error.message);throw error;}
  return;
 }
 if(startPromise)return startPromise;
 requestPlaybackAudioSession();
 $('power-label').textContent='Starting…';
 startPromise=(async()=>{
  const AudioContext=window.AudioContext||window.webkitAudioContext;
  try{ctx=new AudioContext({sampleRate:model.rate,latencyHint:'interactive'});}
  catch(error){if(error.name!=='NotSupportedError')throw error;ctx=new AudioContext({latencyHint:'interactive'});}
  await resumeAudio(ctx);
  $('sample-rate').textContent=(model.rate/1000)+' kHz DSP / STEREO';
  const [wasm,flash]=await Promise.all([fetch('engine/moss.wasm').then(r=>{if(!r.ok)throw new Error('Could not load firmware.');return r.arrayBuffer();}),flashRead()]);
  await ctx.audioWorklet.addModule('engine/worklet.js');
  node=new AudioWorkletNode(ctx,'moss-firmware',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{wasm,flash,ledCount:model.ledCount}});
  gain=ctx.createGain();gain.gain.value=+$('monitor-volume').value/100*.5;node.connect(gain).connect(ctx.destination);
  await new Promise((resolve,reject)=>{const timer=setTimeout(()=>reject(new Error('Audio engine startup timed out.')),20000);node.port.onmessage=({data:e})=>{if(e.type==='ready'){clearTimeout(timer);resolve();}else if(e.type==='error'){clearTimeout(timer);reject(new Error(e.message));toast(e.message);}else if(e.type==='state'){state=e;render(e);}else if(e.type==='wave')drawScope(e.samples);else if(e.type==='flash')flashWrite(e.bytes);else if(e.type==='load-result')toast(e.loaded?'Loaded '+formatPreset(e.slot):'This slot is empty.');else if(e.type==='save-result')toast(e.saved?'Saved '+formatPreset(e.slot):'Preset could not be saved.');};node.onprocessorerror=()=>{clearTimeout(timer);reject(new Error('Audio processor stopped.'));toast('Audio processor stopped. Reload to restart.');};});
  await resumeAudio(ctx);
  engineReady=true;
  ctx.onstatechange=()=>{powerUI();if(ctx.state==='interrupted'||ctx.state==='suspended')$('param-help').textContent='Tap Enable audio to resume sound.';};
  powerUI();$('param-help').textContent='Press a panel control, then turn the encoder.';
 })();
 try{await startPromise;}catch(e){engineReady=false;node?.disconnect();node=null;ctx?.close().catch(()=>{});ctx=null;startPromise=null;powerUI();toast(e.message);throw e;}
}
function send(e){if(engineReady&&ctx?.state==='running'){node.port.postMessage(e);return Promise.resolve();}return start().then(()=>node.port.postMessage(e)).catch(()=>{});}
$('power').onclick=async()=>{try{if(active){releaseAll();await ctx.suspend();powerUI();drawScope();}else await start();}catch{}};
$('monitor-volume').oninput=e=>{if(gain)gain.gain.setTargetAtTime(+e.target.value/100*.5,ctx.currentTime,.01);};
function buttonDown(id){
 if(heldButtons.has(id))return;
 heldButtons.add(id);
 (id===ENCODER?knob:controls[id])?.classList.add('pressed');
 if(id!==ALT&&latched.has(ALT))altTarget=id;
 send({type:'button',n:id,down:true});
}
function buttonUp(id){
 if(!heldButtons.delete(id))return;
 (id===ENCODER?knob:controls[id])?.classList.remove('pressed');
 send({type:'button',n:id,down:false});
 if(altTarget===id&&latched.has(ALT))latch(ALT,false);
}
function latch(id,on){
 controls[id].classList.toggle('alt-on',on);
 controls[id].setAttribute('aria-pressed',String(on));
 if(on){latched.add(id);buttonDown(id);}
 else{altTarget=null;latched.delete(id);buttonUp(id);}
}
function selectRoute(row,column){
 if(state?.mode&&state.mode!==3)return;
 if(latched.has(ALT))latch(ALT,false);
 buttonDown(row);buttonUp(row);
 buttonDown(column);buttonUp(column);
}
for(const [idString,button] of Object.entries(controls)){
 const id=+idString;
 button.onpointerdown=event=>{
  if(event.button!==0)return;
  event.preventDefault();
  button.setPointerCapture(event.pointerId);
  if(id===ALT){
   const wasLatched=latched.has(id);
   if(!wasLatched)for(const other of [...latched])latch(other,false);
   latch(id,!wasLatched);
   return;
  }
  buttonDown(id);
 };
 button.onpointerup=button.onpointercancel=button.onlostpointercapture=()=>{if(!latched.has(id))buttonUp(id);};
 button.onkeydown=event=>{
  if(![' ','Enter'].includes(event.key)||event.repeat)return;
  event.preventDefault();
  if(id===ALT){
   for(const other of [...latched])if(other!==ALT)latch(other,false);
   latch(ALT,!latched.has(ALT));
  }else buttonDown(id);
 };
 button.onkeyup=event=>{
  if([' ','Enter'].includes(event.key)){event.preventDefault();if(!latched.has(id))buttonUp(id);}
 };
}
let encoderGesture=null;
const DRAG_THRESHOLD=5;
const PIXELS_PER_TURN=6;
function moveEncoder(event){
 const gesture=encoderGesture;
 if(gesture?.pointerId!==event.pointerId)return;
 if(!gesture.moved&&Math.hypot(event.clientX-gesture.startX,event.clientY-gesture.startY)<DRAG_THRESHOLD)return;
 gesture.moved=true;
 gesture.surface.classList.add('turning');
 const steps=Math.trunc((gesture.lastY-event.clientY)/PIXELS_PER_TURN);
 if(!steps)return;
 for(let i=0;i<Math.min(8,Math.abs(steps));i++)turn(steps>0);
 gesture.lastY-=steps*PIXELS_PER_TURN;
}
function finishEncoder(event){
 const gesture=encoderGesture;
 if(gesture?.pointerId!==event.pointerId)return;
 const released=event.type==='pointerup';
 if(released)moveEncoder(event);
 encoderGesture=null;
 gesture.surface.classList.remove('turning');
 if(gesture.surface!==knob)return;
 if(gesture.deferPress){
  knob.classList.remove('pressed');
  if(!released||gesture.moved)return;
  buttonDown(ENCODER);
 }
 buttonUp(ENCODER);
}
for(const surface of [knob,turnTab]){
 surface.onpointerdown=event=>{
  if(encoderGesture||heldButtons.has(ENCODER)||event.button!==0)return;
  event.preventDefault();
  if(event.pointerType==='mouse')surface.focus({preventScroll:true});
  surface.setPointerCapture(event.pointerId);
  // In preset modes, only a stationary tap can confirm.
  const deferPress=surface===knob&&isPresetMode(state);
  encoderGesture={surface,pointerId:event.pointerId,startX:event.clientX,startY:event.clientY,lastY:event.clientY,deferPress,moved:false};
  if(deferPress)knob.classList.add('pressed');
  else if(surface===knob)buttonDown(ENCODER);
 };
 surface.onpointermove=moveEncoder;
 surface.onpointerup=surface.onpointercancel=surface.onlostpointercapture=finishEncoder;
 surface.addEventListener('wheel',event=>{
  if(!event.deltaY)return;
  event.preventDefault();
  turn(event.deltaY<0);
 },{passive:false});
 surface.onkeydown=event=>{
  if(['ArrowUp','ArrowRight','ArrowDown','ArrowLeft'].includes(event.key)){
   event.preventDefault();
   turn(['ArrowUp','ArrowRight'].includes(event.key));
  }else if([' ','Enter'].includes(event.key)){
   event.preventDefault();
   if(surface===knob&&!encoderGesture&&!event.repeat)buttonDown(ENCODER);
  }
 };
}
knob.onkeyup=event=>{
 if([' ','Enter'].includes(event.key)){event.preventDefault();if(!encoderGesture)buttonUp(ENCODER);}
};
knob.onblur=()=>{if(!encoderGesture)buttonUp(ENCODER);};
function turn(up){
 if(latched.has(ALT))latch(ALT,false);
 angle+=up?9:-9;
 knob.style.setProperty('--angle',angle+'deg');
 send({type:'turn',up});
}
$('decrease').onclick=()=>turn(false);
$('increase').onclick=()=>turn(true);
function displayedValue(s){
 const options=model.choices[s.selected];
 if(options)return options[Math.round(s.value)]??s.value;
 if(model.id===416){
  if(s.selected===8)return s.value+1;
  if(s.selected===-4)return s.value||'OMNI';
  return s.value;
 }
 if(s.selected===100)return s.value||'OMNI';
 if(s.selected===71)return (s.value/44.1).toFixed(1)+' ms';
 if(s.selected===24)return s.value.toFixed(2)+' Hz';
 if([16,17,63,65,66,70].includes(s.selected))return Math.round(s.value);
 if(s.selected===10||s.selected===69)return s.value.toFixed(2);
 return +(s.value*100).toFixed(1)+'%';
}
function render(s){
 showPresetCancel(s);
 const toggle=s.mode===0&&model.choices[s.selected]?.length===2;
 const numericRows=model.leds.filter(([,x,y])=>y===806||y===870).map(([i])=>i);
 paintPanel(leds,s,{
  isAnalog:()=>false,
  overlay:i=>toggle&&numericRows.includes(i)?i===42||i===41||(i===40&&s.value===1):undefined,
 });
 const modes=['','BROWSE · TURN TO LOAD','SAVE · TURN, THEN PRESS','MIDI LEARN'];
 $('selected-hint').textContent=(modes[s.mode]||'')+''||(latched.has(ALT)?'ALT':'');
 const name=model.names[s.selected];
 if(name){
  const shown=displayedValue(s);
  const title=model.id===416&&s.selected>=19?'OP '+(s.op+1)+' · '+name:name;
  $('param-name').textContent=title;
  $('param-value').textContent=shown;
  $('param-help').textContent=s.selected===-3?'Scale files are read from the instrument’s SD card.':model.choices[s.selected]?'Press the control to cycle its options.':'Turn the encoder to adjust.';
  const percent=Math.min(100,Math.max(0,(s.value-s.min)/(s.max-s.min||1)*100));
  $('param-fill').style.width=percent+'%';
  for(const surface of [knob,turnTab]){
   surface.setAttribute('aria-valuenow',Math.round(percent));
   surface.setAttribute('aria-valuetext',title+' '+shown);
  }
 }else if(s.patch){
  $('param-name').textContent=s.patch;
  $('param-value').textContent='OP '+(s.op+1);
  $('param-help').textContent='Select a parameter to edit this voice.';
 }
 if($('patch-name')){
  $('patch-name').textContent=s.patch;
  $('active-operator').textContent='OP '+(s.op+1);
  if(s.builtin!==render.lastBuiltin){$('library').value=s.builtin;render.lastBuiltin=s.builtin;}
 }
 if(render.lastSlot!==s.slot){if(s.slot>=0)$('preset').value=s.slot;render.lastSlot=s.slot;}
}
function drawScope(samples){
 const canvas=$('scope'),c=canvas.getContext('2d'),w=canvas.width,h=canvas.height;
 c.clearRect(0,0,w,h);
 c.strokeStyle=samples?'#d1e4aa':'#3c413c';
 c.lineWidth=samples?2:1;
 c.beginPath();
 if(samples){
  for(let i=0;i<samples.length;i++){
   const x=i/(samples.length-1)*w,y=h/2-samples[i]*h*.4;
   if(i)c.lineTo(x,y);else c.moveTo(x,y);
  }
 }else{c.moveTo(0,h/2);c.lineTo(w,h/2);}
 c.stroke();
}
drawScope();
let octave=3;const pitches=[0,2,4,5,7,9,11,12],letters=['a','w','s','e','d','f','t','g','y','h','u','j','k'];const keyEls={};
for(let i=0;i<8;i++){const semitone=pitches[i],b=document.createElement('button');b.className='key white';b.dataset.semitone=semitone;b.setAttribute('aria-label',['C','D','E','F','G','A','B','C'][i]+' key');b.innerHTML=`<span data-note=${['C','D','E','F','G','A','B','C'][i]}>${letters[semitone].toUpperCase()}</span>`;$('keyboard').append(b);keyEls[semitone]=b;}
for(const [semi,white]of [[1,1],[3,2],[6,4],[8,5],[10,6]]){const b=document.createElement('button');b.className='key black';b.style.left=(white/8*100)+'%';b.dataset.semitone=semi;b.setAttribute('aria-label',['C sharp','','D sharp','','','F sharp','','G sharp','','A sharp'][semi-1]+' key');b.innerHTML=`<span data-note=${['C♯','','D♯','','','F♯','','G♯','','A♯'][semi-1]}>${letters[semi].toUpperCase()}</span>`;$('keyboard').append(b);keyEls[semi]=b;}
const noteNames=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'];
function noteOn(semi,id){if(heldKeys.has(id))return;const pitch=(octave+1)*12+semi;heldKeys.set(id,{pitch,semi});keyEls[semi]?.classList.add('active');$('note-name').textContent=noteNames[pitch%12]+(Math.floor(pitch/12)-1);send({type:'play',down:true,pitch});}
function noteOff(id){const held=heldKeys.get(id);if(!held)return;heldKeys.delete(id);if(![...heldKeys.values()].some(n=>n.semi===held.semi))keyEls[held.semi]?.classList.remove('active');send({type:'play',down:false,pitch:held.pitch});if(!heldKeys.size)$('note-name').textContent='—';}
for(const [semi,b]of Object.entries(keyEls)){b.onpointerdown=e=>{if(e.button!==0)return;e.preventDefault();b.setPointerCapture(e.pointerId);noteOn(+semi,'p'+e.pointerId);};b.onpointerup=b.onpointercancel=e=>noteOff('p'+e.pointerId);}
function releaseAll(){
 encoderGesture=null;
 knob.classList.remove('pressed','turning');
 turnTab.classList.remove('turning');
 for(const id of [...heldKeys.keys()])noteOff(id);
 for(const id of [...latched])latch(id,false);
 for(const id of [...heldButtons])buttonUp(id);
 if(startPromise){
  send({type:'button',n:ENCODER,down:false});
  send({type:'panic'});
 }
}
$('preset-cancel').onclick=()=>{
 if(latched.has(ALT))latch(ALT,false);
 buttonDown(ALT);
 buttonUp(ALT);
};
$('panic').onclick=()=>{releaseAll();toast('All notes off');};
$('oct-down').onclick=()=>{releaseAll();octave=Math.max(0,octave-1);$('oct-label').textContent='OCT '+octave;};$('oct-up').onclick=()=>{releaseAll();octave=Math.min(7,octave+1);$('oct-label').textContent='OCT '+octave;};
window.addEventListener('keydown',e=>{if($('guide-dialog').open||['INPUT','SELECT','TEXTAREA'].includes(e.target.tagName))return;if(e.key==='Escape'){releaseAll();return;}if(e.key==='Alt'){e.preventDefault();if(!e.repeat)buttonDown(ALT);return;}const semi=letters.indexOf(e.key.toLowerCase());if(semi>=0&&!e.repeat&&!e.ctrlKey&&!e.metaKey&&!e.altKey){e.preventDefault();noteOn(semi,'k'+e.key.toLowerCase());}});
window.addEventListener('keyup',e=>{if(e.key==='Alt'&&!latched.has(ALT))buttonUp(ALT);noteOff('k'+e.key.toLowerCase());});window.addEventListener('blur',releaseAll);document.addEventListener('visibilitychange',()=>{if(document.hidden)releaseAll();else if(ctx){requestPlaybackAudioSession(true);powerUI();}});window.addEventListener('pageshow',()=>{if(ctx)requestPlaybackAudioSession(true);});
for(let i=0;i<PRESETS;i++){
 const option=document.createElement('option');
 option.value=i;
 option.textContent=model.id===309
  ? 'Bank '+String(Math.floor(i/11)+1).padStart(2,'0')+' · Slot '+String(i%11+1).padStart(2,'0')
  : 'User slot '+String(i).padStart(2,'0');
 $('preset').append(option);
}
if(model.id===416){
 const {banks}=await import('./bank-names.js');
 for(const [index,bank] of banks.entries()){
  const group=document.createElement('optgroup');
  group.label=bank.name;
  for(const [program,name] of bank.voices.entries()){
   const option=new Option(String(program+1).padStart(2,'0')+' · '+name,index*32+program);
   group.append(option);
  }
  $('library').append(group);
 }
 $('library').onchange=()=>send({type:'builtin',index:+$('library').value});
}
$('save').onclick=()=>send({type:'save',slot:+$('preset').value});
$('load').onclick=()=>send({type:'load',slot:+$('preset').value});
$('midi').onclick=async()=>{if(!navigator.requestMIDIAccess){toast('Web MIDI is unavailable here. Use the on-screen keys, or try Chrome on desktop.');return;}try{await start();const access=await navigator.requestMIDIAccess({sysex:false});const connect=()=>{for(const input of access.inputs.values())input.onmidimessage=e=>{const data=[...e.data];if(data.length<3)data.push(0);send({type:'midi',data:data.slice(0,3)});};$('midi-status').textContent=access.inputs.size?`${access.inputs.size} MIDI INPUT${access.inputs.size>1?'S':''} · CH ${state?.channel||'OMNI'}`:'NO MIDI INPUT FOUND';};access.onstatechange=connect;connect();$('midi').textContent='MIDI connected';}catch(e){toast('MIDI could not connect: '+e.message);}};
$('guide').onclick=()=>{releaseAll();$('guide-dialog').showModal();};$('close-guide').onclick=$('start-playing').onclick=()=>$('guide-dialog').close();
