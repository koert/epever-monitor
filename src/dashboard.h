#pragma once

// Single-page phone dashboard, served from flash at "/".
// Live data and settings arrive over the WebSocket at /ws as JSON
// (see web.cpp statusJson() / settingsJson()).
static const char DASHBOARD_HTML[] = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Camper solar</title>
<style>
  :root { --bg:#f3f5f7; --card:#fff; --text:#1c2329; --muted:#6b7680; --line:#e3e7eb; --ok:#2e7d32; --warn:#c62828; --accent:#1565c0; }
  @media (prefers-color-scheme: dark) {
    :root { --bg:#12161a; --card:#1d2329; --text:#e6eaee; --muted:#8a96a1; --line:#2c343b; --ok:#66bb6a; --warn:#ef5350; --accent:#64b5f6; }
  }
  * { box-sizing:border-box; }
  body { margin:0; font-family:system-ui,-apple-system,sans-serif; background:var(--bg); color:var(--text); }
  header { display:flex; justify-content:space-between; align-items:center; padding:14px 16px 8px; max-width:720px; margin:0 auto; }
  h1 { font-size:1.15rem; margin:0; }
  #conn { font-size:.8rem; color:var(--muted); }
  #conn::before { content:"●"; margin-right:5px; color:var(--warn); }
  #conn.ok::before { color:var(--ok); }
  nav { display:flex; gap:4px; max-width:720px; margin:0 auto 12px; padding:0 12px; }
  nav button { flex:1; font:inherit; font-weight:600; padding:10px; border:0; border-radius:10px; background:transparent; color:var(--muted); cursor:pointer; }
  nav button.active { background:var(--card); color:var(--text); box-shadow:0 1px 3px rgba(0,0,0,.08); }
  .tab { display:none; gap:12px; padding:0 12px 20px; max-width:720px; margin:0 auto; }
  .tab.active { display:grid; }
  #live { grid-template-columns:repeat(auto-fit,minmax(160px,1fr)); }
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
  .alert { display:none; background:var(--warn); color:#fff; }
  .stale .big, .stale .mid { opacity:.4; }
  table { width:100%; border-collapse:collapse; margin-top:6px; }
  td { padding:7px 0; border-top:1px solid var(--line); font-size:.95rem; }
  td:last-child { text-align:right; font-variant-numeric:tabular-nums; font-weight:600; }
  tr:first-child td { border-top:0; }
  .toolbar { display:flex; justify-content:space-between; align-items:center; gap:8px; }
  .toolbar button { font:inherit; font-weight:600; padding:8px 14px; border:1px solid var(--line); border-radius:10px; background:var(--card); color:var(--accent); cursor:pointer; }
  .note { font-size:.8rem; color:var(--muted); }
  #setGroups { display:grid; gap:12px; }
  .seg { display:flex; gap:4px; background:var(--bg); border-radius:10px; padding:4px; margin-top:10px; }
  .seg button { flex:1; font:inherit; font-weight:600; padding:10px; border:0; border-radius:8px; background:transparent; color:var(--muted); cursor:pointer; }
  .seg button.active { background:var(--accent); color:#fff; }
  .seg button:disabled { cursor:default; opacity:.6; }
  .seg button.active:disabled { opacity:1; }
  #modeMsg { margin-top:8px; }
  #modeMsg.ok { color:var(--ok); }
  #modeMsg.err { color:var(--warn); }
</style>
</head>
<body>
<header><h1>Camper solar</h1><span id="conn">connecting…</span></header>
<nav>
  <button class="active" data-tab="live">Monitoring</button>
  <button data-tab="settings">Settings</button>
</nav>

<main id="live" class="tab active">
  <div class="card wide alert" id="alert"></div>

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

<main id="settings" class="tab">
  <div class="toolbar">
    <span class="note" id="setAge">Not read yet</span>
    <button id="refresh">Refresh</button>
  </div>
  <div class="card alert" id="setAlert"></div>
  <div class="card">
    <div class="row"><span class="label">Charge mode</span><span class="note" id="modeNow">–</span></div>
    <div class="seg" id="modeSeg"></div>
    <div class="note" id="modeMsg"></div>
  </div>
  <div id="setGroups"></div>
  <div class="note">Values as stored in the charge controller. Only the charge mode switch changes them.</div>
</main>

<script>
const $ = id => document.getElementById(id);
const fmt = (v, d = 1) => (typeof v === "number" ? v.toFixed(d) : "–");
let ws;

// ---- tabs ----
document.querySelectorAll("nav button").forEach(b => b.onclick = () => {
  document.querySelectorAll("nav button").forEach(x => x.classList.toggle("active", x === b));
  document.querySelectorAll(".tab").forEach(t => t.classList.toggle("active", t.id === b.dataset.tab));
});

// ---- live ----
function renderStatus(s) {
  const alert = $("alert");
  if (!s.valid) {
    alert.style.display = "block";
    alert.textContent = s.error
      ? `No answer from charge controller (Modbus error 0x${s.error.toString(16).toUpperCase()})`
      : "Waiting for charge controller…";
  } else {
    alert.style.display = "none";
  }
  $("live").classList.toggle("stale", !s.valid);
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

// ---- settings ----
const pick = (map, v) => (v === null || v === undefined) ? "Not supported" : (map[v] ?? `Unknown (${v})`);
const BATTERY_TYPES = { 0: "User defined", 1: "Sealed (AGM)", 2: "Gel", 3: "Flooded" };
const RATED_VOLTAGE = { 0: "Auto", 1: "12 V", 2: "24 V" };
const LOAD_MODES = { 0: "Manual", 1: "Light on/off", 2: "Light on + timer", 3: "Time control" };
const MGMT_MODES = { 0: "Voltage compensation", 1: "SOC" };
const volt = v => fmt(v, 2) + " V";
const minutes = v => (v === null || v === undefined) ? "Not supported" : v + " min";

const GROUPS = [
  ["Battery", [
    ["Battery type", s => pick(BATTERY_TYPES, s.batteryType)],
    ["Capacity", s => s.capacityAh + " Ah"],
    ["System voltage", s => pick(RATED_VOLTAGE, s.ratedVoltageCode)],
    ["Temperature compensation", s => fmt(s.tempCompensation, 2) + " mV/°C/2V"],
    ["Battery management", s => pick(MGMT_MODES, s.batteryManagementMode)],
  ]],
  ["Charging", [
    ["Over-voltage disconnect", s => volt(s.overVoltageDisconnect)],
    ["Charging limit", s => volt(s.chargingLimit)],
    ["Over-voltage reconnect", s => volt(s.overVoltageReconnect)],
    ["Equalize", s => volt(s.equalizeVoltage)],
    ["Boost", s => volt(s.boostVoltage)],
    ["Float", s => volt(s.floatVoltage)],
    ["Boost reconnect", s => volt(s.boostReconnect)],
    ["Equalize duration", s => minutes(s.equalizeDurationMin)],
    ["Boost duration", s => minutes(s.boostDurationMin)],
  ]],
  ["Discharging", [
    ["Low-voltage reconnect", s => volt(s.lowVoltageReconnect)],
    ["Under-voltage warning reconnect", s => volt(s.underVoltageWarningReconnect)],
    ["Under-voltage warning", s => volt(s.underVoltageWarning)],
    ["Low-voltage disconnect", s => volt(s.lowVoltageDisconnect)],
    ["Discharging limit", s => volt(s.dischargingLimit)],
  ]],
  ["Load", [
    ["Load control mode", s => pick(LOAD_MODES, s.loadControlMode)],
  ]],
];

// ---- charge mode ----
let modeBusy = false;
function renderMode(s) {
  const seg = $("modeSeg");
  seg.replaceChildren();
  const profiles = s.profiles || [];
  const current = profiles.find(p => p.id === s.mode);
  $("modeNow").textContent = !s.valid ? "–" : current ? current.name : "Custom values";
  const userType = s.valid && s.batteryType === 0;
  for (const p of profiles) {
    const b = document.createElement("button");
    b.textContent = p.name;
    b.classList.toggle("active", p.id === s.mode);
    b.disabled = modeBusy || !userType || p.id === s.mode;
    b.onclick = () => switchMode(p);
    seg.appendChild(b);
  }
  if (s.valid && !userType && !modeBusy) {
    setModeMsg("Battery type must be \"User\" on the controller to switch modes.", "err");
  }
}

function setModeMsg(text, cls) {
  const m = $("modeMsg");
  m.textContent = text;
  m.className = "note " + (cls || "");
}

function switchMode(p) {
  if (!ws || ws.readyState !== WebSocket.OPEN) return;
  const lines = [
    `Switch the charge controller to ${p.name} mode?`, "",
    `Equalize: ${p.equalize.toFixed(2)} V`,
    `Boost: ${p.boost.toFixed(2)} V`,
    `Float: ${p.float.toFixed(2)} V`,
    `Boost reconnect: ${p.boostReconnect.toFixed(2)} V`,
    `Boost duration: ${p.boostDurationMin} min`,
  ];
  if (!confirm(lines.join("\n"))) return;
  modeBusy = true;
  ws.send("setMode:" + p.id);
  document.querySelectorAll("#modeSeg button").forEach(b => b.disabled = true);
  setModeMsg(`Switching to ${p.name}…`);
}

function renderModeResult(r) {
  modeBusy = false;
  setModeMsg(r.message, r.ok ? "ok" : "err");
}

let settingsReadAt = 0;
function renderSettings(s) {
  renderMode(s);
  const alert = $("setAlert");
  $("refresh").disabled = false;
  $("refresh").textContent = "Refresh";
  if (!s.valid) {
    alert.style.display = s.error ? "block" : "none";
    alert.textContent = `Could not read settings (Modbus error 0x${(s.error || 0).toString(16).toUpperCase()})`;
    if (!s.error) $("setAge").textContent = "Not read yet";
    return;
  }
  alert.style.display = "none";
  settingsReadAt = Date.now() - (s.ageMs > 0 ? s.ageMs : 0);
  updateAge();

  const root = $("setGroups");
  root.replaceChildren();
  for (const [title, rows] of GROUPS) {
    const card = document.createElement("div");
    card.className = "card";
    card.innerHTML = `<div class="label">${title}</div><table></table>`;
    const table = card.querySelector("table");
    for (const [name, value] of rows) {
      const tr = table.insertRow();
      tr.insertCell().textContent = name;
      tr.insertCell().textContent = value(s);
    }
    root.appendChild(card);
  }
}

function updateAge() {
  if (!settingsReadAt) return;
  const sec = Math.round((Date.now() - settingsReadAt) / 1000);
  $("setAge").textContent = sec < 60 ? "Read just now" : `Read ${Math.round(sec / 60)} min ago`;
}
setInterval(updateAge, 15000);

$("refresh").onclick = () => {
  if (!ws || ws.readyState !== WebSocket.OPEN) return;
  ws.send("refreshSettings");
  $("refresh").disabled = true;
  $("refresh").textContent = "Reading…";
};

// ---- connection ----
function connect() {
  ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onopen = () => { $("conn").textContent = "live"; $("conn").classList.add("ok"); };
  ws.onmessage = e => {
    const msg = JSON.parse(e.data);
    if (msg.type === "settings") renderSettings(msg);
    else if (msg.type === "modeResult") renderModeResult(msg);
    else renderStatus(msg);
  };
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
