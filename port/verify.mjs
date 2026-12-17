import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import create from '../dist/engine/moss.js';

const binary=await readFile(new URL('../dist/engine/moss.wasm',import.meta.url));
const newEngine=()=>create({wasmBinary:binary});
const engine=await newEngine();
engine._web_init();
const rate=engine._web_rate();
const is309=rate===44100;
const alt=is309?17:25;
const press=n=>{engine._web_button(n,1);engine._web_button(n,0);};
function render(blocks){
 let peak=0;
 for(let i=0;i<blocks;i++){
  const offset=engine._web_audio()/4;
  for(const sample of engine.HEAPF32.subarray(offset,offset+256)){
   assert(Number.isFinite(sample));
   assert(Math.abs(sample)<=1);
   peak=Math.max(Math.abs(sample),peak);
  }
 }
 return peak;
}
if(is309){
 press(11);
 assert.equal(engine._web_selected(),9);
 engine._web_turn(0);
 assert(engine._web_value(9)<1);
 press(23);press(7);
 assert.equal(engine._web_selected(),28);
}else{
 const names=new Set();
 for(let i=0;i<192;i++){
  assert.equal(engine._web_builtin(i),1,'Factory voice '+i);
  names.add(engine.UTF8ToString(engine._web_patch_name()));
 }
 assert(names.size>100,'The six banks contain distinct named voices');
 assert(engine._web_builtin(0));
 press(13);
 assert.equal(engine._web_operator(),1);
}
engine._web_button(alt,1);
press(is309?19:13);
engine._web_button(alt,0);
const selected=is309?22:8;
assert.equal(engine._web_selected(),selected);
const value=engine._web_value(selected);
engine._web_button(29,1);
assert(render(96)>0.001,'Held encoder produces sound');
engine._web_turn(!is309&&value===31?0:1);
assert.notEqual(engine._web_value(selected),value,'The encoder turns while held after ALT selection');
assert(render(96)>0.001,'Sound continues while pressed');
engine._web_button(29,0);
engine._web_panic();
render(256);
const initial=engine._web_value(selected);
for(const pitch of [48,55,60,64,67,72,76,79,83])engine._web_play(1,pitch,100);
assert(render(120)>0.02,'The engine plays a polyphonic chord');
engine._web_refresh_leds();
const led=engine._web_leds_raw();
assert(engine.HEAPU8.subarray(led,led+(is309?42:44)*3).some(Boolean));
assert.equal(engine._web_save(0),1);
const ptr=engine._web_snapshot();
const bytes=engine.HEAPU8.slice(ptr,ptr+engine._web_snapshot_size());
assert(bytes.length>0);
const reopened=await newEngine();
const restore=reopened._web_import_buffer(bytes.length);
reopened.HEAPU8.set(bytes,restore);
reopened._web_restore();
reopened._web_init();
assert.equal(reopened._web_load(0),1);
assert(Math.abs(reopened._web_value(selected)-initial)<0.000004);
console.log(is309?'M0SS-309':'M0SS-416','polyphony, ALT hold-and-turn, LEDs and preset round-trip passed');
