#include "web_page.h"

const char WEB_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Invernadero ESP32-S3</title>
<style>
body{font-family:system-ui;margin:0;background:#0f172a;color:#e2e8f0}
.wrap{max-width:640px;margin:auto;padding:16px}
.card{background:#1e293b;border-radius:12px;padding:16px;margin:12px 0}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.val{font-size:28px;font-weight:700}
button{padding:10px;border:0;border-radius:8px;font-weight:700;cursor:pointer}
.on{background:#22c55e}.off{background:#475569;color:#fff}.auto{background:#0284c7;color:#fff}
input{width:100%;padding:8px;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#fff}
label{font-size:12px;color:#94a3b8}
</style></head><body><div class="wrap">
<h2>Invernadero ESP32-S3</h2>
<div class="card"><div id="estado">conectando...</div>
<div class="grid">
<div><label>Aire (DHT22)</label><div class="val" id="t">--</div></div>
<div><label>Humedad</label><div class="val" id="h">--</div></div>
<div><label>Sonda DS18B20</label><div class="val" id="tds">--</div></div>
<div><label>Suelo %</label><div class="val" id="s">--</div></div>
</div></div>
<div class="card">
<button id="bAuto" class="auto">Modo: --</button><br><br>
<div class="grid">
<button id="bB">Bomba</button><button id="bV1">Vent 1</button>
<button id="bV2">Vent 2</button><button id="bAll" class="off">Todo OFF</button>
</div></div>
<div class="card"><h3>Estrategia</h3>
<label>Estrategia (0=histeresis reles, 1=PID sistema grande)</label><input id="cM2" type="number" step="1" min="0" max="1">
<label>PID setpoint C</label><input id="pSp" type="number" step="0.5">
<label>PID Kp</label><input id="pKp" type="number" step="0.1">
<label>PID Ki</label><input id="pKi" type="number" step="0.01">
<label>PID Kd</label><input id="pKd" type="number" step="0.1">
<label>PID N filtro D (1-20)</label><input id="pN" type="number" step="1" min="1" max="20">
<div><label>Salida PID % / estrategia</label><div class="val" id="pOut">--</div></div>
<div style="font-size:12px" id="pidComp">P -- I -- D -- err -- Ts --</div>
<br><button id="bPidR" class="off">Reset PID (bumpless)</button></div>
<div class="card"><h3>Umbrales AUTO (histeresis)</h3>
<label>Vent2 ON C (etapa alta)</label><input id="tOn" type="number" step="0.5">
<label>Vent OFF C (apagado)</label><input id="tOff" type="number" step="0.5">
<label>Banda etapa1 C (Vent1 ON en ON-banda)</label><input id="tH" type="number" step="0.5">
<label>Suelo seco % (riega bajo esto)</label><input id="sS" type="number">
<label>Suelo humedo % (corta sobre esto)</label><input id="sH" type="number">
<label>Riego segundos (max)</label><input id="rS" type="number">
<label>Cooldown riego min</label><input id="cM" type="number">
<br><br><button id="bSave" class="on">Guardar</button></div>
<script>
let S={};
async function ref(){let r=await fetch('/api/data');S=await r.json();
t.textContent=(S.tDHT??'--')+' C';h.textContent=(S.hDHT??'--')+' %';
tds.textContent=(S.tDS??'--')+' C';s.textContent=S.suelo+' %';
bAuto.textContent='Modo: '+(S.auto?'AUTO':'MANUAL');
bB.className=S.bomba?'on':'';bV1.className=S.vent1?'on':'';bV2.className=S.vent2?'on':'';
bB.textContent='Bomba '+(S.bomba?'ON':'OFF');bV1.textContent='Vent1 '+(S.vent1?'ON':'OFF');bV2.textContent='Vent2 '+(S.vent2?'ON':'OFF');
estado.textContent='IP '+S.ip+' RSSI '+S.rssi+' dBm | '+S.cName+' pid:'+S.pidOut+'%';
if(document.activeElement.tagName!=='INPUT'){tOn.value=S.tempOn;tOff.value=S.tempOff;tH.value=S.hist;sS.value=S.sSeco;sH.value=S.sHum;rS.value=S.riego;cM.value=S.cool;cM2.value=S.cMode;pSp.value=S.pidSp;pKp.value=S.pidKp;pKi.value=S.pidKi;pKd.value=S.pidKd;pN.value=S.pidN;pOut.textContent=S.pidOut+'%';pidComp.textContent='P '+S.pidP+' I '+S.pidI+' D '+S.pidD+' err '+S.pidErr+' Ts '+S.Ts+'s';}}
async function post(u,b){await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});ref();}
bB.onclick=()=>post('/api/control',{dev:'bomba',v:!S.bomba});
bV1.onclick=()=>post('/api/control',{dev:'vent1',v:!S.vent1});
bV2.onclick=()=>post('/api/control',{dev:'vent2',v:!S.vent2});
bAll.onclick=()=>post('/api/control',{dev:'all',v:false});
bAuto.onclick=()=>post('/api/control',{dev:'modo',v:!S.auto});
bSave.onclick=()=>post('/api/config',{tempOn:+tOn.value,tempOff:+tOff.value,hist:+tH.value,sSeco:+sS.value,sHum:+sH.value,riego:+rS.value,cool:+cM.value,cMode:+cM2.value,pidSp:+pSp.value,pidKp:+pKp.value,pidKi:+pKi.value,pidKd:+pKd.value,pidN:+pN.value});
bPidR.onclick=()=>post('/api/config',{pidReset:true});
setInterval(ref,2000);ref();
</script></div></body></html>
)HTML";
