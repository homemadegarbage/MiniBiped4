#pragma once
#include <Arduino.h>
static const char PAGE[] PROGMEM=R"HOME(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>MiniBiped Controller AP3</title><style>
*{box-sizing:border-box}body{margin:0;background:#edf2f6;color:#203440;font:17px system-ui,sans-serif}
main{max-width:740px;margin:auto;padding:22px 18px}header{display:flex;justify-content:space-between;align-items:center;margin-bottom:26px}h1{font-size:28px;margin:0}.connection{font-size:14px}#dot{color:#99a6ad}.online #dot{color:#16843b}
.sticks{display:grid;grid-template-columns:1fr 1fr;gap:18px}.stick h2{border-radius:30px;background:#087b8b;color:white;text-align:center;font-size:clamp(14px,3vw,22px);padding:12px 3px;margin:0 0 15px}
.pad{aspect-ratio:1;position:relative;border:3px solid #b2c3ce;border-radius:50%;background:#fff;touch-action:none;user-select:none;box-shadow:0 6px 12px #20344015;overflow:hidden}
.pad:before,.pad:after{content:'';position:absolute;background:#a3bbc9;pointer-events:none}.pad:before{height:2px;left:14%;right:14%;top:50%}#left-pad:after{width:2px;top:14%;bottom:14%;left:50%}
.knob{position:absolute;width:28%;height:28%;top:36%;left:36%;border-radius:50%;background:linear-gradient(#fff,#edf2f6);box-shadow:0 3px 9px #20344035;border:1px solid #dfe7ed;pointer-events:none;z-index:2}
.label{position:absolute;font-size:clamp(10px,2.4vw,15px);font-weight:600;pointer-events:none;z-index:1}.up{top:7%;left:50%;transform:translateX(-50%)}.down{bottom:7%;left:50%;transform:translateX(-50%)}.left{left:4%;top:50%;transform:translateY(-50%)}.right{right:4%;top:50%;transform:translateY(-50%)}
.hint{text-align:center;font-size:14px;margin:20px 0}button{font:inherit;touch-action:manipulation;border:0;border-radius:14px;cursor:pointer}button:disabled{opacity:.4;cursor:default}
.period-title{text-align:center;font-size:22px;margin:25px 0 12px}.speed{display:flex;justify-content:center;align-items:center;gap:25px}.speed button{background:white;color:#203440;width:65px;height:65px;font-size:34px}output{min-width:95px;text-align:center;font-size:44px;font-variant-numeric:tabular-nums}.save{text-align:center;font-size:14px;margin:12px 0 20px}#status{font-size:14px;min-height:1.6em}#message{font-size:14px;color:#a33;min-height:1.5em}.calibration{display:flex;justify-content:space-between;background:white;border:1px solid #9bb2c0;padding:18px;border-radius:14px;text-decoration:none;color:#203440;font-size:20px;font-weight:bold;margin-top:15px}
</style><main><header><h1>MiniBiped AP3</h1><span class="connection" id="connection"><span id="dot">●</span> <span id="connected">Connecting</span></span></header>
<div class="sticks"><section class="stick"><h2>Walk / Turn</h2><div class="pad" id="left-pad" aria-label="Forward/backward and turn joystick"><span class="label up">Forward</span><span class="label down">Backward</span><span class="label left">Turn L</span><span class="label right">Turn R</span><div class="knob" id="left-knob"></div></div></section>
<section class="stick"><h2>Strafe</h2><div class="pad" id="right-pad" aria-label="Strafe joystick"><span class="label left">Left</span><span class="label right">Right</span><div class="knob" id="right-knob"></div></div></section></div>
<p class="hint">Release the sticks to stop</p>
<h2 class="period-title">Cycle</h2><div class="speed"><button id="minus" disabled>−</button><output id="speed">1.0</output><button id="plus" disabled>+</button></div><p class="save">Changes are saved automatically</p>
<div id="status" role="status"></div><div id="message" role="alert"></div><a class="calibration" href="/calibration" id="calibration">Offset calibration<span>›</span></a></main>
<script>
const $=id=>document.getElementById(id);let state=null,busy=false,sending=false,dirty=false,seq=0,halted=false;
const input={forward:0,turn:0,side:0};const pads=[];
function available(){return !busy&&!!state&&(state.ready||['play','prepare','stopping'].includes(state.phase));}
function draw(){
 $('speed').textContent=state?(state.speed_tenths/10).toFixed(1):'1.0';
 $('connection').className=state?'connection online':'connection';$('connected').textContent=state?'Connected':'Disconnected';
 const locked=busy||!state||['calibration','cal_saving'].includes(state.phase);
 $('minus').disabled=locked||state.speed_tenths<=3;$('plus').disabled=locked||state.speed_tenths>=20;
 if(state)$('status').textContent=({idle:'Idle / holding pose',boot_pose:'Moving to initial pose',prepare:'Preparing pose',play:'Moving',stopping:'Returning to initial pose',fault:'Motion stopped',calibration:'Calibrating offsets',cal_saving:'Saving'})[state.phase]||state.phase;
 if(state){const reasons={calibration_missing:'Check and save the offsets first',spi_feedback_missing:'Check motor communication',range_unverified:'Motor range could not be verified',target_out_of_range:'Angle or offset is out of range',control_late_hold:'Holding pose after a control delay',spi_init_failed:'Motor board initialization failed',client_lost:'Connection lost; holding pose'};if(reasons[state.reason])$('status').textContent+=': '+reasons[state.reason];}
}
function resetPads(){for(const p of pads)p.reset();input.forward=input.turn=input.side=0;dirty=true;}
function emergency(){resetPads();halted=true;if(state)navigator.sendBeacon('/api/stop',new URLSearchParams({token:state.token,seq:++seq}));}
function applyState(s){if(state&&state.token===s.token&&(s.control_seq||0)<(state.control_seq||0))return;state=s;seq=Math.max(seq,s.control_seq||0);draw();}
async function refresh(){
 try{const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw Error();applyState(await r.json());
  if(!document.hidden&&!halted){const h=await fetch('/api/heartbeat',{method:'POST',body:new URLSearchParams({token:state.token})});if(!h.ok)throw Error();}
 }catch(e){state=null;resetPads();draw();$('status').textContent='Check the Wi-Fi connection';}
}
async function sendControl(){
 if(sending||!dirty||!available()||document.hidden||halted)return;
 sending=true;dirty=false;
 try{const r=await fetch('/api/control',{method:'POST',body:new URLSearchParams({token:state.token,seq:++seq,...input})});
  if(!r.ok){if(r.status!==409)throw Error();dirty=true;}else applyState(await r.json());
 }catch(e){emergency();state=null;draw();}finally{sending=false;}
}
function makePad(id,knobId,horizontal){
 const node=$(id),knob=$(knobId);let pointer=null;
 const reset=()=>{pointer=null;knob.style.transform='translate(0px,0px)';if(horizontal)input.side=0;else input.forward=input.turn=0;dirty=true;};
 const move=e=>{const r=node.getBoundingClientRect(),radius=r.width*.34;let x=(e.clientX-r.left-r.width/2)/radius,y=horizontal?0:(e.clientY-r.top-r.height/2)/radius;
  const len=Math.hypot(x,y);if(len>1){x/=len;y/=len;}knob.style.transform=`translate(${x*radius}px,${y*radius}px)`;
  if(horizontal)input.side=x;else{input.forward=-y;input.turn=x;}dirty=true;sendControl();};
 node.addEventListener('pointerdown',e=>{if(pointer!==null||!available())return;e.preventDefault();halted=false;pointer=e.pointerId;node.setPointerCapture(pointer);move(e);});
 node.addEventListener('pointermove',e=>{if(e.pointerId===pointer){e.preventDefault();move(e);}});
 for(const event of ['pointerup','pointercancel','lostpointercapture'])node.addEventListener(event,e=>{if(e.pointerId===pointer){reset();sendControl();}});
 pads.push({reset});
}
makePad('left-pad','left-knob',false);makePad('right-pad','right-knob',true);
async function action(path,data){
 if(busy||!state)return;busy=true;$('message').textContent='';draw();
 try{const r=await fetch(path,{method:'POST',body:new URLSearchParams({token:state.token,...data})});if(!r.ok)throw Error(r.status===409?'Wait until the current motion finishes':await r.text());applyState(await r.json());}
 catch(e){$('message').textContent=e.message;}finally{busy=false;draw();}
}
$('minus').onclick=()=>action('/api/speed',{value:state.speed_tenths-1});$('plus').onclick=()=>action('/api/speed',{value:state.speed_tenths+1});
$('calibration').addEventListener('click',emergency);addEventListener('pagehide',emergency);addEventListener('blur',emergency);
document.addEventListener('visibilitychange',()=>{if(document.hidden)emergency();else{halted=false;refresh();}});
setInterval(()=>{sendControl();},50);setInterval(()=>{if(!document.hidden&&!halted&&available()){dirty=true;sendControl();}},200);
async function poll(){await refresh();setTimeout(poll,400);}poll();
</script></html>)HOME";
