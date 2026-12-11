// webpage.h — minimal dashboard for the ESP32 sensor monitor.
// Replaces section 20 of main.cpp. Fully offline: no external fonts or scripts.
#pragma once
#include <Arduino.h>

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Sensor monitor</title>
<style>
:root{
  --bg:#f2f3f1; --panel:#ffffff; --ink:#1c2321; --muted:#6b7370;
  --line:#dfe2df; --track:#e8ebe8; --accent:#2f6f62;
  --live:#2f8f5b; --stored:#b7862b; --off:#a7aeab; --bad:#b4483c;
}
@media (prefers-color-scheme:dark){
  :root{
    --bg:#161a19; --panel:#1d2221; --ink:#e7ebe9; --muted:#8d9693;
    --line:#2b3230; --track:#2b3230; --accent:#6fb3a3;
    --live:#5cc08a; --stored:#d6a64a; --off:#5f6865; --bad:#e07a6d;
  }
}
*{box-sizing:border-box}
body{
  margin:0; background:var(--bg); color:var(--ink);
  font:15px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;
  -webkit-font-smoothing:antialiased;
}
.wrap{max-width:980px; margin:0 auto; padding:40px 20px 56px}
header{display:flex; justify-content:space-between; align-items:flex-start; gap:20px; flex-wrap:wrap; margin-bottom:28px}
h1{font-size:22px; font-weight:600; letter-spacing:-.01em; margin:0}
.sub{margin:4px 0 0; color:var(--muted); font-size:14px}
.conn{display:flex; align-items:center; gap:8px; font-size:14px; color:var(--muted); padding-top:4px}
.dot{width:8px; height:8px; border-radius:50%; background:var(--off); flex:none}
.dot.live{background:var(--live)} .dot.stored{background:var(--stored)} .dot.bad{background:var(--bad)}

.facts{display:flex; flex-wrap:wrap; gap:8px 32px; margin:0 0 20px; font-size:14px}
.facts dt{color:var(--muted); display:inline}
.facts dd{display:inline; margin:0 0 0 6px; font-weight:500; font-variant-numeric:tabular-nums}

.panel{
  background:var(--panel); border:1px solid var(--line); border-radius:12px; overflow:hidden;
  display:grid; grid-template-columns:repeat(auto-fill,minmax(240px,1fr));
}
.cell{padding:22px 22px 20px; border-right:1px solid var(--line); border-bottom:1px solid var(--line); margin:0 -1px -1px 0; min-height:150px; display:flex; flex-direction:column}
.row{display:flex; justify-content:space-between; align-items:center; gap:8px}
.name{font-size:14px; color:var(--muted)}
.state{display:flex; align-items:center; gap:6px; font-size:12px; color:var(--muted)}
.val{font-size:34px; font-weight:600; letter-spacing:-.02em; line-height:1.1; margin:18px 0 auto; font-variant-numeric:tabular-nums}
.val small{font-size:15px; font-weight:400; color:var(--muted); margin-left:4px; letter-spacing:0}
.val.empty{color:var(--off)}
.note{font-size:13px; color:var(--muted); margin-top:14px; font-variant-numeric:tabular-nums}
.bar{height:3px; background:var(--track); border-radius:2px; overflow:hidden; margin-top:14px}
.bar i{display:block; height:100%; width:0; background:var(--accent); transition:width .5s ease}

footer{display:flex; justify-content:space-between; align-items:center; gap:12px; flex-wrap:wrap; margin-top:24px; color:var(--muted); font-size:13px}
button{
  font:inherit; font-size:14px; color:var(--ink); background:var(--panel);
  border:1px solid var(--line); border-radius:8px; padding:8px 16px; cursor:pointer;
}
button:hover{border-color:var(--muted)}
button:focus-visible{outline:2px solid var(--accent); outline-offset:2px}
@media (prefers-reduced-motion:reduce){.bar i{transition:none}}
</style>
</head>
<body>
<div class="wrap">

<header>
  <div>
    <h1>Sensor monitor</h1>
    
  </div>
  <div class="conn"><span class="dot" id="connDot"></span><span id="connText">Connecting</span></div>
</header>

<dl class="facts">
  <div><dt>Test mode</dt><dd id="mode">—</dd></div>
  <div><dt>Last update</dt><dd id="lastUpdate">—</dd></div>
  
</dl>

<main class="panel" id="panel"></main>

<footer>
  
  <button onclick="updateData()">Refresh now</button>
</footer>

</div>

<script>
const soilWord = p => p < 30 ? "Dry" : p < 70 ? "Moderate" : "Wet";

const sensors = [
  {key:"temperature", name:"Temperature", unit:"°C", src:"dht"},
  {key:"humidity", name:"Humidity", unit:"%", src:"dht", bar:d => d.humidity},
  {key:"irDetected", name:"Obstacle", src:"ir", fmt:v => v ? "Detected" : "Clear"},
  {key:"gasRaw", name:"Gas level", src:"gas", bar:d => d.gasRaw / 40.95,
     note:() => "Raw ADC reading, 0 to 4095"},
  {key:"pressure", name:"Air pressure", unit:"hPa", src:"bmp"},
  {key:"altitude", name:"Altitude", unit:"m", src:"bmp",
     note:() => "Estimated from pressure"},
  {key:"soilPercent", name:"Soil moisture", unit:"%", src:"soil", bar:d => d.soilPercent,
     note:d => d.soilRaw == null ? "No reading yet" : soilWord(d.soilPercent) + ", raw " + d.soilRaw}
];

const panel = document.getElementById("panel");
panel.innerHTML = sensors.map(s => `
  <section class="cell">
    <div class="row">
      <span class="name">${s.name}</span>
      <span class="state"><span class="dot" id="${s.key}-dot"></span><span id="${s.key}-state">Not tested</span></span>
    </div>
    <div class="val empty" id="${s.key}-val">—</div>
    ${s.bar ? `<div class="bar"><i id="${s.key}-bar"></i></div>` : ""}
    ${s.note ? `<div class="note" id="${s.key}-note"></div>` : ""}
  </section>`).join("");

function render(d){
  sensors.forEach(s => {
    const v = d[s.key];
    const valEl = document.getElementById(s.key + "-val");
    const has = v !== null && v !== undefined;
    valEl.classList.toggle("empty", !has);
    valEl.innerHTML = !has ? "—" : (s.fmt ? s.fmt(v) : v) + (s.unit ? `<small>${s.unit}</small>` : "");

    const live = d[s.src + "Live"], valid = d[s.src + "Valid"];
    document.getElementById(s.key + "-dot").className = "dot " + (live ? "live" : valid ? "stored" : "");
    document.getElementById(s.key + "-state").textContent = live ? "Live" : valid ? "Stored" : "Not tested";

    if (s.bar) {
      const pct = has ? Math.max(0, Math.min(100, s.bar(d))) : 0;
      document.getElementById(s.key + "-bar").style.width = pct + "%";
    }
    if (s.note) document.getElementById(s.key + "-note").textContent = s.note(d);
  });
}

function setConn(ok){
  document.getElementById("connDot").className = "dot " + (ok ? "live" : "bad");
  document.getElementById("connText").textContent = ok ? "Connected" : "No response from ESP32";
}

let busy = false;
async function updateData(){
  if (busy) return;
  busy = true;
  try {
    const r = await fetch("/data?t=" + Date.now(), {cache:"no-store"});
    if (!r.ok) throw new Error("HTTP " + r.status);
    const d = await r.json();
    document.getElementById("mode").textContent = d.mode;
    render(d);
    setConn(true);
    document.getElementById("lastUpdate").textContent = new Date().toLocaleTimeString();
  } catch (e) {
    setConn(false);
    console.error(e);
  } finally {
    busy = false;
  }
}

updateData();
setInterval(updateData, 2000);
</script>
</body>
</html>
)rawliteral";