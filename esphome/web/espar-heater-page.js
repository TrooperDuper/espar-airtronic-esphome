// The board's own web page (http://<board>/) for espar-heater-cohabitation.yaml.
// Stored in the firmware (web_server: js_include), so it also works without Internet.
// It talks to ESPHome's web server: live values on /events, orders by POST.
// https://github.com/flori4n/espar-airtronic-esphome — MIT
(() => {
const BASE = window.ESPAR_BASE || "";   // for a preview from a PC: window.ESPAR_BASE = "http://<board>"
const L = (navigator.language || "en").slice(0, 2);
const T = ({
 fr: {title: "Chauffage", refresh: "Actualiser", off: "Arrêt", heat: "Chauffe", fan: "Ventilation", sp: "Consigne",
  inside: "Intérieur", run: "Durée", left: "Reste", noEnd: "sans fin", measures: "Mesures", timers: "Minuteries de la télécommande",
  timersHint: "Lecture seule ici : elles se règlent sur la télécommande ou dans Home Assistant.", frost: "Hors-gel",
  frostHint: "Sous « Allumer sous », la carte lance une chauffe à 8 °C jusqu'à « Éteindre à ». Elle ne touche jamais une chauffe lancée à la main.",
  adv: "Réglages et diagnostic", online: "Carte en ligne", offline: "Carte injoignable", sent: "Envoyé", fail: "Non envoyé",
  unlimited: "Infini", none: "Aucun", on: "Allumée", offS: "Éteinte", fault: "Défaut", minus: "Baisser d'un degré", plus: "Monter d'un degré",
  st: {IDLE: "En veille", HEATING: "Chauffe", STARTUP: "Démarrage", INIT: "Initialisation", FAN: "Ventilation", COOLDOWN: "Refroidissement",
   STOPPING: "Arrêt en cours", WAKING: "Réveil", FAULT: "Défaut", UNKNOWN: "Inconnu"},
  coh: {Off: "Cohabitation coupée : la carte écoute seulement", "No remote": "La télécommande ne répond pas",
   Mismatch: "MISMATCH sur la télécommande : valider « OK : Regroup »", Refused: "Demande refusée par la télécommande"},
  ph: {Off: "Arrêt", Startup: "Démarrage", "Pre-glow": "Préchauffage bougie", Ignition: "Allumage", "Flame ramp-up": "Montée de flamme",
   Burning: "Combustion", Cooldown: "Refroidissement", "Control pause": "Pause de régulation", Ventilation: "Ventilation",
   "Warm-up": "Montée en température", "Warm-up (restart)": "Montée en température (redémarrage)", "Cooldown before pause": "Refroidissement avant pause"},
  w: [[/\bMon\b/g, "lun"], [/\bTue\b/g, "mar"], [/\bWed\b/g, "mer"], [/\bThu\b/g, "jeu"], [/\bFri\b/g, "ven"], [/\bSat\b/g, "sam"], [/\bSun\b/g, "dim"],
   [/\bEvery day\b/gi, "tous les jours"], [/\bheat\b/g, "chauffe"], [/\bfan\b/g, "ventilation"], [/, off$/, ", inactive"], [/, on$/, ", active"],
   [/^Not set$/, "Pas réglée"], [/^Set \((.*) when last set\)$/, "Réglée ($1 au dernier réglage)"], [/(\d) C\b/g, "$1 °C"]],
  n: {"Remote room temperature": "Intérieur (télécommande)", "Regulating temperature": "Mesure du chauffage", "Flame sensor temperature": "Capteur de flamme",
   "Supply voltage": "Tension", "Fuel rate": "Consommation", "Blower": "Ventilateur", "Combustion phase": "Phase", "Flame": "Flamme",
   "Fault memory": "Codes défaut en mémoire", "Operating hours": "Heures de marche", "Start count": "Démarrages", "Fuel used (total)": "Gasoil consommé",
   "Frost protection": "Hors-gel", "Frost protection start below": "Allumer sous", "Frost protection stop at": "Éteindre à",
   "Timer 1": "Minuterie 1", "Timer 2": "Minuterie 2", "Timer 3": "Minuterie 3", "Remote clock": "Horloge de la télécommande"}},
 de: {title: "Heizung", refresh: "Aktualisieren", off: "Aus", heat: "Heizen", fan: "Lüften", sp: "Sollwert",
  inside: "Innen", run: "Laufzeit", left: "Rest", noEnd: "ohne Ende", measures: "Messwerte", timers: "Timer des Bedienteils",
  timersHint: "Hier nur Anzeige: Einstellen am Bedienteil oder in Home Assistant.", frost: "Frostschutz",
  frostHint: "Unter „Ein unter“ startet die Platine das Heizen auf 8 °C bis „Aus bei“. Ein von Hand gestarteter Lauf wird nie verändert.",
  adv: "Einstellungen und Diagnose", online: "Platine online", offline: "Platine nicht erreichbar", sent: "Gesendet", fail: "Nicht gesendet",
  unlimited: "Unbegrenzt", none: "Keine", on: "An", offS: "Aus", fault: "Fehler", minus: "Ein Grad weniger", plus: "Ein Grad mehr",
  st: {IDLE: "Bereit", HEATING: "Heizen", STARTUP: "Start", INIT: "Initialisierung", FAN: "Lüften", COOLDOWN: "Nachlauf",
   STOPPING: "Stoppt", WAKING: "Wacht auf", FAULT: "Fehler", UNKNOWN: "Unbekannt"},
  coh: {Off: "Kohabitation aus: die Platine hört nur zu", "No remote": "Das Bedienteil antwortet nicht",
   Mismatch: "MISMATCH am Bedienteil: „OK: Regroup“ bestätigen", Refused: "Anfrage vom Bedienteil abgelehnt"},
  ph: {Off: "Aus", Startup: "Start", "Pre-glow": "Vorglühen", Ignition: "Zündung", "Flame ramp-up": "Flammenaufbau",
   Burning: "Verbrennung", Cooldown: "Nachlauf", "Control pause": "Regelpause", Ventilation: "Lüften",
   "Warm-up": "Aufheizen", "Warm-up (restart)": "Aufheizen (Neustart)", "Cooldown before pause": "Nachlauf vor Pause"},
  w: [[/\bMon\b/g, "Mo"], [/\bTue\b/g, "Di"], [/\bWed\b/g, "Mi"], [/\bThu\b/g, "Do"], [/\bFri\b/g, "Fr"], [/\bSat\b/g, "Sa"], [/\bSun\b/g, "So"],
   [/\bEvery day\b/gi, "täglich"], [/\bheat\b/g, "Heizen"], [/\bfan\b/g, "Lüften"], [/, off$/, ", inaktiv"], [/, on$/, ", aktiv"],
   [/^Not set$/, "Nicht gestellt"], [/^Set \((.*) when last set\)$/, "Gestellt ($1 beim letzten Stellen)"], [/(\d) C\b/g, "$1 °C"]],
  n: {"Remote room temperature": "Innen (Bedienteil)", "Regulating temperature": "Messung der Heizung", "Flame sensor temperature": "Flammfühler",
   "Supply voltage": "Spannung", "Fuel rate": "Verbrauch", "Blower": "Gebläse", "Combustion phase": "Phase", "Flame": "Flamme",
   "Fault memory": "Fehlerspeicher", "Operating hours": "Betriebsstunden", "Start count": "Starts", "Fuel used (total)": "Diesel verbraucht",
   "Frost protection": "Frostschutz", "Frost protection start below": "Ein unter", "Frost protection stop at": "Aus bei",
   "Timer 1": "Timer 1", "Timer 2": "Timer 2", "Timer 3": "Timer 3", "Remote clock": "Uhr des Bedienteils"}}
})[L] || {title: "Heater", refresh: "Refresh", off: "Off", heat: "Heat", fan: "Fan", sp: "Setpoint",
  inside: "Inside", run: "Run time", left: "Left", noEnd: "no end", measures: "Readings", timers: "Timers of the remote",
  timersHint: "Shown only here: set them on the remote or in Home Assistant.", frost: "Frost protection",
  frostHint: "Below \"Start below\" the board starts a heat run at 8 °C until \"Stop at\". It never touches a run started by hand.",
  adv: "Settings and diagnostics", online: "Board online", offline: "Board unreachable", sent: "Sent", fail: "Not sent",
  unlimited: "Unlimited", none: "None", on: "On", offS: "Off", fault: "Fault", minus: "One degree less", plus: "One degree more",
  st: {IDLE: "Idle", HEATING: "Heating", STARTUP: "Starting", INIT: "Initialising", FAN: "Fan", COOLDOWN: "Cooling down",
   STOPPING: "Stopping", WAKING: "Waking up", FAULT: "Fault", UNKNOWN: "Unknown"},
  coh: {Off: "Cohabitation off: the board only listens", "No remote": "The remote does not answer",
   Mismatch: "MISMATCH on the remote: confirm \"OK: Regroup\"", Refused: "Request refused by the remote"},
  ph: {}, w: [[/(\d) C\b/g, "$1 °C"]], n: {}};
const nm = n => T.n[n] || n;
const words = s => T.w.reduce((a, [re, to]) => a.replace(re, to), String(s));   // the firmware's English texts

const CSS = `
:root{--bg:#120c0a;--ink:#f3ebe5;--mute:#a8998f;--card:#1d1411;--line:#33261f;--soft:#271c18;--flame:#ff5a1f;--flame2:#ffb03a;--frost:#8fd3ee;--ok:#6fcf97;--bad:#ff6b5b}
*{box-sizing:border-box}
html{background:var(--bg);color:var(--ink);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;-webkit-text-size-adjust:100%}
body{margin:0;padding:16px 14px 40px}
main{max-width:720px;margin:0 auto;display:grid;gap:14px}
header{display:flex;align-items:center;gap:10px}
h1{font-size:1.35rem;margin:0;flex:1;font-weight:650;letter-spacing:.01em}
h2{font-size:.78rem;margin:0 0 10px;color:var(--mute);text-transform:uppercase;letter-spacing:.09em;font-weight:600}
.dot{width:10px;height:10px;border-radius:50%;background:var(--bad);flex:none}
.dot.up{background:var(--ok)}
button{font:inherit;color:inherit;cursor:pointer;border:1px solid var(--line);background:var(--soft);border-radius:12px;padding:10px 14px;min-height:44px}
button:active{transform:translateY(1px)}
button:focus-visible{outline:2px solid var(--flame2);outline-offset:2px}
.card{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:16px}
.hero{display:grid;gap:14px;justify-items:center;text-align:center;background:radial-gradient(120% 90% at 50% 0%,var(--glow,rgba(255,120,60,.10)),transparent 70%),var(--card)}
.hero[data-m=heat]{--glow:rgba(255,96,31,.34)}
.hero[data-m=fan]{--glow:rgba(143,211,238,.20)}
.state{font-size:1rem;color:var(--mute);min-height:1.5em}
.state b{color:var(--ink);font-weight:600}
.sprow{display:flex;align-items:center;gap:18px}
.sp{font-size:4.4rem;line-height:1;font-weight:700;font-variant-numeric:tabular-nums;min-width:3.2ch}
.sp small{font-size:1.4rem;color:var(--mute);font-weight:500;margin-left:2px}
.step{width:56px;height:56px;border-radius:50%;font-size:1.7rem;line-height:1;padding:0}
.sub{color:var(--mute);font-size:.95rem}
.seg{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;width:100%}
.seg button[aria-pressed=true]{border-color:var(--ink);background:#3a2a23}
.seg button.heat[aria-pressed=true]{border-color:var(--flame);background:#3d1a10;color:#ffd9c7}
.seg button.fan[aria-pressed=true]{border-color:var(--frost);background:#152a33;color:#d7f1fb}
.chips{display:flex;flex-wrap:wrap;gap:8px;justify-content:center}
.chips button{padding:8px 12px;min-height:40px;border-radius:999px;font-size:.92rem}
.chips button[aria-pressed=true]{border-color:var(--flame2);color:var(--flame2)}
.warn{background:#3a1512;border:1px solid var(--bad);border-radius:12px;padding:10px 12px;color:#ffd6d0}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:10px}
.tile{background:var(--soft);border-radius:12px;padding:10px 12px;min-width:0}
.tile span{display:block;color:var(--mute);font-size:.8rem}
.tile b{font-weight:600;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
.rows{display:grid;gap:8px}
.row{display:flex;align-items:center;gap:10px;justify-content:space-between;background:var(--soft);border-radius:12px;padding:10px 12px;min-height:48px}
.row{flex-wrap:wrap}
.row>span{color:var(--mute);font-size:.9rem;flex:1 1 9em;min-width:0}
.row>b{font-weight:600;text-align:right;overflow-wrap:anywhere;font-variant-numeric:tabular-nums;flex:0 1 auto;max-width:100%}
.row.long{display:grid;gap:2px;justify-content:stretch}
.row.long>b{text-align:left}
.row .num{display:flex;align-items:center;gap:8px}
.row .num button{width:40px;min-height:40px;padding:0;border-radius:50%}
.sw{width:52px;min-height:30px;height:30px;border-radius:999px;padding:0;position:relative;background:#3a2c26;border-color:var(--line);flex:none}
.sw::after{content:"";position:absolute;top:3px;left:3px;width:22px;height:22px;border-radius:50%;background:var(--mute);transition:transform .15s}
.sw[aria-checked=true]{background:#7a3415;border-color:var(--flame)}
.sw[aria-checked=true]::after{transform:translateX(22px);background:#fff}
.hint{color:var(--mute);font-size:.85rem;margin:0 0 10px}
details summary{cursor:pointer;color:var(--mute);font-size:.78rem;text-transform:uppercase;letter-spacing:.09em;font-weight:600;min-height:28px}
details[open] summary{margin-bottom:10px}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#000c;border:1px solid var(--line);border-radius:999px;padding:8px 16px;font-size:.9rem;opacity:0;transition:opacity .2s;pointer-events:none}
#toast.show{opacity:1}
@media (max-width:420px){.sp{font-size:3.6rem}.sprow{gap:10px}}
@media (prefers-reduced-motion:reduce){*{transition:none!important}}
`;

const E = {};                 // every entity seen: id ("domain/Name") → last event
let spPending = null, spTimer = 0, lastSeen = 0;
const $ = id => document.getElementById(id);
const esc = s => String(s).replace(/[&<>"]/g, c => ({"&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;"}[c]));
const val = name => { const e = E[name]; return e ? e.value : undefined; };
const txt = name => {
  const e = E[name]; if (!e || e.state == null || e.state === "NA" || e.state === "") return "–";
  if (name === "text_sensor/Combustion phase") return T.ph[e.state] || e.state;
  return /^text_sensor\/(Timer \d|Remote clock)$/.test(name) ? words(e.state) : e.state;
};

function toast(m) { const t = $("toast"); t.textContent = m; t.classList.add("show"); clearTimeout(toast.t); toast.t = setTimeout(() => t.classList.remove("show"), 1800); }
function post(id, action, query) {
  const [d, ...n] = id.split("/");
  return fetch(`${BASE}/${d}/${encodeURIComponent(n.join("/"))}/${action}${query ? "?" + query : ""}`, {method: "POST"})
    .then(r => { if (!r.ok) throw 0; }).catch(() => toast(T.fail));
}

function page() {
  const m = document.createElement("meta"); m.name = "viewport"; m.content = "width=device-width,initial-scale=1"; document.head.append(m);
  const s = document.createElement("style"); s.textContent = CSS; document.head.append(s);
  document.documentElement.lang = T.n["Blower"] ? L : "en";
  document.body.innerHTML = `<main>
 <header><span class="dot" id="dot" role="img" aria-label="${T.offline}"></span><h1 id="title">${T.title}</h1>
  <button id="refresh" type="button">${T.refresh}</button></header>
 <div id="warn" class="warn" role="alert" hidden></div>
 <section class="card hero" id="hero" data-m="off">
  <div class="state" id="state" aria-live="polite"></div>
  <div class="sprow"><button class="step" id="minus" type="button" aria-label="${T.minus}">−</button>
   <div><div class="sp"><span id="sp">–</span><small>°C</small></div><div class="sub">${T.sp}</div></div>
   <button class="step" id="plus" type="button" aria-label="${T.plus}">+</button></div>
  <div class="sub" id="inside"></div>
  <div class="seg" role="group" aria-label="Mode">
   <button type="button" data-v="OFF" aria-pressed="false">${T.off}</button>
   <button type="button" data-v="HEAT" class="heat" aria-pressed="false">${T.heat}</button>
   <button type="button" data-v="FAN_ONLY" class="fan" aria-pressed="false">${T.fan}</button></div>
  <div><h2>${T.run}</h2><div class="chips" id="durs" role="group" aria-label="${T.run}"></div></div>
 </section>
 <section class="card"><h2>${T.measures}</h2><div class="grid" id="measures"></div></section>
 <section class="card"><h2>${T.timers}</h2><p class="hint">${T.timersHint}</p><div class="rows" id="timers"></div></section>
 <section class="card" id="frostbox" hidden><h2>${T.frost}</h2><p class="hint">${T.frostHint}</p><div class="rows" id="frost"></div></section>
 <details class="card"><summary>${T.adv}</summary><div class="rows" id="adv"></div></details>
</main><div id="toast" role="status"></div>`;

  $("refresh").onclick = () => post("button/Refresh", "press").then(() => toast(T.sent));
  const step = d => {
    const c = E["climate/Heater"]; if (!c) return;
    const cur = spPending != null ? spPending : Math.round(parseFloat(c.target_temperature));
    spPending = Math.max(+c.min_temp || 8, Math.min(+c.max_temp || 35, (isNaN(cur) ? 20 : cur) + d));
    $("sp").textContent = spPending;
    clearTimeout(spTimer);
    spTimer = setTimeout(() => { const v = spPending; post("climate/Heater", "set", "target_temperature=" + v).then(() => { setTimeout(() => { spPending = null; draw(); }, 4000); }); }, 700);
  };
  $("minus").onclick = () => step(-1);
  $("plus").onclick = () => step(1);
  document.querySelectorAll(".seg button").forEach(b => b.onclick = () => {
    const c = E["climate/Heater"], sp = spPending != null ? spPending : c && parseFloat(c.target_temperature);
    post("climate/Heater", "set", "mode=" + b.dataset.v + (b.dataset.v === "HEAT" && sp ? "&target_temperature=" + sp : "")).then(() => toast(T.sent));
  });
  document.body.addEventListener("click", ev => {
    const b = ev.target.closest("[data-act]"); if (!b) return;
    const id = b.dataset.id, a = b.dataset.act;
    if (a === "toggle") post(id, b.getAttribute("aria-checked") === "true" ? "turn_off" : "turn_on");
    else if (a === "press") post(id, "press").then(() => toast(T.sent));
    else if (a === "opt") post(id, "set", "option=" + encodeURIComponent(b.dataset.v));
    else if (a === "num") { const e = E[id], st = +e.step || 1, v = Math.max(+e.min_value, Math.min(+e.max_value, (+e.value || 0) + st * +b.dataset.v)); post(id, "set", "value=" + v); }
  });
}

const MEASURES = ["sensor/Remote room temperature", "sensor/Regulating temperature", "sensor/Flame sensor temperature", "binary_sensor/Flame",
  "text_sensor/Combustion phase", "sensor/Blower", "sensor/Supply voltage", "sensor/Fuel rate", "sensor/Fuel used (total)",
  "sensor/Operating hours", "sensor/Start count", "text_sensor/Fault memory"];
const TIMERS = ["text_sensor/Timer 1", "text_sensor/Timer 2", "text_sensor/Timer 3", "text_sensor/Remote clock"];
const FROST = ["switch/Frost protection", "number/Frost protection start below", "number/Frost protection stop at"];
const PLACED = new Set([...MEASURES, ...TIMERS, ...FROST, "climate/Heater", "select/Run time", "button/Refresh", "text_sensor/Heater state",
  "text_sensor/Heater fault", "text_sensor/Cohabitation status", "sensor/Remaining time", "binary_sensor/Frost protection running"]);

function control(id) {            // one line for any entity, by its kind
  const e = E[id], d = id.split("/")[0], name = esc(nm(id.slice(d.length + 1)));
  if (d === "switch") return `<div class="row"><span>${name}</span><button class="sw" type="button" role="switch" aria-checked="${e.value ? "true" : "false"}" aria-label="${name}" data-act="toggle" data-id="${esc(id)}"></button></div>`;
  if (d === "button") return `<div class="row"><span>${name}</span><button type="button" data-act="press" data-id="${esc(id)}">OK</button></div>`;
  if (d === "number") return `<div class="row"><span>${name}</span><div class="num"><button type="button" data-act="num" data-v="-1" data-id="${esc(id)}" aria-label="${name} −">−</button><b>${esc(e.state)}</b><button type="button" data-act="num" data-v="1" data-id="${esc(id)}" aria-label="${name} +">+</button></div></div>`;
  return `<div class="row${TIMERS.includes(id) ? " long" : ""}"><span>${name}</span><b>${esc(d === "binary_sensor" ? (e.value ? T.on : T.offS) : txt(id))}</b></div>`;
}
const tile = id => E[id] ? `<div class="tile"><span>${esc(nm(id.split("/").slice(1).join("/")))}</span><b>${esc(id.startsWith("binary_sensor/") ? (E[id].value ? T.on : T.offS) : txt(id))}</b></div>` : "";
function put(id, html) { const el = $(id); if (el.dataset.h !== html) { el.dataset.h = html; el.innerHTML = html; } }   // no redraw without change: keeps focus

function draw() {
  const c = E["climate/Heater"] || {}, mode = (c.mode || "OFF").toUpperCase();
  $("hero").dataset.m = mode === "HEAT" ? "heat" : mode === "FAN_ONLY" ? "fan" : "off";
  document.querySelectorAll(".seg button").forEach(b => b.setAttribute("aria-pressed", b.dataset.v === mode ? "true" : "false"));
  if (spPending == null) { const t = parseFloat(c.target_temperature); $("sp").textContent = isNaN(t) ? "–" : Math.round(t); }
  const room = val("sensor/Remote room temperature"), cur = parseFloat(c.current_temperature);
  const inside = typeof room === "number" ? room : cur;
  $("inside").textContent = isNaN(inside) || inside == null ? "" : `${T.inside} ${Math.round(inside)} °C`;

  const st = String(val("text_sensor/Heater state") || "").toUpperCase(), fault = val("text_sensor/Heater fault");
  const left = E["sensor/Remaining time"], lv = left && left.value;
  let s = st ? `<b>${esc(T.st[st] || st)}</b>` : "";
  if (mode !== "OFF") s += " · " + (typeof lv === "number" && lv > 0 ? `${T.left} ${lv >= 60 ? Math.floor(lv / 60) + " h " + String(lv % 60).padStart(2, "0") : lv + " min"}` : T.noEnd);
  if (fault && !/^(none|no fault|ok|0)?$/i.test(String(fault))) s += ` · <span style="color:var(--bad)">${T.fault} ${esc(fault)}</span>`;
  put("state", s);

  const coh = val("text_sensor/Cohabitation status"), w = $("warn");
  w.hidden = !(coh && T.coh[coh]); if (!w.hidden) w.textContent = T.coh[coh];

  const sel = E["select/Run time"];
  if (sel && sel.option) put("durs", sel.option.map(o => `<button type="button" data-act="opt" data-id="select/Run time" data-v="${esc(o)}" aria-pressed="${o === sel.value ? "true" : "false"}">${esc(o === "Unlimited" ? T.unlimited : o)}</button>`).join(""));

  put("measures", MEASURES.map(tile).join(""));
  put("timers", TIMERS.filter(i => E[i]).map(control).join(""));
  const fr = FROST.filter(i => E[i]); $("frostbox").hidden = !fr.length; put("frost", fr.map(control).join(""));
  put("adv", Object.keys(E).filter(i => !PLACED.has(i)).sort((a, b) => {
    const o = d => ["switch", "button", "number", "select"].indexOf(d.split("/")[0]) + 1 || 9; return o(a) - o(b) || a.localeCompare(b); }).map(control).join(""));
}

function listen() {
  const es = new EventSource(BASE + "/events");
  const up = on => { const d = $("dot"); d.classList.toggle("up", on); d.setAttribute("aria-label", on ? T.online : T.offline); };
  es.addEventListener("ping", ev => { lastSeen = Date.now(); up(true); try { const p = JSON.parse(ev.data); if (p.title) { $("title").textContent = p.title; document.title = p.title; } } catch (e) {} });
  es.addEventListener("state", ev => {
    lastSeen = Date.now(); up(true);
    let d; try { d = JSON.parse(ev.data); } catch (e) { return; }
    if (!d.id) return;
    E[d.id] = Object.assign(E[d.id] || {}, d);       // the first event carries the details (options, min, max)
    clearTimeout(listen.t); listen.t = setTimeout(draw, 60);
  });
  es.onerror = () => up(false);
  setInterval(() => { if (Date.now() - lastSeen > 45000) up(false); }, 5000);
}

page(); draw(); listen();
})();
