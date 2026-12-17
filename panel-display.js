const OFF = [43,49,42];
const AMBER = [4,3,1];

export function binaryBar(index, high) {
 return high ? index >= 6 : index <= 5;
}

export function paintPanel(leds,state,{order='rgb',isAnalog=()=>false,overlay}={}) {
 const pixels=state.leds;
 leds.forEach((led,index)=>{
  if(!led)return;
  const offset=index*3;
  let [r,g,b]=pixels.subarray(offset,offset+3);
  if(order==='grb')[r,g]=[g,r];
  const alternative=overlay?.(index);
  if(alternative!==undefined)[r,g,b]=alternative?AMBER:[0,0,0];
  const peak=Math.max(r,g,b);
  const steady=alternative!==undefined||state.mode!==0||(r===4&&g===3&&b===1)||!isAnalog(index,led);
  // Keep the firmware's hue, but use its intensity for faders and modulation.
  // Fixed indicator and mode colors use very low RGB values on the hardware.
  const level=peak===0?0:steady?0.91:Math.sqrt(Math.min(1,peak/150));
  const channels=[r,g,b].map((value,i)=>Math.round(OFF[i]+((peak?255*value/peak:0)-OFF[i])*level));
  const color=peak?'rgb('+channels.join(',')+')':'';
  if(led.dataset.color!==color){
   led.dataset.color=color;
   led.style.backgroundColor=color;
  }
 });
}

export function isPresetMode(state) {
 return state?.mode===1||state?.mode===2;
}

export function showPresetCancel(state) {
 document.getElementById('preset-cancel').hidden=!isPresetMode(state);
}
