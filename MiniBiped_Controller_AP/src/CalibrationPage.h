#pragma once
#include <Arduino.h>
static const char CALIBRATION_PAGE[] PROGMEM=R"CALPAGE(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>MiniBiped AP3 Offset Calibration</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#eef2f6;color:#172936;font:15px system-ui,sans-serif}
main{max-width:900px;margin:auto;padding:12px}h1{font-size:22px;margin:6px 0 12px}a{color:#086e8b}
.panel,.group{background:white;padding:12px;border-radius:12px;margin:8px 0}p{margin:6px 0;line-height:1.5}
.tools,.row{display:flex;align-items:center;gap:6px;flex-wrap:wrap}.tools{margin:8px 0}
button,input{font:inherit}button{background:white;border:1px solid #acbac6;border-radius:6px;padding:7px 10px;cursor:pointer;touch-action:manipulation}
button:disabled{opacity:.4;cursor:default}.selected{background:#086e8b;color:white}.release{background:#9d2929;color:white}
input[type=number]{width:90px;border:1px solid #acbac6;border-radius:4px;padding:5px}
.legs{display:grid;grid-template-columns:1fr 1fr;gap:8px}.group{margin:0}.group h2{font-size:17px;margin:0 0 5px}
.axis{border-top:1px solid #e2e8ee;padding:7px 0}.label{font-weight:600;min-width:78px}.tele,.note{font-size:13px;color:#536574}
#status,#message{white-space:pre-line}#message{min-height:22px}.error{color:#a12626}.holding{color:#086e8b}
@media(max-width:650px){.legs{grid-template-columns:1fr}.axis{padding:5px 0}button{padding:6px 8px}}
</style><main>
<a href="/">← Home</a><h1>Offset calibration</h1>
<div class="panel"><div id="status">Checking status...</div>
<div class="tools"><button id="enter">Start calibration (release all motors)</button><button id="release" class="release">Release all motors</button><button id="leave">Exit and hold pose</button></div>
<p class="note">Support the robot before starting calibration. Walking is disabled during calibration.</p>
<div class="tools"><button id="stand">Motor zero / all axes 0°</button><button id="sit">Right-angle pose</button></div>
<p class="note">Right-angle pose: right (CN6) thigh +45° / knee +45°; left (CN4) thigh -45° / knee -45°. Hip roll is 0°.</p>
<p class="note">Pose buttons move all axes from their current positions at up to 10°/s. Commands use pose angle plus offset.</p>
<div class="tools"><label>Calibration current limit <input id="current" type="number" min="50" max="1500" step="50" value="300"> mA</label><button id="applyCurrent">Apply</button></div>
</div><div id="legs" class="legs"></div>
<div class="panel"><div class="tools"><button id="save">Save offsets</button><button id="reload">Reload saved offsets</button><button id="export">Export JSON</button><button id="import">Import JSON</button><input id="file" type="file" accept="application/json,.json" hidden></div>
<div class="tools"><button id="nvsBackup">Back up device storage</button></div>
<p class="note">The storage backup reads the MiniBiped namespace (minibiped).</p>
<p class="note">Only offsets are saved. Right-angle pose angles are not added to saved offsets. Saved offsets are restored next time.</p>
<div id="message" role="status"></div></div>
</main><script>
const $=id=>document.getElementById(id);let state=null,busy=false,polling=false;
const editing=new Set(),pending=new Set();
const legs=['Right leg CN6','Left leg CN4'],joints=['Hip roll','Thigh','Knee'];
const reasons={cal_idle:'Motors released',cal_adjusting:'Moving to pose / adjusting',cal_saved:'Saved and applied',cal_saving:'Saving and verifying',cal_leaving:'Exiting calibration',
cal_client_lost_hold:'Connection lost: holding the commanded position. Use a pose button or an axis Move button to resume.',cal_spi_wait:'Waiting for leg board feedback',
cal_spi_lost_idle:'SPI feedback error: all motors released',cal_target_out_of_range:'Angle out of range: all motors released',cal_save_failed:'Save failed. Please try again.',calibration_finished_hold:'Calibration finished / holding pose'};
function message(text,error=false){$('message').textContent=text;$('message').className=error?'error':'';}
function disableActions(){for(const b of document.querySelectorAll('button'))b.disabled=true;}
async function post(path,data){const r=await fetch(path,{method:'POST',body:new URLSearchParams(data),cache:'no-store'});const text=await r.text();if(!r.ok)throw Error(text);return text;}
async function cmd(op,data={}){if(!state)throw Error('Refresh the status first');return post('/api/cal/cmd',{op,nonce:state.nonce,...data});}
async function action(fn){
 if(busy)return;busy=true;disableActions();
 try{await fn();}catch(e){message(e.message,true);}
 finally{busy=false;await refresh();}
}
for(let leg=0;leg<2;leg++){
 const g=document.createElement('section');g.className='group';g.innerHTML=`<h2>${legs[leg]}</h2>`;$('legs').append(g);
 for(let j=0;j<3;j++){
  const id=leg*3+j+1,a=document.createElement('div');a.className='axis';
  a.innerHTML=`<div class="row"><span class="label">${id} ${joints[j]}</span><input id="n${id}" type="number" min="-150" max="150" step="0.1" value="0"><span>°</span><button id="arm${id}">Move</button></div><div class="row"><button data-d="-1">−1°</button><button data-d="-0.1">−0.1°</button><button data-d="0.1">+0.1°</button><button data-d="1">+1°</button></div><div class="tele" id="t${id}">No feedback</div>`;g.append(a);
  const n=$(`n${id}`);
  async function set(value){
   if(!Number.isFinite(value)||Math.abs(value)>150)throw Error('Offsets must be within ±150°');
   pending.add(id);n.value=String(value);
   try{await cmd('offset',{id,value:value.toFixed(4)});}finally{pending.delete(id);}
  }
  n.onfocus=()=>editing.add(id);n.onblur=()=>editing.delete(id);
  n.onchange=()=>action(()=>set(Number(n.value)));
  for(const b of a.querySelectorAll('[data-d]'))b.onclick=()=>action(()=>set(Number(n.value)+Number(b.dataset.d)));
  $(`arm${id}`).onclick=()=>action(()=>cmd('arm',{id}));
 }
}
async function refresh(){
 if(polling)return;polling=true;
 try{
  if(state?.active&&!document.hidden)await cmd('heartbeat');
  const r=await fetch('/api/cal/status',{cache:'no-store'});if(!r.ok)throw Error();state=await r.json();
  const usable=state.active&&!state.saving&&!busy;
  $('status').textContent=`${state.active?'Calibration mode':'Calibration inactive'} · ${reasons[state.reason]||state.reason}\n${state.calibrated?'Calibrated':'Not calibrated'}${state.dirty?' · Unsaved changes':''}${state.requireSave?' · Save again to confirm':''} / Range ${state.range?state.scale+'°':'Unverified'} / Legs ${state.mask.toString(2).padStart(2,'0')} (Left CN4 / Right CN6)`;
  for(const b of document.querySelectorAll('button'))b.disabled=!usable;
  $('enter').disabled=busy||!state.canEnter;
  $('leave').disabled=!usable||state.dirty||state.requireSave||state.mask!==3;
  $('reload').disabled=!usable||!!state.enabled;
  $('export').disabled=busy||!state.active;
  $('nvsBackup').disabled=busy||state.motionBusy||state.saving;
  $('stand').className=state.pose===0?'selected':'';$('sit').className=state.pose===1?'selected':'';
  if(document.activeElement!==$('current'))$('current').value=state.current;
  state.axes.forEach((a,k)=>{
   const id=k+1;
   if(!editing.has(id)&&!pending.has(id))$(`n${id}`).value=String(a.offset);
   $(`n${id}`).disabled=!usable;
   $(`arm${id}`).disabled=!usable||a.angle===null||state.mask!==3;
   $(`t${id}`).textContent=`Pose ${a.base.toFixed(1)}° + Offset ${a.offset.toFixed(2)}° / Measured ${a.angle===null?'--':a.angle.toFixed(1)}° · ${a.temp===null?'--':a.temp.toFixed(1)}°C`;
   $(`t${id}`).className=(state.enabled&(1<<k))?'tele holding':'tele';
  });
 }catch(e){disableActions();$('status').textContent='Cannot reach the robot. Check Wi-Fi.';}
 finally{polling=false;}
}
$('enter').onclick=()=>action(()=>cmd('enter'));
$('release').onclick=()=>action(()=>cmd('idle'));
$('stand').onclick=()=>action(()=>cmd('pose',{value:0}));
$('sit').onclick=()=>action(()=>cmd('pose',{value:1}));
$('applyCurrent').onclick=()=>action(()=>cmd('current',{value:$('current').value}));
$('reload').onclick=()=>action(async()=>{await cmd('reload');message('Saved offsets loaded.');});
$('save').onclick=()=>action(async()=>{
 if(pending.size)throw Error('Wait for the offset update before saving');
 await post('/api/cal/save',{nonce:state.nonce});message('Offsets saved.');
});
$('leave').onclick=()=>action(async()=>{
 await cmd('leave');
 for(let k=0;k<20;k++){
  await new Promise(resolve=>setTimeout(resolve,100));
  const r=await fetch('/api/cal/status',{cache:'no-store'}),s=await r.json();
  if(!s.active){location.href='/';return;}
 }
 message('Check that calibration has finished.',true);
});
$('export').onclick=()=>action(async()=>{
 if(!state?.active)throw Error('Start calibration first');
 const r=await fetch('/api/cal/status',{cache:'no-store'}),s=await r.json();
 const blob=new Blob([JSON.stringify({format:'MiniBiped-offset-deg-v1',servo_board:s.board,range_deg:s.scale,offsets:s.axes.map(a=>a.offset)},null,2)],{type:'application/json'});
 const url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download='minibiped-offsets.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
});
$('nvsBackup').onclick=()=>action(async()=>{
 const r=await fetch('/api/cal/nvs',{cache:'no-store'});if(!r.ok)throw Error(await r.text());
 const data=await r.json();
 const blob=new Blob([JSON.stringify(data,null,2)],{type:'application/json'});
 const url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download='minibiped-nvs-offset-backup.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
 message('MiniBiped six-axis storage backup downloaded.');
});
$('import').onclick=()=>action(async()=>{await cmd('idle');$('file').click();});
$('file').onchange=()=>action(async()=>{
 const file=$('file').files[0];if(!file)return;const data=JSON.parse(await file.text());
 if(data.format!=='MiniBiped-offset-deg-v1'||!Array.isArray(data.offsets)||data.offsets.length!==6||data.offsets.some(v=>typeof v!=='number'||!Number.isFinite(v)||Math.abs(v)>150))throw Error('Invalid JSON format');
 if(!state?.active||data.servo_board!==state.board||!state.range||typeof data.range_deg!=='number'||!Number.isFinite(data.range_deg)||Math.abs(data.range_deg-state.scale)>.1)throw Error('Board settings or motor range do not match');
 await cmd('idle');
 const values={};for(let k=0;k<6;k++)values['o'+(k+1)]=data.offsets[k];
 await cmd('import',values);
 message('Six axes imported. Check the pose before saving.');$('file').value='';
});
async function poll(){await refresh();setTimeout(poll,400);}poll();
</script></html>)CALPAGE";
