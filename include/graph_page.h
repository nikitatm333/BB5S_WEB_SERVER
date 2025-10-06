#ifndef GRAPH_PAGE_H
#define GRAPH_PAGE_H

const char GRAPH_PAGE[] PROGMEM = R"=====( 
<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Динамика температуры</title>
<style>
  body{font-family:Arial,Helvetica,sans-serif;background:#f6f8fb;color:#123;margin:0;padding:12px}
  .card{max-width:900px;margin:auto;background:#fff;padding:16px;border-radius:8px;box-shadow:0 6px 18px rgba(0,0,0,0.06)}
  h1{font-size:18px;margin:6px 0 12px;text-align:center}
  #chartWrap{width:100%;height:340px;box-sizing:border-box;padding:10px;background:#fff;border-radius:6px;border:1px solid #e3eef9; position:relative;}
  canvas{width:100%;height:100%; display:block}
  .controls{display:flex;gap:8px;margin-top:12px;justify-content:center;align-items:center}
  .btn{
    width:100%;
    max-width:360px; /* внутри 420px карточки оставляет боковые отступы */
    padding:12px 14px;
    border-radius:6px;
    border:none;
    background:#007bff;
    color:#fff;
    cursor:pointer;
    font-size:15px;
    text-align:center;
    text-decoration:none;
    display:inline-block;
    box-sizing:border-box;
  }
  .btn:active{transform:translateY(1px)}
  /* ghost вариация как на главной */
  .btn.ghost{background:#e9eef7;color:#003366}
  .note{font-size:13px;color:#556;margin-top:10px;text-align:center}
  @media (max-width:480px){
    .card{padding:12px}
    .btn{max-width:100%}
  }
  .note{font-size:13px;color:#556;margin-top:10px;text-align:center}
  .curText{position:absolute; right:10px; top:6px; font-family:monospace; background:rgba(0,0,0,0.06); padding:6px 8px; border-radius:6px; z-index:5; pointer-events:none;}
  @media (max-width:480px){
    .card{padding:12px}
  }
</style>
</head>
<body>
  <div class="card">
    <h1>Динамика температуры центрального датчика</h1>
    <div id="chartWrap">
      <canvas id="tempCanvas"></canvas>
      <div class="curText" id="curText">current: --.-</div>
    </div>


    <div class="controls" role="group" aria-label="Управление graph">
      <a class="btn btn ghost" id="backBtn" href="/">Назад</a>
    </div>

  </div>

<script>
/*
  Lightweight client-side graph:
  - polling /get_temp and /get_setpoint
  - client buffer (circular)
  - draw on <canvas>, center Y on last temperature
*/

const canvas = document.getElementById('tempCanvas');
const ctx = canvas.getContext('2d');
const curText = document.getElementById('curText');

let width = canvas.clientWidth;
let height = canvas.clientHeight;
function fit() {
  width = canvas.clientWidth;
  height = canvas.clientHeight;
  const ratio = window.devicePixelRatio || 1;
  canvas.width = Math.floor(width * ratio);
  canvas.height = Math.floor(height * ratio);
  canvas.style.width = width + 'px';
  canvas.style.height = height + 'px';
  ctx.setTransform(ratio,0,0,ratio,0,0);
}
fit();
window.addEventListener('resize', () => { fit(); draw(); });

// buffer
const maxPoints = 300;
let buf = new Array();
let pollMs = 1000;
let autoHalfRange = 6.0;

async function fetchJson(url) {
  try {
    const r = await fetch(url, {cache:'no-store'});
    if (!r.ok) throw new Error('net');
    return await r.json();
  } catch(e) { return null; }
}

async function pollOnce() {
  const tResp = await fetchJson('/get_temp');
  const sResp = await fetchJson('/get_setpoint');
  const now = Date.now();
  let temp = null, sp = null;
  if (tResp && typeof tResp.temp !== 'undefined') temp = parseFloat(tResp.temp);
  if (sResp && typeof sResp.setpoint !== 'undefined') sp = parseFloat(sResp.setpoint);
  if (temp !== null) {
    buf.push({t: now, temp: temp, sp: sp});
    if (buf.length > maxPoints) buf.shift();
  }
}

let pollTimer = null;
function startPolling() {
  if (pollTimer) clearInterval(pollTimer);
  pollTimer = setInterval(pollOnce, pollMs);
  pollOnce();
}
function stopPolling() {
  if (pollTimer) clearInterval(pollTimer);
  pollTimer = null;
}

// drawing helpers
function drawGrid(centerY, halfRange) {
  ctx.save();
  ctx.strokeStyle = '#e6eef8';
  ctx.lineWidth = 1;
  ctx.beginPath();
  ctx.moveTo(0, centerY);
  ctx.lineTo(width, centerY);
  ctx.stroke();
  const y1 = centerY - (height/4);
  const y2 = centerY + (height/4);
  ctx.beginPath();
  ctx.setLineDash([2,4]);
  ctx.moveTo(0, y1); ctx.lineTo(width, y1);
  ctx.moveTo(0, y2); ctx.lineTo(width, y2);
  ctx.stroke();
  ctx.setLineDash([]);
  ctx.restore();
}

function draw() {
  ctx.clearRect(0,0,width,height);
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(0,0,width,height);

  if (buf.length === 0) {
    ctx.fillStyle = '#889';
    ctx.font = '14px Arial';
    ctx.textAlign = 'center';
    ctx.fillText('Данные ещё не получены', width/2, height/2);
    curText.textContent = 'current: --.-';
    return;
  }

  const last = buf[buf.length-1];
  const centerTemp = last.temp;

  let minT = 1e9, maxT = -1e9;
  for (let p of buf) { if (p.temp < minT) minT = p.temp; if (p.temp > maxT) maxT = p.temp; }
  let span = Math.max(Math.abs(maxT - centerTemp), Math.abs(centerTemp - minT));
  let halfRange = Math.max(2.0, Math.max(autoHalfRange, span*1.3));

  function yOf(temp) {
    return height/2 - ( (temp - centerTemp) * (height/2) / halfRange );
  }

  const pad = 8;
  const x0 = pad;
  const x1 = width - pad;
  const tFirst = buf[0].t;
  const tLast = buf[buf.length-1].t;
  const tSpan = Math.max(1000, tLast - tFirst);
  function xOf(t) {
    return x0 + ( (t - tFirst) / tSpan ) * (x1 - x0);
  }

  drawGrid(height/2, halfRange);

  const sp = last.sp;
  if (typeof sp === 'number') {
    const ysp = yOf(sp);
    ctx.save();
    ctx.strokeStyle = '#d33';
    ctx.lineWidth = 1;
    ctx.setLineDash([4,4]);
    ctx.beginPath();
    ctx.moveTo(x0, ysp);
    ctx.lineTo(x1, ysp);
    ctx.stroke();
    ctx.setLineDash([]);
    ctx.restore();
  }

  ctx.save();
  ctx.beginPath();
  ctx.lineWidth = 1;
  ctx.strokeStyle = '#007bff';
  ctx.lineJoin = 'round';
  ctx.lineCap = 'round';
  let first = true;
  for (let i=0;i<buf.length;i++){
    const p = buf[i];
    const x = xOf(p.t);
    const y = yOf(p.temp);
    if (first) { ctx.moveTo(x,y); first = false; } else ctx.lineTo(x,y);
  }
  ctx.stroke();
  ctx.restore();

  ctx.save();
  ctx.fillStyle = '#0056b3';
  const lastX = xOf(last.t), lastY = yOf(last.temp);
  ctx.beginPath(); ctx.arc(lastX, lastY, 3, 0, Math.PI*2); ctx.fill();
  ctx.restore();

  ctx.save();
  ctx.fillStyle = '#445';
  ctx.font = '12px Arial';
  ctx.textAlign = 'left';
  ctx.fillText( (centerTemp + halfRange).toFixed(1) + '°C', 8, 12);
  ctx.fillText( (centerTemp - halfRange).toFixed(1) + '°C', 8, height - 6);
  ctx.restore();

  curText.textContent = 'current: ' + last.temp.toFixed(2);
}

function rafLoop() {
  draw();
  requestAnimationFrame(rafLoop);
}

// start polling & rendering
startPolling();
requestAnimationFrame(rafLoop);

// stop polling when tab hidden to save network
document.addEventListener('visibilitychange', () => {
  if (document.hidden) {
    stopPolling();
  } else {
    startPolling();
  }
});
</script>
</body>
</html>
)=====";

#endif
