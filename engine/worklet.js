import createMoss from './moss.js';

class MossProcessor extends AudioWorkletProcessor {
 constructor({processorOptions:{wasm,flash,ledCount}}){
  super();
  this.pending=[];
  this.counter=0;
  this.ledCount=ledCount;
  this.inputOffset=128;
  this.fraction=0;
  this.port.onmessage=({data})=>{
   if(this.engine)this.event(data);
   else this.pending.push(data);
  };
  createMoss({locateFile:path=>path,wasmBinary:wasm,print:()=>{},printErr:()=>{}}).then(engine=>{
   if(flash?.length){
    const offset=engine._web_import_buffer(flash.length);
    if(offset){engine.HEAPU8.set(flash,offset);engine._web_restore();}
   }
   engine._web_init();
   this.ratio=engine._web_rate()/sampleRate;
   this.revision=engine._web_get_revision();
   this.engine=engine;
   for(const e of this.pending)this.event(e);
   this.pending=[];
   this.snapshot();
   this.port.postMessage({type:'ready'});
  }).catch(error=>this.port.postMessage({type:'error',message:String(error)}));
 }
 event(e){
  const m=this.engine;
  switch(e.type){
   case 'button':{
    if(e.n===25)this.altHeld=e.down;
    const mode=m._web_mode();
    if(e.down&&e.n!==25&&e.n!==29){
     const toggles=this.altHeld?{23:40}:{9:10,21:15,6:36};
     this.displayToggle=mode===0?toggles[e.n]:undefined;
    }
    if(e.n===29&&e.down&&mode===1){
     // User and factory browsers load while turning. Confirm closes the browser.
     m._web_button(25,1);
     m._web_button(25,0);
    }else{
     m._web_button(e.n,+e.down);
     if(e.n===29&&e.down&&mode===2&&m._web_mode()===0){
      const slot=m._web_slot();
      this.port.postMessage({type:'save-result',slot,saved:slot>=0});
     }
    }
    break;
   }
   case 'turn':this.displayToggle=undefined;m._web_turn(+e.up);break;
   case 'midi':m._web_midi(e.data[0],e.data[1]??0,e.data[2]??0);break;
   case 'play':m._web_play(+e.down,e.pitch,e.down?100:0);break;
   case 'panic':m._web_panic();break;
   case 'load':this.displayToggle=undefined;this.port.postMessage({type:'load-result',slot:e.slot,loaded:m._web_load(e.slot)});break;
   case 'save':this.port.postMessage({type:'save-result',slot:e.slot,saved:m._web_save(e.slot)});break;
   case 'builtin':this.displayToggle=undefined;m._web_builtin(e.index);break;
  }
  this.persist();
  this.snapshot();
 }
 persist(){
  const m=this.engine;
  if(this.revision===m._web_get_revision())return;
  this.revision=m._web_get_revision();
  const offset=m._web_snapshot(),size=m._web_snapshot_size();
  const bytes=m.HEAPU8.slice(offset,offset+size);
  this.port.postMessage({type:'flash',bytes},[bytes.buffer]);
 }
 snapshot(){
  const m=this.engine;
  m._web_refresh_leds();
  const selected=m._web_mode()===0?(this.displayToggle??m._web_selected()):m._web_selected();
  const offset=m._web_leds_raw();
  this.port.postMessage({
   type:'state',leds:m.HEAPU8.slice(offset,offset+3*this.ledCount),
   selected,value:m._web_value(selected),min:m._web_min(selected),max:m._web_max(selected),
   mode:m._web_mode(),op:m._web_operator(),slot:m._web_slot(),channel:m._web_channel(),
   patch:m.UTF8ToString(m._web_patch_name()),builtin:m._web_builtin_index(),
  });
 }
 next(){
  if(this.inputOffset===128){
   const offset=this.engine._web_audio()/4;
   this.block=this.engine.HEAPF32.subarray(offset,offset+256);
   this.inputOffset=0;
  }
  const offset=2*this.inputOffset++;
  this.nextL=this.block[offset];
  this.nextR=this.block[offset+1];
 }
 process(inputs,outputs){
  if(!this.engine||!outputs[0]?.length)return true;
  const [left,right]=outputs[0];
  if(this.ratio===1&&left.length===128){
   const offset=this.engine._web_audio()/4;
   const data=this.engine.HEAPF32;
   for(let i=0;i<128;i++){left[i]=data[offset+2*i];if(right)right[i]=data[offset+2*i+1];}
  }else{
   if(this.previousL===undefined){this.next();this.previousL=this.nextL;this.previousR=this.nextR;this.next();}
   for(let i=0;i<left.length;i++){
    left[i]=this.previousL+(this.nextL-this.previousL)*this.fraction;
    if(right)right[i]=this.previousR+(this.nextR-this.previousR)*this.fraction;
    this.fraction+=this.ratio;
    while(this.fraction>=1){
     this.fraction-=1;
     this.previousL=this.nextL;this.previousR=this.nextR;this.next();
    }
   }
  }
  if(++this.counter%16===0){
   this.snapshot();
   this.port.postMessage({type:'wave',samples:left});
   this.persist();
  }
  return true;
 }
}
registerProcessor('moss-firmware',MossProcessor);
