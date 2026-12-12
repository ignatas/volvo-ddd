#pragma once

static const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"/>
<meta name="apple-mobile-web-app-capable" content="yes"/>
<title>Volvo DDD</title>
<style>
:root{
  --bg:#2a2521;
  --card:#3a342f;
  --line:#4a433c;
  --text:#ebe6e0;
  --muted:#a89f94;
  --ok:#6b8f71;
  --off:#7a7268;
  --warn:#c4a35a;
  --bad:#a65d4e;
}
*{box-sizing:border-box}
body{
  margin:0;
  font-family:-apple-system,BlinkMacSystemFont,Segoe UI,Roboto,sans-serif;
  background:var(--bg);
  color:var(--text);
  min-height:100vh;
  padding:16px;
}
h1{font-size:1.15rem;margin:0 0 4px;font-weight:600}
.sub{color:var(--muted);font-size:.85rem;margin-bottom:14px}
.bar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:14px}
button{
  border:1px solid var(--line);
  border-radius:6px;
  padding:10px 14px;
  font-size:.95rem;
  font-weight:600;
  cursor:pointer;
  background:var(--card);
  color:var(--text);
}
#btnStart{background:var(--ok);border-color:var(--ok);color:#1a1a16}
#btnStop{background:var(--bad);border-color:var(--bad);color:#f5efe8}
.pill{
  display:inline-flex;align-items:center;gap:6px;
  padding:8px 10px;border-radius:6px;
  background:var(--card);border:1px solid var(--line);
  color:var(--muted);font-size:.85rem;
}
.dot{width:8px;height:8px;border-radius:50%;background:var(--off)}
.dot.on{background:var(--ok)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(140px,1fr));gap:8px}
.card{
  background:var(--card);
  border:1px solid var(--line);
  border-radius:6px;
  padding:10px 12px;
  min-height:72px;
}
.card .l{font-size:.72rem;color:var(--muted);margin-bottom:4px}
.card .v{font-size:1.35rem;font-variant-numeric:tabular-nums;font-weight:600}
.card .u{font-size:.75rem;color:var(--muted);margin-left:4px}
.card.prov .l::after{content:" · DID?";color:var(--warn)}
.card.bad .v{color:var(--muted)}
details{
  margin-top:14px;
  background:var(--card);
  border:1px solid var(--line);
  border-radius:6px;
  padding:10px 12px;
}
summary{cursor:pointer;color:var(--muted)}
pre{white-space:pre-wrap;word-break:break-all;font-size:.7rem;color:var(--muted);max-height:200px;overflow:auto}
footer{margin-top:14px;color:var(--muted);font-size:.75rem;line-height:1.4}
</style>
</head>
<body>
  <h1>Volvo XC70 · DDD</h1>
  <div class="sub">D5244T · AW55 · AWD · опрос только после «Включить»</div>
  <div class="bar">
    <button id="btnStart" type="button">Включить опрос</button>
    <button id="btnStop" type="button">Выключить</button>
    <span class="pill"><span id="dot" class="dot"></span><span id="state">выключено</span></span>
    <span class="pill" id="ecm">ECM —</span>
  </div>
  <div id="grid" class="grid"></div>
  <details>
    <summary>Сырой CAN-лог</summary>
    <pre id="log">—</pre>
  </details>
  <footer>
    Wi‑Fi: Volvo-DDD / volvo2005 · http://192.168.4.1/
  </footer>
<script>
const grid=document.getElementById('grid');
const dot=document.getElementById('dot');
const state=document.getElementById('state');
const ecm=document.getElementById('ecm');
const logEl=document.getElementById('log');

function setUi(on){dot.classList.toggle('on',on);state.textContent=on?'опрос идёт':'выключено'}
async function api(path,method='GET'){const r=await fetch(path,{method,cache:'no-store'});return r.json()}

function render(data){
  if(!data||!data.sensors)return;
  ecm.textContent='ECM '+data.ecm_addr+(data.ecm_detected?' ✓':' ?');
  grid.innerHTML='';
  Object.keys(data.sensors).forEach(k=>{
    const s=data.sensors[k];
    const el=document.createElement('div');
    el.className='card'+(s.provisional?' prov':'')+(s.valid?'':' bad');
    const val=s.valid?(typeof s.value==='string'?s.value:s.value):'—';
    el.innerHTML=`<div class="l">${s.label}</div><div class="v">${val}<span class="u">${s.unit||''}</span></div>`;
    grid.appendChild(el);
  });
}

async function tick(){
  try{
    const st=await api('/api/status');
    setUi(!!st.polling);
    if(st.polling){
      render(await api('/api/data'));
      const lg=await api('/api/log');
      if(lg.frames&&lg.frames.length){
        logEl.textContent=lg.frames.map(f=>`${f.bus} ${f.id}  ${f.data}`).join('\n');
      }
    }
  }catch(e){}
}
document.getElementById('btnStart').onclick=async()=>{await api('/api/start','POST');setUi(true);tick()};
document.getElementById('btnStop').onclick=async()=>{await api('/api/stop','POST');setUi(false)};
tick(); setInterval(tick,1000);
</script>
</body>
</html>
)HTML";
