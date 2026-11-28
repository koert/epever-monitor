#pragma once

// Single-page phone dashboard, served from flash at "/".
// Live data arrives over the WebSocket at /ws as JSON (see web.cpp toJson()).
static const char DASHBOARD_HTML[] = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Camper solar</title>
<style>
  :root { --bg:#f3f5f7; --card:#fff; --text:#1c2329; --muted:#6b7680; --ok:#2e7d32; --warn:#c62828; --accent:#f9a825; }
  @media (prefers-color-scheme: dark) {
    :root { --bg:#12161a; --card:#1d2329; --text:#e6eaee; --muted:#8a96a1; --ok:#66bb6a; --warn:#ef5350; }
  }
  * { box-sizing:border-box; }
  body { margin:0; font-family:system-ui,-apple-system,sans-serif; background:var(--bg); color:var(--text); }
  header { display:flex; justify-content:space-between; align-items:center; padding:14px 16px; }
  h1 { font-size:1.15rem; margin:0; }
  #conn { font-size:.8rem; color:var(--muted); }
  #conn::before { content:"●"; margin-right:5px; color:var(--warn); }
  #conn.ok::before { color:var(--ok); }
  main { display:grid; gap:12px; padding:0 12px 20px; grid-template-columns:repeat(auto-fit,minmax(160px,1fr)); max-width:720px; margin:0 auto; }
  .card { background:var(--card); border-radius:14px; padding:14px 16px; box-shadow:0 1px 3px rgba(0,0,0,.08); }
  .wide { grid-column:1/-1; }
  .label { font-size:.8rem; color:var(--muted); text-transform:uppercase; letter-spacing:.04em; }
  .big { font-size:2.4rem; font-weight:650; font-variant-numeric:tabular-nums; }
  .mid { font-size:1.6rem; font-weight:600; font-variant-numeric:tabular-nums; }
  .unit { font-size:.55em; color:var(--muted); font-weight:500; margin-left:2px; }
  .sub { font-size:.9rem; color:var(--muted); font-variant-numeric:tabular-nums; margin-top:4px; }
  .bar { height:10px; border-radius:5px; background:rgba(127,127,127,.2); margin-top:10px; overflow:hidden; }
  .bar > div { height:100%; width:0; background:var(--ok); transition:width .4s; }
  .row { display:flex; justify-content:space-between; align-items:baseline; gap:8px; }
  #alert { display:none; background:var(--warn); color:#fff; }
  .stale .big, .stale .mid { opacity:.4; }
</style>
</head>
<body>
<header><h1>Camper solar</h1><span id="conn">connecting…</span></header>
<main id="main">
  <div class="card wide" id="alert"></div>

  <div class="card wide">
    <div class="row"><span class="label">Battery</span><span class="label" id="charging">–</span></div>
    <div class="row">
      <span class="big"><span id="batV">–</span><span class="unit">V</span></span>
      <span class="mid"><span id="soc">–</span><span class="unit">%</span></span>
    </div>
    <div class="bar"><div id="socBar"></div></div>
    <div class="sub"><span id="batA">–</span> A charging · <span id="batState">–</span></div>
  </div>

  <div class="card">
    <div class="label">Solar</div>
    <div class="mid"><span id="pvW">–</span><span class="unit">W</span></div>
    <div class="sub"><span id="pvV">–</span> V · <span id="pvA">–</span> A</div>
  </div>

  <div class="card">
    <div class="label">Load</div>
    <div class="mid"><span id="loadW">–</span><span class="unit">W</span></div>
    <div class="sub"><span id="loadV">–</span> V · <span id="loadA">–</span> A</div>
  </div>

  <div class="card">
    <div class="label">Charge power</div>
    <div class="mid"><span id="batW">–</span><span class="unit">W</span></div>
  </div>

  <div class="card">
    <div class="label">Temperature</div>
    <div class="sub">Battery <span id="batT">–</span> °C</div>
    <div class="sub">Controller <span id="devT">–</span> °C</div>
  </div>
</main>
<script>
const $ = id => document.getElementById(id);
const fmt = (v, d = 1) => (typeof v === "number" ? v.toFixed(d) : "–");

function render(s) {
  const alert = $("alert");
  if (!s.valid) {
    alert.style.display = "block";
    alert.textContent = s.error
      ? `No answer from charge controller (Modbus error 0x${s.error.toString(16).toUpperCase()})`
      : "Waiting for charge controller…";
  } else {
    alert.style.display = "none";
  }
  $("main").classList.toggle("stale", !s.valid);
  if (!s.battery) return;

  $("batV").textContent = fmt(s.battery.v, 2);
  $("soc").textContent = s.battery.soc;
  $("socBar").style.width = s.battery.soc + "%";
  $("batA").textContent = fmt(s.battery.a);
  $("batW").textContent = fmt(s.battery.w, 0);
  $("batState").textContent = s.battery.state;
  $("charging").textContent = s.battery.charging;
  $("batT").textContent = fmt(s.battery.temp);
  $("pvW").textContent = fmt(s.pv.w, 0);
  $("pvV").textContent = fmt(s.pv.v);
  $("pvA").textContent = fmt(s.pv.a);
  $("loadW").textContent = fmt(s.load.w, 0);
  $("loadV").textContent = fmt(s.load.v);
  $("loadA").textContent = fmt(s.load.a);
  $("devT").textContent = fmt(s.deviceTemp);
}

function connect() {
  const ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onopen = () => { $("conn").textContent = "live"; $("conn").classList.add("ok"); };
  ws.onmessage = e => render(JSON.parse(e.data));
  ws.onclose = () => {
    $("conn").textContent = "reconnecting…"; $("conn").classList.remove("ok");
    setTimeout(connect, 2000);
  };
}
connect();
</script>
</body>
</html>
)HTML";
