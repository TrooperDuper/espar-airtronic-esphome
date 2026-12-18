// Lovelace card for an Espar / Eberspächer Airtronic run by espar-heater-cohabitation.yaml
// (the ESP32 as CAN control unit 2 next to an EasyStart Pro).
// https://github.com/flori4n/espar-airtronic-esphome — MIT
//
//   type: custom:espar-heater-card
//   prefix: espar_heater      # optional: entity ID prefix (found by itself when there is one heater)
//   title: Van heater         # optional
//   language: en              # optional: fr | en | de (default: the Home Assistant profile language)
const I18N = {
 fr: {
  loc: "fr-CH", title: "Chauffage",
  refreshTip: "Réveille le bus CAN et relit le chauffage une fois", refresh: "Actualiser", waking: "Réveil du bus…",
  woke: "Bus CAN réveillé : les valeurs arrivent.", refreshFail: "Actualisation impossible.",
  dial: "Consigne de température", minus: "Baisser la consigne d'un degré", plus: "Monter la consigne d'un degré", degrees: "degrés",
  mode: "Mode", modeGroup: "Mode du chauffage", off: "Arrêt", heat: "Chauffe", fan: "Ventilation",
  duration: "Durée", durGroup: "Durée de chauffe", infinite: "Infini",
  progTitle: "Programmation", progText: "Les 3 minuteries de ta télécommande. Modifie-les ici : la carte les écrit dans la télécommande.",
  frostTitle: "Hors-gel", frostText: "Quand l'intérieur descend sous « Allumer sous », la carte lance une chauffe à 8 °C jusqu'à « Éteindre à ». Elle contrôle la température une fois par heure et ne touche jamais une chauffe lancée à la main.",
  moreTitle: "Plus de mesures", moreText: "Lues par la carte quand le bus est réveillé.",
  haNotReady: "Home Assistant n'est pas prêt.", loading: "Chargement…", canDown: "Carte CAN injoignable", canUp: "Carte CAN en ligne",
  flame: "Flamme", fanS: "Ventilateur", hours: "Heures de marche", starts: "Démarrages", air: "Air aspiré", wifi: "Wi-Fi de la carte", mem: "Codes défaut en mémoire",
  lit: "Allumée", unlit: "Éteinte", none: "Aucun",
  fOn: "Activé", fOff: "Coupé", fHead: v => `Chauffe à 8 °C sous ${v} °C`, fSub: (hi, room) => `Arrêt à ${hi} °C · à l'intérieur : ${room}`,
  fNotSeen: "Pas encore vu : la carte doit être en ligne.", fToggle: "Activer le hors-gel", fLo: "Allumer sous", fHi: "Éteindre à",
  fMinus: "moins 0,5 °C", fPlus: "plus 0,5 °C", fFail: "Hors-gel : réglage non envoyé.", fPill: "Hors-gel activé",
  boardDown: "Carte injoignable", boardDownWhy: "La carte ne répond plus à Home Assistant", unknown: "État inconnu",
  st: {Idle:"En veille",Heating:"Chauffe",Startup:"Démarrage",Init:"Initialisation",Fan:"Ventilation",Cooldown:"Refroidissement",Stopping:"Arrêt en cours",Fault:"Défaut",Unknown:"Inconnu"},
  step: v => "Étape " + v + " (inconnue)",
  ph: {Off:"Arrêt",Startup:"Démarrage","Pre-glow":"Préchauffage bougie",Ignition:"Allumage","Flame ramp-up":"Montée de flamme",
   Burning:"Combustion",Cooldown:"Refroidissement","Control pause":"Pause de régulation",Ventilation:"Ventilation",
   "Warm-up":"Montée en température","Warm-up (restart)":"Montée en température (redémarrage)","Cooldown before pause":"Refroidissement avant pause"},
  offSp: "Arrêt · consigne", sp: "Consigne", inside: "Intérieur", fault: "Défaut : ",
  tRoom: "Intérieur (télécommande)", tReg: "Mesure du chauffage", tFlame: "Capteur de flamme", tVolt: "Tension", tLph: "Consommation",
  tFuel: "Gasoil consommé", tPhase: "Phase", tFault: "Défaut",
  coh: {"Off": "Cohabitation coupée (écoute seule)", "No remote": "Pas de réponse de la télécommande",
   "Mismatch": "MISMATCH sur la télécommande : valider le regroupement"},
  days: [["L","lun"],["M","mar"],["M","mer"],["J","jeu"],["V","ven"],["S","sam"],["D","dim"]],
  everyDay: "tous les jours", wk: "lun–ven", we: "sam–dim", noDay: "aucun jour",
  eDays: "Jours", preWk: "Lun–ven", preWe: "Week-end", preAll: "Tous les jours", eStart: "Départ", eSp: "Consigne",
  eSpDown: "Baisser la consigne", eSpUp: "Monter la consigne", eDur: "Durée", eDurDown: "Moins 5 minutes", eDurUp: "Plus 5 minutes",
  cancel: "Annuler", save: "Enregistrer dans la télécommande", timerOn: i => "Activer la minuterie " + i,
  close: "Fermer", edit: "Modifier", timer: i => "Minuterie " + i,
  notRead: "Pas encore lue : la télécommande l'envoie quand elle s'allume ou quand on la règle.",
  heatAt: c => "Chauffe " + c + " °C", sendingT: "envoi…", sentT: "envoyée à la télécommande", active: "active", inactive: "inactive",
  noCoh: "La carte n'est pas en cohabitation avec la télécommande (interrupteur « Cohabitation » coupé).",
  pickDay: "Choisis au moins un jour.", timerSent: i => "Minuterie " + i + " envoyée à la télécommande.", timerFail: "Minuterie non envoyée.",
  spSending: v => "Consigne " + v + " °C…", spSent: v => "Consigne envoyée : " + v + " °C", spFail: "Consigne non envoyée.",
  orderFail: "Ordre non envoyé.", durFail: "Durée non changée.", error: "erreur"
 },
 en: {
  loc: "en-GB", title: "Heater",
  refreshTip: "Wakes the CAN bus and reads the heater once", refresh: "Refresh", waking: "Waking the bus…",
  woke: "CAN bus awake: values are on their way.", refreshFail: "Refresh failed.",
  dial: "Temperature setpoint", minus: "Lower the setpoint by one degree", plus: "Raise the setpoint by one degree", degrees: "degrees",
  mode: "Mode", modeGroup: "Heater mode", off: "Off", heat: "Heat", fan: "Fan",
  duration: "Run time", durGroup: "Run time", infinite: "Unlimited",
  progTitle: "Timers", progText: "The 3 timers of your EasyStart Pro. Edit them here: the board writes them into the remote.",
  frostTitle: "Frost protection", frostText: "When it gets colder inside than “Start below”, the board starts heating at 8 °C until “Stop at”. It checks the temperature once an hour and never touches a run started by hand.",
  moreTitle: "More readings", moreText: "Read by the board while the bus is awake.",
  haNotReady: "Home Assistant is not ready.", loading: "Loading…", canDown: "CAN board unreachable", canUp: "CAN board online",
  flame: "Flame", fanS: "Fan", hours: "Operating hours", starts: "Starts", air: "Intake air", wifi: "Board Wi-Fi", mem: "Stored fault codes",
  lit: "On", unlit: "Off", none: "None",
  fOn: "On", fOff: "Off", fHead: v => `Heats at 8 °C below ${v} °C`, fSub: (hi, room) => `Stops at ${hi} °C · inside: ${room}`,
  fNotSeen: "Not seen yet: the board must be online.", fToggle: "Turn frost protection on", fLo: "Start below", fHi: "Stop at",
  fMinus: "minus 0.5 °C", fPlus: "plus 0.5 °C", fFail: "Frost protection: setting not sent.", fPill: "Frost protection on",
  boardDown: "Board unreachable", boardDownWhy: "The board no longer answers Home Assistant", unknown: "Unknown state",
  st: {Idle:"Standby",Heating:"Heating",Startup:"Starting",Init:"Initialising",Fan:"Fan",Cooldown:"Cooling down",Stopping:"Stopping",Fault:"Fault",Unknown:"Unknown"},
  step: v => "Step " + v + " (unknown)",
  ph: {Off:"Off",Startup:"Starting","Pre-glow":"Glow plug pre-heat",Ignition:"Ignition","Flame ramp-up":"Flame ramp-up",
   Burning:"Burning",Cooldown:"Cooling down","Control pause":"Control pause",Ventilation:"Fan",
   "Warm-up":"Warming up","Warm-up (restart)":"Warming up (restart)","Cooldown before pause":"Cooling down before pause"},
  offSp: "Off · setpoint", sp: "Setpoint", inside: "Inside", fault: "Fault: ",
  tRoom: "Inside (remote)", tReg: "Heater reading", tFlame: "Flame sensor", tVolt: "Voltage", tLph: "Consumption",
  tFuel: "Fuel used", tPhase: "Phase", tFault: "Fault",
  coh: {"Off": "Cohabitation off (listening only)", "No remote": "No answer from the remote",
   "Mismatch": "MISMATCH on the remote: confirm the regroup"},
  days: [["M","Mon"],["T","Tue"],["W","Wed"],["T","Thu"],["F","Fri"],["S","Sat"],["S","Sun"]],
  everyDay: "every day", wk: "Mon–Fri", we: "Sat–Sun", noDay: "no day",
  eDays: "Days", preWk: "Mon–Fri", preWe: "Weekend", preAll: "Every day", eStart: "Start", eSp: "Setpoint",
  eSpDown: "Lower the setpoint", eSpUp: "Raise the setpoint", eDur: "Run time", eDurDown: "Minus 5 minutes", eDurUp: "Plus 5 minutes",
  cancel: "Cancel", save: "Save to the remote", timerOn: i => "Turn timer " + i + " on",
  close: "Close", edit: "Edit", timer: i => "Timer " + i,
  notRead: "Not read yet: the remote sends it when it powers up or when a setting changes.",
  heatAt: c => "Heat " + c + " °C", sendingT: "sending…", sentT: "sent to the remote", active: "on", inactive: "off",
  noCoh: "The board is not working with the remote (the “Cohabitation” switch is off).",
  pickDay: "Pick at least one day.", timerSent: i => "Timer " + i + " sent to the remote.", timerFail: "Timer not sent.",
  spSending: v => "Setpoint " + v + " °C…", spSent: v => "Setpoint sent: " + v + " °C", spFail: "Setpoint not sent.",
  orderFail: "Command not sent.", durFail: "Run time not changed.", error: "error"
 },
 de: {
  loc: "de-DE", title: "Standheizung",
  refreshTip: "Weckt den CAN-Bus und liest die Heizung einmal aus", refresh: "Aktualisieren", waking: "Bus wird geweckt…",
  woke: "CAN-Bus geweckt: die Werte kommen.", refreshFail: "Aktualisierung fehlgeschlagen.",
  dial: "Solltemperatur", minus: "Solltemperatur um ein Grad senken", plus: "Solltemperatur um ein Grad erhöhen", degrees: "Grad",
  mode: "Modus", modeGroup: "Heizmodus", off: "Aus", heat: "Heizen", fan: "Lüften",
  duration: "Laufzeit", durGroup: "Laufzeit", infinite: "Unbegrenzt",
  progTitle: "Timer", progText: "Die 3 Timer deiner EasyStart Pro. Hier ändern: die Platine schreibt sie in die Bedienung.",
  frostTitle: "Frostschutz", frostText: "Fällt die Innentemperatur unter „Einschalten unter“, heizt die Platine auf 8 °C bis „Ausschalten bei“. Sie prüft die Temperatur einmal pro Stunde und greift nie in eine von Hand gestartete Heizung ein.",
  moreTitle: "Weitere Messwerte", moreText: "Von der Platine gelesen, solange der Bus wach ist.",
  haNotReady: "Home Assistant ist nicht bereit.", loading: "Laden…", canDown: "CAN-Platine nicht erreichbar", canUp: "CAN-Platine online",
  flame: "Flamme", fanS: "Gebläse", hours: "Betriebsstunden", starts: "Starts", air: "Ansaugluft", wifi: "WLAN der Platine", mem: "Gespeicherte Fehlercodes",
  lit: "An", unlit: "Aus", none: "Keine",
  fOn: "An", fOff: "Aus", fHead: v => `Heizt auf 8 °C unter ${v} °C`, fSub: (hi, room) => `Aus bei ${hi} °C · innen: ${room}`,
  fNotSeen: "Noch nicht gesehen: die Platine muss online sein.", fToggle: "Frostschutz einschalten", fLo: "Einschalten unter", fHi: "Ausschalten bei",
  fMinus: "minus 0,5 °C", fPlus: "plus 0,5 °C", fFail: "Frostschutz: Einstellung nicht gesendet.", fPill: "Frostschutz an",
  boardDown: "Platine nicht erreichbar", boardDownWhy: "Die Platine antwortet Home Assistant nicht mehr", unknown: "Unbekannter Zustand",
  st: {Idle:"Bereitschaft",Heating:"Heizen",Startup:"Start",Init:"Initialisierung",Fan:"Lüften",Cooldown:"Nachlauf",Stopping:"Wird ausgeschaltet",Fault:"Störung",Unknown:"Unbekannt"},
  step: v => "Schritt " + v + " (unbekannt)",
  ph: {Off:"Aus",Startup:"Start","Pre-glow":"Vorglühen",Ignition:"Zündung","Flame ramp-up":"Flammenaufbau",
   Burning:"Verbrennung",Cooldown:"Nachlauf","Control pause":"Regelpause",Ventilation:"Lüften",
   "Warm-up":"Aufheizen","Warm-up (restart)":"Aufheizen (Neustart)","Cooldown before pause":"Nachlauf vor Pause"},
  offSp: "Aus · Soll", sp: "Soll", inside: "Innen", fault: "Störung: ",
  tRoom: "Innen (Bedienung)", tReg: "Messung der Heizung", tFlame: "Flammenfühler", tVolt: "Spannung", tLph: "Verbrauch",
  tFuel: "Diesel verbraucht", tPhase: "Phase", tFault: "Störung",
  coh: {"Off": "Cohabitation aus (nur mithören)", "No remote": "Keine Antwort der Bedienung",
   "Mismatch": "MISMATCH auf der Bedienung: Neugruppierung bestätigen"},
  days: [["M","Mo"],["D","Di"],["M","Mi"],["D","Do"],["F","Fr"],["S","Sa"],["S","So"]],
  everyDay: "täglich", wk: "Mo–Fr", we: "Sa–So", noDay: "kein Tag",
  eDays: "Tage", preWk: "Mo–Fr", preWe: "Wochenende", preAll: "Täglich", eStart: "Start", eSp: "Solltemperatur",
  eSpDown: "Solltemperatur senken", eSpUp: "Solltemperatur erhöhen", eDur: "Laufzeit", eDurDown: "Minus 5 Minuten", eDurUp: "Plus 5 Minuten",
  cancel: "Abbrechen", save: "In der Bedienung speichern", timerOn: i => "Timer " + i + " einschalten",
  close: "Schließen", edit: "Ändern", timer: i => "Timer " + i,
  notRead: "Noch nicht gelesen: die Bedienung sendet ihn beim Einschalten oder wenn er geändert wird.",
  heatAt: c => "Heizen " + c + " °C", sendingT: "wird gesendet…", sentT: "an die Bedienung gesendet", active: "aktiv", inactive: "inaktiv",
  noCoh: "Die Platine arbeitet nicht mit der Bedienung zusammen (Schalter „Cohabitation“ aus).",
  pickDay: "Wähle mindestens einen Tag.", timerSent: i => "Timer " + i + " an die Bedienung gesendet.", timerFail: "Timer nicht gesendet.",
  spSending: v => "Soll " + v + " °C…", spSent: v => "Soll gesendet: " + v + " °C", spFail: "Solltemperatur nicht gesendet.",
  orderFail: "Befehl nicht gesendet.", durFail: "Laufzeit nicht geändert.", error: "Fehler"
 }
};
// Entity ID prefix: from the config, or the one heater whose cohabitation switch exists
const findPrefix = (h, c) => {
 if (c?.prefix) return String(c.prefix).replace(/^.*\./, "");
 const m = Object.keys(h?.states || {}).map(k => /^switch\.(.+)_cohabitation$/.exec(k)).find(Boolean);
 return m ? m[1] : "espar_heater";
};
// The config's write_timer action: esphome.<node name>_write_timer
const findWriteTimer = h => {
 const all = Object.keys(h?.services?.esphome || {}).filter(k => k.endsWith("_write_timer"));
 return all.length ? all[0] : null;
};
const pickLang = (h, c) => { const l = String(c?.language || h?.locale?.language || h?.language || "en").slice(0, 2).toLowerCase(); return I18N[l] ? l : "en"; };
const TPL = t => `<style>
:host{display:block;--bg:#120c0a;--ink:#f3ebe5;--mute:#a8998f;--card:#1d1411;--line:#33261f;--soft:#271c18;--ember:#2a120c;--ember2:#3d1a10;--hi:#fbf1ea;--himute:#cdb2a4;--flame:#ff5a1f;--flame2:#ffb03a;--frost:#8fd3ee;--ash:#9c8d84;--ok:#6fcf97;--bad:#ff6b5b;--disp:"Barlow Semi Condensed","Arial Narrow",system-ui,sans-serif;--body:"Barlow",system-ui,-apple-system,"Segoe UI",sans-serif}
*{box-sizing:border-box;min-width:0;-webkit-tap-highlight-color:transparent}
.root{background:var(--bg);color:var(--ink);font:16px/1.55 var(--body);overflow:hidden;border-radius:0;-webkit-font-smoothing:antialiased;container-type:inline-size}
button,select,input{font:inherit;color:inherit}
button{cursor:pointer}
:focus-visible{outline:3px solid var(--flame2);outline-offset:2px;border-radius:10px}
.band{padding:clamp(18px,4cqi,48px) clamp(16px,4cqi,44px)}
.wrap{max-width:1240px;margin:0 auto}

/* ── Hero: the thermostat ─────────────────────────── */
.hero{background:var(--ember);color:var(--hi);position:relative;overflow:hidden;isolation:isolate}
.hero[data-m=heat]{--glow:rgba(255,96,31,.38)}
.hero[data-m=fan]{--glow:rgba(143,211,238,.22)}
.hero[data-m=off]{--glow:rgba(255,120,60,.10)}
.top{display:flex;flex-wrap:wrap;align-items:center;gap:12px 20px;justify-content:space-between}
h1{font:600 clamp(32px,4.2cqi,46px)/1.05 var(--disp);margin:0;letter-spacing:.2px}
.conn{display:flex;align-items:center;gap:10px;color:var(--himute);font-size:15px}
.dot{width:10px;height:10px;border-radius:50%;background:var(--ash);flex:none}
.dot.ok{background:var(--ok)}.dot.wait{background:var(--flame2)}.dot.err{background:var(--bad)}
.ghost{background:rgba(255,255,255,.10);border:0;color:var(--hi);border-radius:999px;min-height:44px;padding:0 18px;font-weight:500;display:inline-flex;align-items:center;gap:8px}
.ghost:hover{background:rgba(255,255,255,.18)}
.ghost[disabled]{opacity:.55;cursor:default}
.ghost svg{width:18px;height:18px}

.stage{display:grid;grid-template-columns:minmax(0,1fr);gap:clamp(20px,3cqi,48px);align-items:center;margin-top:clamp(12px,2cqi,24px)}
@container (min-width:760px){.stage{grid-template-columns:minmax(0,1.05fr) minmax(0,1fr)}}
@container (min-width:760px){.read{grid-template-columns:repeat(4,minmax(0,1fr))}}
.dialbox{display:grid;justify-items:center;gap:10px}
.dialwrap{position:relative;width:min(100%,420px)}
.dialwrap::before{content:"";position:absolute;left:50%;top:50%;width:160%;aspect-ratio:1;transform:translate(-50%,-50%);border-radius:50%;z-index:-1;pointer-events:none;
 background:radial-gradient(circle closest-side,var(--glow,rgba(255,90,31,.16)),transparent)}
#dial{width:100%;aspect-ratio:1;display:block;will-change:transform;touch-action:none;user-select:none;-webkit-user-select:none}
#dial text{font-family:var(--disp)}
#dial:focus{outline:none}
#dial:focus-visible{outline:none;filter:drop-shadow(0 0 8px rgba(255,176,58,.55))}
.steps{display:flex;gap:18px;align-items:center;justify-content:center;margin-top:-6px}
.step{width:56px;height:56px;border-radius:50%;border:0;background:rgba(255,255,255,.10);color:var(--hi);display:grid;place-items:center}
.step:hover{background:rgba(255,255,255,.18)}
.step svg{width:22px;height:22px}
.step[disabled]{opacity:.35;cursor:default}
.pills{display:flex;flex-wrap:wrap;gap:8px;justify-content:center;margin-top:-4px}
.pill{background:rgba(255,255,255,.10);border-radius:999px;padding:7px 16px;font-size:15px;font-weight:500;color:var(--hi)}
.pill.warn{background:var(--flame);color:#fff}
.pill.bad{background:var(--bad);color:#2a0a06}
.sending{font-size:14px;color:var(--himute);min-height:22px;text-align:center}

.panel{display:grid;gap:22px}
.state{display:flex;flex-wrap:wrap;align-items:baseline;gap:6px 14px}
.state b{font:600 clamp(28px,3.4cqi,38px)/1.05 var(--disp)}
.state span{color:var(--himute)}
.lab{font-size:14px;color:var(--himute);margin:0 0 8px}
.seg{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));background:rgba(0,0,0,.28);border-radius:16px;padding:5px;gap:5px}
.seg button{border:0;background:transparent;color:var(--hi);border-radius:12px;min-height:52px;display:flex;align-items:center;justify-content:center;gap:8px;font-weight:600;font-size:16px}
.seg button svg{width:20px;height:20px;flex:none}
.seg button:hover{background:rgba(255,255,255,.07)}
.seg button[aria-pressed=true]{background:var(--hi);color:var(--ember)}
.seg button[aria-pressed=true].heat{background:var(--flame);color:#fff}
.seg button[aria-pressed=true].fan{background:var(--frost);color:#0d2a36}
.chips{display:flex;flex-wrap:wrap;gap:8px}
.chips button{border:0;background:rgba(255,255,255,.08);color:var(--hi);border-radius:999px;min-height:44px;padding:0 16px;font-weight:500}
.chips button:hover{background:rgba(255,255,255,.16)}
.chips button[aria-pressed=true]{background:var(--hi);color:var(--ember)}

.read{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px;margin-top:clamp(24px,3cqi,40px)}
.read div{background:rgba(0,0,0,.18);border-radius:16px;padding:16px 18px;display:grid;gap:2px}
.read small{font-size:14px;color:var(--himute)}
.read b{font:600 30px/1.1 var(--disp)}
.read b i{font-style:normal;font-size:17px;color:var(--himute);font-weight:500;margin-left:3px}
.read .fl b{color:var(--flame2)}
.fresh{margin:12px 2px 0;font-size:14px;color:var(--himute)}

/* ── Lower sections ─────────────────────────────────── */
h2{font:600 clamp(30px,3.4cqi,40px)/1.05 var(--disp);margin:0}
.head{display:flex;flex-wrap:wrap;gap:12px 20px;align-items:end;justify-content:space-between;margin-bottom:22px}
.head p{margin:6px 0 0;color:var(--mute);max-width:62ch}

.progs{display:grid;gap:12px}
.prog{display:grid;grid-template-columns:auto minmax(0,1fr) auto;gap:14px 22px;align-items:center;background:var(--card);border-radius:20px;padding:16px 18px}
.time{font:600 44px/1 var(--disp);letter-spacing:.5px}
.days{display:flex;gap:4px;margin-top:8px}
.days span{width:24px;height:24px;border-radius:7px;display:grid;place-items:center;font-size:13px;font-weight:600;background:var(--soft);color:var(--mute)}
.days span.on{background:var(--ink);color:var(--bg)}
.what{display:grid;gap:4px}
.what b{font:600 22px/1.2 var(--disp);display:flex;align-items:center;gap:8px}
.what b svg{width:20px;height:20px;flex:none}
.what small{color:var(--mute);font-size:15px}
.tag{border-radius:999px;padding:7px 14px;font-weight:600;font-size:14px;background:var(--soft);color:var(--mute);white-space:nowrap}
.tag.on{background:var(--flame);color:#fff}
.prog.idle .time{color:var(--mute)}
.side{display:flex;align-items:center;gap:10px}
.tsw{position:relative;width:52px;height:30px;border-radius:999px;border:0;background:var(--soft);padding:0;flex:none}
.tsw::after{content:"";position:absolute;top:3px;left:3px;width:24px;height:24px;border-radius:50%;background:#fff;box-shadow:0 1px 3px rgba(0,0,0,.25);transition:transform .2s}
.tsw[aria-checked=true]{background:var(--flame)}
.tsw[aria-checked=true]::after{transform:translateX(22px)}
.tsw.frost[aria-checked=true]{background:var(--frost)}
.fbox{display:grid;gap:12px}
.fbox .erow>span{min-width:110px}
.tsw[disabled],.edit[disabled]{opacity:.45;cursor:default}
.edit{border:0;background:var(--soft);border-radius:999px;min-height:40px;padding:0 14px;font-weight:600}
.edit:hover{filter:brightness(.95)}
.editor{grid-column:1/-1;display:grid;gap:16px;padding-top:8px}
.erow{display:flex;flex-wrap:wrap;gap:10px 16px;align-items:center}
.erow>span{font-size:14px;color:var(--mute);min-width:84px}
.dpick{display:flex;gap:6px}
.dpick button{width:40px;height:40px;border-radius:10px;border:0;background:var(--soft);font-weight:600}
.dpick button[aria-pressed=true]{background:var(--ink);color:var(--bg)}
.pre{display:flex;gap:6px;flex-wrap:wrap}
.pre button{border:0;background:var(--soft);border-radius:999px;min-height:34px;padding:0 12px;font-size:14px}
.tin{background:var(--soft);border:0;border-radius:10px;min-height:44px;padding:0 12px;font:600 22px var(--disp)}
.mseg{display:inline-flex;background:var(--soft);border-radius:12px;padding:4px;gap:4px}
.mseg button{border:0;background:transparent;border-radius:9px;min-height:38px;padding:0 14px;font-weight:600;display:inline-flex;align-items:center;gap:6px}
.mseg button svg{width:18px;height:18px}
.mseg button[aria-pressed=true]{background:var(--ink);color:var(--bg)}
.stp{display:inline-flex;align-items:center;gap:6px}
.stp button{width:40px;height:40px;border-radius:50%;border:0;background:var(--soft);font-size:20px;font-weight:600;line-height:1}
.stp b{min-width:84px;text-align:center;font:600 22px var(--disp)}
.eacts{display:flex;gap:10px;justify-content:flex-end;flex-wrap:wrap}
.eacts button{min-height:44px;border-radius:999px;padding:0 18px;font-weight:600;border:0;background:var(--soft)}
.eacts .save{background:var(--flame);color:#fff}
.eacts button[disabled]{opacity:.5;cursor:default}
@container (max-width:560px){.prog{grid-template-columns:minmax(0,1fr) auto}.prog .what{grid-column:1/-1;grid-row:2}.time{font-size:38px}}



.toast{display:none;background:var(--hi);color:var(--ember);padding:12px 16px;border-radius:14px;font-size:15px}
.toast.show{display:block}
.toast button{margin-left:12px;background:var(--flame);color:#fff;border:0;border-radius:999px;min-height:36px;padding:0 14px;font-weight:600}
.flick{transform-origin:160px 290px;animation:flick 1.6s ease-in-out infinite}
@keyframes flick{0%,100%{transform:scale(1,1)}35%{transform:scale(.96,1.06)}70%{transform:scale(1.03,.97)}}
.airflow{transform-origin:160px 160px;animation:breeze 2.8s ease-in-out infinite alternate}
.spin{transform-origin:160px 270px;animation:spin 2.2s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
@keyframes breeze{from{transform:translateX(-2px);opacity:.76}to{transform:translateX(2px);opacity:1}}
@media(prefers-reduced-motion:reduce){.flick,.spin,.airflow{animation:none}}
.sr{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0)}
.lower{padding-top:clamp(18px,3cqi,32px)}
.more{margin-top:0}.more div{background:var(--card)}.more .wide{grid-column:1/-1}.more b{font-size:24px}
.more b.txt{font:500 17px/1.35 var(--body)}
</style>
<div class="root">
<header class="hero band" id="hero" data-m="off">
 <div class="wrap">
  <div class="top">
   <h1>${t.title}</h1>
   <div class="conn"><span class="dot wait" id="cdot"></span><span id="ctext">…</span>
    <button class="ghost" id="refresh" type="button" title="${t.refreshTip}"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M20 11a8 8 0 1 0-2.3 5.7"/><path d="M20 4v7h-7"/></svg><span>${t.refresh}</span></button>
   </div>
  </div>

  <div class="stage">
   <div class="dialbox">
    <div class="dialwrap"><svg id="dial" viewBox="0 0 320 320" role="slider" tabindex="0" aria-label="${t.dial}" aria-valuemin="8" aria-valuemax="35" aria-valuenow="21"></svg></div>
    <div class="steps">
     <button class="step" id="minus" type="button" aria-label="${t.minus}"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"><path d="M5 12h14"/></svg></button>
     <button class="step" id="plus" type="button" aria-label="${t.plus}"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"><path d="M5 12h14M12 5v14"/></svg></button>
    </div>
    <div class="sending" id="sending" aria-live="polite"></div>
    <div class="pills" id="pills"></div>
   </div>

   <div class="panel">
    <div>
     <p class="lab">${t.mode}</p>
     <div class="seg" id="modes" role="group" aria-label="${t.modeGroup}">
      <button type="button" data-v="off" aria-pressed="false"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M12 3v8"/><path d="M6.3 6.8a8 8 0 1 0 11.4 0"/></svg>${t.off}</button>
      <button type="button" data-v="heat" class="heat" aria-pressed="false"><svg viewBox="0 0 24 24" fill="currentColor"><path d="M12 2.5c.6 3.2 4.8 5.6 4.8 10.6a4.8 4.8 0 0 1-9.6 0c0-2.4 1.2-3.9 2.3-5 .2 1.6.9 2.6 1.8 3.1C11 8.5 11.4 5.3 12 2.5Z"/></svg>${t.heat}</button>
      <button type="button" data-v="fan_only" class="fan" aria-pressed="false"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M3 8h11a3 3 0 1 0-3-3"/><path d="M3 12h16a3 3 0 1 1-3 3"/><path d="M3 16h7"/></svg>${t.fan}</button>
     </div>
    </div>

    <div>
     <p class="lab">${t.duration}</p>
     <div class="chips" id="durs" role="group" aria-label="${t.durGroup}"></div>
    </div>
    <div class="toast" id="toast" role="status" aria-live="polite"></div>

   </div>
  </div>

  <div class="read" id="read"></div>
 </div>
</header>

<main>
 <section class="band lower">
  <div class="wrap">
   <div class="head"><div><h2>${t.progTitle}</h2><p>${t.progText}</p></div></div>
   <div class="progs" id="pro"></div>
  </div>
 </section>

 <section class="band lower">
  <div class="wrap">
   <div class="head"><div><h2>${t.frostTitle}</h2><p>${t.frostText}</p></div></div>
   <div class="progs" id="frost"></div>
  </div>
 </section>

  <section class="band sec2">
  <div class="wrap">
   <div class="head"><div><h2>${t.moreTitle}</h2><p>${t.moreText}</p></div></div>
   <div class="read more" id="more"></div>
  </div>
 </section>
</main>
</div>
`;
function mount(root, api){
const t = api.t, LOC = t.loc;
const P = api.prefix, id_ = (d, k) => d + "." + P + "_" + k;
const E = {
 climate:id_("climate","heater"), dur:id_("select","run_time"),
 allow:id_("switch","cohabitation"), coh:id_("sensor","cohabitation_status"),
 st:id_("sensor","heater_state"), fault:id_("sensor","heater_fault"),
 lph:id_("sensor","fuel_rate"), fuel:id_("sensor","fuel_used_total"),
 room:id_("sensor","remote_room_temperature"), reg:id_("sensor","regulating_temperature"),
 flameT:id_("sensor","flame_sensor_temperature"), phase:id_("sensor","combustion_phase"),
 volt:id_("sensor","supply_voltage"), frost:id_("switch","frost_protection"),
 frostOn:id_("number","frost_protection_start_below"), frostOff:id_("number","frost_protection_stop_at"),
 t1:id_("sensor","timer_1"), t2:id_("sensor","timer_2"), t3:id_("sensor","timer_3"),
 refresh:id_("button","refresh"), flame:id_("binary_sensor","flame"),
 fanS:id_("sensor","blower"), hours:id_("sensor","operating_hours"),
 starts:id_("sensor","start_count"), air:id_("sensor","intake_air_temperature"),
 wifi:id_("sensor","wifi_signal"), mem:id_("sensor","fault_memory")
};
const IDS = Object.values(E);
const MIN = 8, MAX = 35, A0 = 135, SW = 270;
const DAYS = ["mon","tue","wed","thu","fri","sat","sun"].map((k, i) => [k, t.days[i][0], t.days[i][1]]);
const durTxt = o => o === "Unlimited" ? t.infinite : o;
const DEF_DURS = ["Unlimited","30 min","1 h","1 h 30","2 h","3 h","4 h","6 h","8 h","12 h"];

const $ = id => root.getElementById(id);
const esc = s => String(s ?? "").replace(/[&<>"']/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const num = v => { const n = parseFloat(v); return Number.isFinite(n) ? n : null; };
const f1 = n => n == null ? "—" : n.toLocaleString(LOC,{minimumFractionDigits:1,maximumFractionDigits:1});
const f2 = n => n == null ? "—" : n.toLocaleString(LOC,{minimumFractionDigits:2,maximumFractionDigits:2});
const f0 = n => n == null ? "—" : Math.round(n).toLocaleString(LOC);

const IC = {
 flame:'<svg viewBox="0 0 24 24" fill="currentColor"><path d="M12 2.5c.6 3.2 4.8 5.6 4.8 10.6a4.8 4.8 0 0 1-9.6 0c0-2.4 1.2-3.9 2.3-5 .2 1.6.9 2.6 1.8 3.1C11 8.5 11.4 5.3 12 2.5Z"/></svg>',
 fan:'<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M3 8h11a3 3 0 1 0-3-3"/><path d="M3 12h16a3 3 0 1 1-3 3"/><path d="M3 16h7"/></svg>',
 off:'<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M12 3v8"/><path d="M6.3 6.8a8 8 0 1 0 11.4 0"/></svg>'
};

const S_ = id => st[id]?.state;
const valid = v => v != null && v !== "unknown" && v !== "unavailable" && v !== "";
let toastT = 0;
function toast(msg, action){
 const t = $("toast");
 t.textContent = msg;
 if (action) { const b = document.createElement("button"); b.type = "button"; b.textContent = action.label; b.onclick = () => { t.classList.remove("show"); action.run(); }; t.appendChild(b); }
 t.classList.add("show");
 clearTimeout(toastT); toastT = setTimeout(() => t.classList.remove("show"), action ? 9000 : 6000);
}
const tsOf = id => { const r = st[id]; if (!r) return 0; return Math.max(Date.parse(r.last_reported || 0) || 0, Date.parse(r.last_updated || 0) || 0); };


let st = {}, spPending = null, spTimer = 0, sending = "";
const errText = e => e?.message || e?.error?.message || t.error;
async function svc(domain, service, entity_id, data){
 const h = api.hass();
 if (!h) throw {message: t.haNotReady};
 await h.callService(domain, service, {entity_id, ...(data || {})});
}
const later = () => { setTimeout(api.resync, 2500); setTimeout(api.resync, 7000); };

function renderConn(){
 const T = api.t, dot = $("cdot"), t = $("ctext"), raw = S_(E.st);
 if (!Object.keys(st).length){ dot.className = "dot wait"; t.textContent = T.loading; return; }
 if (raw === "unavailable" || raw == null){ dot.className = "dot err"; t.textContent = T.canDown; return; }
 dot.className = "dot ok"; t.textContent = T.canUp;
}

const MORE = [[E.flame,t.flame],[E.fanS,t.fanS],
 [E.hours,t.hours],[E.starts,t.starts],[E.air,t.air],[E.wifi,t.wifi],[E.mem,t.mem,"wide"]];
function fmt(id){
 const r = st[id];
 if (!r || !valid(r.state)) return ["—", "", false];
 if (id === E.flame) return [r.state === "on" ? t.lit : t.unlit, "", false];
 if (id === E.mem) { const v = String(r.state).trim(); return [/^(none|aucun|vide)?$/i.test(v) ? t.none : v, "", true]; }
 const n = num(r.state);
 if (n == null) return [r.state, "", true];
 const d = Number.isInteger(n) || Math.abs(n) >= 100 ? 0 : 1;
 return [n.toLocaleString(LOC, {minimumFractionDigits: d, maximumFractionDigits: d}), r.attributes?.unit_of_measurement || "", false];
}
function renderMore(){
 $("more").innerHTML = MORE.map(([id, name, cls]) => {
  const [v, u, txt] = fmt(id);
  return `<div class="${cls || ""}"><small>${esc(name)}</small><b class="${txt ? "txt" : ""}">${esc(v)}${u && v !== "—" ? `<i>${esc(u)}</i>` : ""}</b></div>`;
 }).join("");
}
let frostBusy = false;
function renderFrost(){
 const sw = st[E.frost], on = sw?.state === "on", ok = !!sw && valid(sw.state);
 $("frost").closest("section").style.display = sw ? "" : "none";   // packages/frost-protection.yaml left out
 if (!sw) return;
 const lo = num(S_(E.frostOn)), hi = num(S_(E.frostOff)), room = num(S_(E.room));
 const stp = (act, v, lab) => `<div class="stp"><button type="button" data-act="${act}" data-v="-0.5" aria-label="${lab} : ${t.fMinus}" ${frostBusy || v == null ? "disabled" : ""}>−</button><b>${f1(v)} °C</b><button type="button" data-act="${act}" data-v="0.5" aria-label="${lab} : ${t.fPlus}" ${frostBusy || v == null ? "disabled" : ""}>+</button></div>`;
 $("frost").innerHTML = `<div class="prog${on ? "" : " idle"}">
  <div><div class="time">${ok ? (on ? t.fOn : t.fOff) : "—"}</div></div>
  <div class="what"><b><span style="color:var(--frost);display:flex"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M12 2v20M4.9 6l14.2 12M19.1 6 4.9 18M9 4l3 3 3-3M9 20l3-3 3 3"/></svg></span>${t.fHead(f1(lo))}</b>
   <small>${ok ? t.fSub(f1(hi), room == null ? "—" : f1(room) + " °C") : t.fNotSeen}</small></div>
  <div class="side"><button type="button" class="tsw frost" role="switch" data-act="ftog" aria-checked="${on}" aria-label="${t.fToggle}" ${!ok || frostBusy ? "disabled" : ""}></button></div>
  <div class="editor fbox"><div class="erow"><span>${t.fLo}</span>${stp("flo", lo, t.fLo)}</div><div class="erow"><span>${t.fHi}</span>${stp("fhi", hi, t.fHi)}</div></div>
 </div>`;
}
$("frost").addEventListener("click", async e => {
 const b = e.target.closest("button[data-act]"); if (!b || b.disabled) return;
 const act = b.dataset.act;
 frostBusy = true; renderFrost();
 try {
  if (act === "ftog") await svc("switch", S_(E.frost) === "on" ? "turn_off" : "turn_on", E.frost);
  else {
   const id = act === "flo" ? E.frostOn : E.frostOff, a = st[id]?.attributes || {};
   const v = Math.min(a.max ?? 15, Math.max(a.min ?? -15, (num(S_(id)) ?? 0) + +b.dataset.v));
   await svc("number", "set_value", id, {value: v});
  }
 } catch (err) { toast(t.fFail + " " + errText(err)); }
 frostBusy = false; later(); renderFrost();
});
function render(){ renderConn(); renderHero(); renderPro(); renderFrost(); renderMore(); }
/* ── decoding the board's texts ──────────── */
function heater(){
 const raw = S_(E.st);
 if (raw === "unavailable") return [t.boardDown,"off",t.boardDownWhy];
 if (!valid(raw)) return [t.unknown,"off",""];
 const k0 = raw.split(" (")[0], k = k0.charAt(0).toUpperCase() + k0.slice(1).toLowerCase();
 const act = {Idle:"off",Heating:"heat",Startup:"heat",Init:"heat",Fan:"fan",Cooldown:"fan",Stopping:"fan",Fault:"off"};
 return [t.st[k] || k, act[k] || "off", ""];
}
const phaseTxt = v => t.ph[v] || (/^0x/i.test(v) ? t.step(v) : v);

/* ── the dial ─────────────────────────────── */
const ang = v => A0 + (Math.min(MAX, Math.max(MIN, v)) - MIN) / (MAX - MIN) * SW;
const pt = (a, r) => [160 + r * Math.cos(a * Math.PI / 180), 160 + r * Math.sin(a * Math.PI / 180)];
function arc(a0, a1, r){
 const [x0,y0] = pt(a0, r), [x1,y1] = pt(a1, r);
 return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${a1 - a0 > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
}
function curMode(){ return S_(E.climate) || "off"; }
function curSp(){
 if (spPending != null) return spPending;
 const t = num(st[E.climate]?.attributes?.temperature);
 return t == null ? 21 : t;
}
let lastDial = "";
function drawDial(){
 const mode = curMode(), sp = curSp(), room = num(S_(E.room));
 const [, act] = heater();
 const live = mode === "heat" ? "heat" : mode === "fan_only" ? "fan" : "off";
 const col = live === "heat" ? "url(#gh)" : live === "fan" ? "url(#gf)" : "rgba(255,255,255,.38)";
 let ticks = "";
 for (let v = MIN; v <= MAX; v++){
  const a = ang(v), major = v % 5 === 0, [x0,y0] = pt(a, major ? 99 : 103), [x1,y1] = pt(a, 110);
  ticks += `<line x1="${x0.toFixed(1)}" y1="${y0.toFixed(1)}" x2="${x1.toFixed(1)}" y2="${y1.toFixed(1)}" stroke="rgba(255,255,255,${major ? .45 : .18})" stroke-width="${major ? 2 : 1.4}" stroke-linecap="round"/>`;
  if (v === 10 || v === 20 || v === 30){ const [tx,ty] = pt(a, 86); ticks += `<text x="${tx.toFixed(1)}" y="${(ty + 5).toFixed(1)}" text-anchor="middle" font-size="14" fill="rgba(255,255,255,.5)">${v}</text>`; }
 }
 const a = ang(sp), [kx,ky] = pt(a, 128);
 let roomMk = "";
 if (room != null){
  const ra = ang(room), [p1x,p1y] = pt(ra, 115), [p2x,p2y] = pt(ra, 147);
  roomMk = `<g><line x1="${p1x.toFixed(1)}" y1="${p1y.toFixed(1)}" x2="${p2x.toFixed(1)}" y2="${p2y.toFixed(1)}" stroke="rgba(20,15,13,.75)" stroke-width="8" stroke-linecap="round"/><line x1="${p1x.toFixed(1)}" y1="${p1y.toFixed(1)}" x2="${p2x.toFixed(1)}" y2="${p2y.toFixed(1)}" stroke="#fbf1ea" stroke-width="4" stroke-linecap="round"/></g>`;
 }
 const center = live === "fan"
  ? `<g class="airflow" fill="none" stroke="#8fd3ee" stroke-width="8" stroke-linecap="round" stroke-linejoin="round">
     <path d="M118 140c12-12 25-12 37 0s25 12 37 0"/>
     <path d="M98 160c13-13 27-13 40 0s27 13 40 0 27-13 40 0"/>
     <path d="M118 180c12-12 25-12 37 0s25 12 37 0"/>
    </g>`
  : `<text x="160" y="116" text-anchor="middle" font-size="15" fill="rgba(255,255,255,.66)">${live === "off" ? t.offSp : t.sp}</text>
     <text x="160" y="186" text-anchor="middle" font-size="82" font-weight="600" fill="${live === "off" ? "rgba(251,241,234,.72)" : "#fbf1ea"}" letter-spacing="-1">${Math.round(sp)}<tspan font-size="30" dy="-34" fill="rgba(255,255,255,.6)">°C</tspan></text>`;
 const ry = live === "fan" ? 228 : 206;
 const roomValue = f1(room), roomFont = roomValue.length >= 5 ? 19 : 21;
 const roomTxt = room != null ? `<rect x="79" y="${ry}" width="162" height="38" rx="19" fill="rgba(0,0,0,.30)"/><text x="160" y="${ry + 26}" text-anchor="middle" font-size="13" fill="rgba(255,255,255,.62)">${t.inside} <tspan font-size="${roomFont}" font-weight="600" fill="#fbf1ea" dx="4">${esc(roomValue)} °C</tspan></text>` : "";
 let glyph = "";
 if (act === "heat") glyph = `<g class="flick"><path d="M160 248c3 13 20 21 20 39a20 20 0 0 1-40 0c0-9 5-15 9-19 1 6 3 10 7 12-2-12 1-22 4-32Z" fill="url(#gfl)"/><path d="M160 272c2 7 9 11 9 18a9 9 0 0 1-18 0c0-5 3-8 5-10 0 3 2 5 3 5 0-5 0-9 1-13Z" fill="#ffe08a"/></g>`;
 else if (act === "fan") glyph = "";
 else glyph = `<circle cx="160" cy="272" r="5" fill="rgba(255,255,255,.3)"/>`;
 const svg = `<defs>
   <linearGradient id="gh" x1="0" y1="1" x2="1" y2="0"><stop offset="0" stop-color="#ffb03a"/><stop offset="1" stop-color="#ff4a12"/></linearGradient>
   <linearGradient id="gf" x1="0" y1="1" x2="1" y2="0"><stop offset="0" stop-color="#d4f1fb"/><stop offset="1" stop-color="#6cc0e5"/></linearGradient>
   <linearGradient id="gfl" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffb03a"/><stop offset="1" stop-color="#ff4012"/></linearGradient>
   <radialGradient id="gin" cx=".5" cy=".42" r=".6"><stop offset="0" stop-color="rgba(255,255,255,.07)"/><stop offset="1" stop-color="rgba(0,0,0,0)"/></radialGradient>
  </defs>
  <circle cx="160" cy="160" r="114" fill="url(#gin)"/>
  <path d="${arc(A0, A0 + SW, 128)}" fill="none" stroke="rgba(255,255,255,.1)" stroke-width="18" stroke-linecap="round"/>
  ${live === "fan" ? `<path d="${arc(A0, A0 + SW, 128)}" fill="none" stroke="url(#gf)" stroke-width="18" stroke-linecap="round" opacity=".55"/>` :
   a > A0 + .5 ? `<path d="${arc(A0, a, 128)}" fill="none" stroke="${col}" stroke-width="18" stroke-linecap="round"/>` : ""}
  ${ticks}${roomMk}
  ${live === "fan" ? "" : `<circle cx="${kx.toFixed(1)}" cy="${ky.toFixed(1)}" r="14" fill="#fbf1ea"/><circle cx="${kx.toFixed(1)}" cy="${ky.toFixed(1)}" r="6" fill="${live === "heat" ? "#ff5a1f" : "#9c8d84"}"/>`}
  ${center}${roomTxt}${glyph}`;
 if (svg !== lastDial){ $("dial").innerHTML = svg; lastDial = svg; }
 $("dial").setAttribute("aria-valuenow", String(Math.round(sp)));
 $("dial").setAttribute("aria-valuetext", Math.round(sp) + " " + t.degrees);
}

/* ── hero render ──────────────────────────── */
function renderHero(){
 const mode = curMode();
 const [label, act, why] = heater();
 $("hero").dataset.m = act === "heat" ? "heat" : act === "fan" ? "fan" : "off";
 const pills = [];
 const fault = S_(E.fault), ph = S_(E.phase);
 pills.push([valid(ph) && ph !== "Off" ? phaseTxt(ph) : label, ""]);
 if (why) pills.push([why, "bad"]);
 if (valid(fault) && fault !== "OK") pills.push([t.fault + fault, "bad"]);
 if (S_(E.frost) === "on") pills.push([t.fPill, ""]);
 const coh = S_(E.coh);
 if (valid(coh) && t.coh[coh]) pills.push([t.coh[coh], "warn"]);
 $("pills").innerHTML = pills.map(([t, c]) => `<span class="pill ${c}">${esc(t)}</span>`).join("");

 for (const b of $("modes").querySelectorAll("button")){
  const v = b.dataset.v;
  b.setAttribute("aria-pressed", String(v === mode));
 }
 const opts = st[E.dur]?.attributes?.options || DEF_DURS, cur = S_(E.dur);
 $("durs").innerHTML = opts.map(o => `<button type="button" data-v="${esc(o)}" aria-pressed="${o === cur}">${esc(durTxt(o))}</button>`).join("");

 const disabled = !st[E.climate];
 $("minus").disabled = disabled || curSp() <= MIN;
 $("plus").disabled = disabled || curSp() >= MAX;
 $("sending").textContent = sending;

 const room = num(S_(E.room)), reg = num(S_(E.reg)), ft = num(S_(E.flameT)), v = num(S_(E.volt));
 const tiles = [
  [t.tRoom, f1(room), "°C"],
  [t.tReg, f1(reg), "°C"],
  [t.tFlame, f0(ft), "°C", "fl"],
  [t.tVolt, f1(v), "V"],
  [t.tLph, f2(num(S_(E.lph))), "L/h"],
  [t.tFuel, f1(num(S_(E.fuel))), "L"],
  [t.tPhase, valid(ph) ? phaseTxt(ph) : "—", ""],
  [t.tFault, valid(fault) ? (fault === "OK" ? t.none : fault) : "—", ""]
 ];
 $("read").innerHTML = tiles.map(t => `<div class="${t[3] || ""}"><small>${esc(t[0])}</small><b>${esc(t[1])}${t[2] && t[1] !== "—" ? `<i>${esc(t[2])}</i>` : ""}</b></div>`).join("");
 drawDial();
}

const DMAP = {mon:"mon",tue:"tue",wed:"wed",thu:"thu",fri:"fri",sat:"sat",sun:"sun"};
const DAYBIT = {mon:2,tue:4,wed:8,thu:16,fri:32,sat:64,sun:128};
const TID = () => [E.t1, E.t2, E.t3];
function parseTimer(v){
 const m = /^(.*) (\d{2}):(\d{2}), (.+?), (\d+) min, (on|off)$/.exec(v || "");
 if (!m) return null;
 const dl = m[1].trim();
 const d = /^every/i.test(dl) ? DAYS.map(x => x[0]) : /^mon-fri$/i.test(dl) ? ["mon","tue","wed","thu","fri"]
  : /^sat-sun$/i.test(dl) ? ["sat","sun"] : /^no day/i.test(dl) ? [] : dl.split(/\s+/).map(x => DMAP[x.toLowerCase()]).filter(Boolean);
 const c = /heat ([\d.,]+)/i.exec(m[4]);
 return {d, t: m[2] + ":" + m[3], m: /^fan/i.test(m[4]) ? "ventilation" : "chauffe", c: c ? parseFloat(c[1].replace(",", ".")) : 20, min: +m[5], on: m[6] === "on"};
}
function daysText(d){
 const k = DAYS.filter(x => d.includes(x[0])).map(x => x[0]).join(",");
 if (d.length === 7) return t.everyDay;
 if (k === "mon,tue,wed,thu,fri") return t.wk;
 if (k === "sat,sun") return t.we;
 if (!d.length) return t.noDay;
 return DAYS.filter(x => d.includes(x[0])).map(x => x[2]).join(" ");
}
let editing = -1, draft = null, busyT = -1;
const sentT = [null, null, null];
function timerVal(i){
 const v = S_(TID()[i]);
 if (sentT[i] && sentT[i].from === v) return sentT[i].p;
 sentT[i] = null;
 return valid(v) ? parseTimer(v) : null;
}
function editorHTML(){
 const p = draft, heat = p.m === "chauffe";
 return `<div class="editor">
  <div class="erow"><span>${t.eDays}</span><div class="dpick">${DAYS.map(x => `<button type="button" data-act="day" data-v="${x[0]}" aria-pressed="${p.d.includes(x[0])}" aria-label="${x[2]}">${x[1]}</button>`).join("")}</div>
   <div class="pre"><button type="button" data-act="pre" data-v="wk">${t.preWk}</button><button type="button" data-act="pre" data-v="we">${t.preWe}</button><button type="button" data-act="pre" data-v="all">${t.preAll}</button></div></div>
  <div class="erow"><span>${t.eStart}</span><input class="tin" id="tin" type="time" value="${esc(p.t)}" step="60"></div>
  <div class="erow"><span>${t.mode}</span><div class="mseg"><button type="button" data-act="mode" data-v="chauffe" aria-pressed="${heat}">${IC.flame}${t.heat}</button><button type="button" data-act="mode" data-v="ventilation" aria-pressed="${!heat}">${IC.fan}${t.fan}</button></div></div>
  ${heat ? `<div class="erow"><span>${t.eSp}</span><div class="stp"><button type="button" data-act="c" data-v="-1" aria-label="${t.eSpDown}">−</button><b>${p.c} °C</b><button type="button" data-act="c" data-v="1" aria-label="${t.eSpUp}">+</button></div></div>` : ""}
  <div class="erow"><span>${t.eDur}</span><div class="stp"><button type="button" data-act="u" data-v="-5" aria-label="${t.eDurDown}">−</button><b>${p.min} min</b><button type="button" data-act="u" data-v="5" aria-label="${t.eDurUp}">+</button></div></div>
  <div class="eacts"><button type="button" data-act="cancel">${t.cancel}</button><button type="button" class="save" data-act="save" ${busyT >= 0 ? "disabled" : ""}>${t.save}</button></div>
 </div>`;
}
function renderPro(force){
 if (editing >= 0 && !force) return;      // keep the editor (and its time field) as it is
 $("pro").innerHTML = [0, 1, 2].map(i => {
  const p = timerVal(i), sent = !!sentT[i], busy = busyT === i;
  const side = `<div class="side"><button type="button" class="tsw" role="switch" data-act="toggle" data-i="${i}" aria-checked="${!!p?.on}" aria-label="${t.timerOn(i + 1)}" ${!p || busyT >= 0 ? "disabled" : ""}></button>
   <button type="button" class="edit" data-act="edit" data-i="${i}" ${busyT >= 0 ? "disabled" : ""}>${editing === i ? t.close : t.edit}</button></div>`;
  if (!p) return `<div class="prog idle"><div><div class="time">--:--</div><div class="days">${DAYS.map(x => `<span>${x[1]}</span>`).join("")}</div></div>
   <div class="what"><b>${t.timer(i + 1)}</b><small>${esc(valid(S_(TID()[i])) ? S_(TID()[i]) : t.notRead)}</small></div>${side}${editing === i ? editorHTML() : ""}</div>`;
  const heat = p.m === "chauffe", ic = heat ? IC.flame : IC.fan, col = heat ? "var(--flame)" : "#3a9cc4";
  const what = heat ? t.heatAt(p.c) : t.fan;
  const note = busy ? t.sendingT : sent ? t.sentT : (p.on ? t.active : t.inactive);
  return `<div class="prog${p.on ? "" : " idle"}">
   <div><div class="time">${esc(p.t)}</div><div class="days">${DAYS.map(x => `<span class="${p.d.includes(x[0]) ? "on" : ""}">${x[1]}</span>`).join("")}</div></div>
   <div class="what"><b><span style="color:${col};display:flex">${ic}</span>${esc(what)} · ${esc(p.min)} min</b><small>${t.timer(i + 1)} · ${esc(daysText(p.d))} · ${esc(note)}</small></div>
   ${side}${editing === i ? editorHTML() : ""}
  </div>`;
 }).join("");
}
async function writeTimer(i, p){
 if (S_(E.allow) !== "on"){ toast(t.noCoh); return false; }
 if (!p.d.length){ toast(t.pickDay); return false; }
 const [h, mi] = p.t.split(":").map(Number);
 const jours = p.d.reduce((a, k) => a | DAYBIT[k], 0);
 let ok = false;
 busyT = i; renderPro(true);
 try {
  const action = api.writeTimer();
  if (!action) throw {message: "write_timer?"};
  await svc("esphome", action, undefined,
   {timer: i + 1, days: jours, hour: h, minute: mi, mode: p.m === "chauffe" ? "heat" : "fan", setpoint: p.m === "chauffe" ? p.c : 20, duration: p.min, active: p.on});
  sentT[i] = {from: S_(TID()[i]), p: {...p}};
  toast(t.timerSent(i + 1));
  ok = true;
 } catch (e) { toast(t.timerFail + " " + errText(e)); }
 busyT = -1;
 return ok;
}
$("pro").addEventListener("click", async e => {
 const b = e.target.closest("button[data-act]"); if (!b || b.disabled) return;
 const act = b.dataset.act, v = b.dataset.v;
 if (act === "toggle"){
  const i = +b.dataset.i, p = timerVal(i); if (!p) return;
  await writeTimer(i, {...p, on: !p.on}); renderPro(true); return;
 }
 if (act === "edit"){
  const i = +b.dataset.i;
  if (editing === i){ editing = -1; draft = null; }
  else { editing = i; const p = timerVal(i); draft = p ? {...p, d: [...p.d]} : {d: ["mon","tue","wed","thu","fri"], t: "07:00", m: "chauffe", c: 19, min: 30, on: false}; }
  renderPro(true); return;
 }
 if (!draft) return;
 if (act === "day"){ draft.d = draft.d.includes(v) ? draft.d.filter(x => x !== v) : [...draft.d, v]; }
 else if (act === "pre"){ draft.d = v === "wk" ? ["mon","tue","wed","thu","fri"] : v === "we" ? ["sat","sun"] : DAYS.map(x => x[0]); }
 else if (act === "mode"){ draft.m = v; }
 else if (act === "c"){ draft.c = Math.min(25, Math.max(8, Math.round(draft.c) + +v)); }
 else if (act === "u"){ draft.min = Math.min(120, Math.max(10, (Math.round(draft.min / 5) * 5) + +v)); }
 else if (act === "cancel"){ editing = -1; draft = null; }
 else if (act === "save"){
  const i = editing;
  if (await writeTimer(i, {...draft, d: [...draft.d]})){ editing = -1; draft = null; }
 }
 renderPro(true);
});
for (const ev of ["input", "change"]) $("pro").addEventListener(ev, e => { if (e.target.id === "tin" && draft && e.target.value) draft.t = e.target.value; });

/* ── controls ─────────────────────────────── */
function nudge(d){
 spPending = Math.min(MAX, Math.max(MIN, Math.round(curSp()) + d));
 queueSp();
}
function queueSp(){
 sending = t.spSending(spPending);
 renderHero();
 clearTimeout(spTimer);
 spTimer = setTimeout(sendSp, 900);
}
async function sendSp(){
 const v = spPending;
 if (v == null) return;
 try {
  await svc("climate", "set_temperature", E.climate, {temperature: v});
  if (st[E.climate]) st[E.climate] = {...st[E.climate], attributes:{...st[E.climate].attributes, temperature: v}};
  sending = t.spSent(v);
 } catch (e) { sending = ""; toast(t.spFail + " " + errText(e)); }
 spPending = null; renderHero(); later();
 setTimeout(() => { if (spPending == null) { sending = ""; renderHero(); } }, 4000);
}
$("minus").onclick = () => nudge(-1);
$("plus").onclick = () => nudge(1);
$("dial").addEventListener("keydown", e => {
 if (e.key === "ArrowUp" || e.key === "ArrowRight") { e.preventDefault(); nudge(1); }
 if (e.key === "ArrowDown" || e.key === "ArrowLeft") { e.preventDefault(); nudge(-1); }
});
let dragging = false;
function dialValue(e){
 const r = $("dial").getBoundingClientRect();
 const x = (e.clientX - r.left) / r.width * 320 - 160, y = (e.clientY - r.top) / r.height * 320 - 160;
 const radius = Math.hypot(x, y);
 if (radius < 94 || radius > 152) return null;
 let a = Math.atan2(y, x) * 180 / Math.PI; if (a < 0) a += 360;
 let rel = (a - A0 + 360) % 360;
 if (rel > SW){
  if (rel <= SW + 5) rel = SW;
  else if (rel >= 355) rel = 0;
  else return null;
 }
 return Math.round(MIN + rel / SW * (MAX - MIN));
}
$("dial").addEventListener("pointerdown", e => {
 if (curMode() === "fan_only" || !st[E.climate]) return;
 const v = dialValue(e); if (v == null) return;
 dragging = true; $("dial").setPointerCapture(e.pointerId);
 spPending = v; sending = t.spSending(v); clearTimeout(spTimer); renderHero();
});
$("dial").addEventListener("pointermove", e => {
 if (!dragging) return;
 const v = dialValue(e); if (v == null || v === spPending) return;
 spPending = v; sending = t.spSending(v); drawDial(); $("sending").textContent = sending;
});
const endDrag = () => { if (!dragging) return; dragging = false; queueSp(); };
$("dial").addEventListener("pointerup", endDrag);
$("dial").addEventListener("pointercancel", endDrag);

$("modes").addEventListener("click", async e => {
 const b = e.target.closest("button"); if (!b) return;
 const v = b.dataset.v;
 if (v === curMode()) return;
 if (v !== "off" && S_(E.allow) !== "on"){
  toast(t.noCoh);
  return;
 }
 const prev = st[E.climate];
 if (prev) st[E.climate] = {...prev, state: v};
 renderHero();
 try { await svc("climate", "set_hvac_mode", E.climate, {hvac_mode: v}); }
 catch (err) { if (prev) st[E.climate] = prev; renderHero(); toast(t.orderFail + " " + errText(err)); }
 later();
});
$("durs").addEventListener("click", async e => {
 const b = e.target.closest("button"); if (!b) return;
 const v = b.dataset.v, prev = st[E.dur];
 if (prev) st[E.dur] = {...prev, state: v};
 renderHero();
 try { await svc("select", "select_option", E.dur, {option: v}); }
 catch (err) { if (prev) st[E.dur] = prev; renderHero(); toast(t.durFail + " " + errText(err)); }
 later();
});
$("refresh").onclick = async () => {
 const b = $("refresh"); b.disabled = true; b.querySelector("span").textContent = t.waking;
 try { await svc("button", "press", E.refresh); toast(t.woke); }
 catch (err) { toast(t.refreshFail + " " + errText(err)); }
 setTimeout(() => { b.disabled = false; b.querySelector("span").textContent = t.refresh; }, 12000);
};


setInterval(() => { if (root.host.isConnected && Object.keys(st).length) renderHero(); }, 30000);
render();
return { ids: IDS, setStates(s){ st = s; render(); } };
}

class EsparHeaterCard extends HTMLElement {
 setConfig(c){ this._cfg = c || {}; }
 set hass(h){
  this._hass = h;
  if (!this._ui){
   if (!document.getElementById("cvc-fonts")){
    const l = document.createElement("link"); l.id = "cvc-fonts"; l.rel = "stylesheet";
    l.href = "https://fonts.googleapis.com/css2?family=Barlow:wght@400;500;600&family=Barlow+Semi+Condensed:wght@500;600;700&display=swap";
    document.head.appendChild(l);
   }
   const root = this.attachShadow({mode: "open"});
   const lang = pickLang(h, this._cfg);
   const tt = {...I18N[lang], ...(this._cfg.title ? {title: this._cfg.title} : {})};
   root.innerHTML = TPL(tt);
   this._seen = {};
   this._ui = mount(root, {hass: () => this._hass, resync: () => this._sync(true), t: tt, prefix: findPrefix(h, this._cfg),
    writeTimer: () => findWriteTimer(this._hass, this._ui_prefix)});
   this._ui_prefix = findPrefix(h, this._cfg);
  }
  this._sync(false);
 }
 _sync(force){
  const h = this._hass; if (!h || !this._ui) return;
  let changed = force;
  for (const id of this._ui.ids) if (h.states[id] !== this._seen[id]) { changed = true; this._seen[id] = h.states[id]; }
  if (!changed) return;
  const s = {};
  for (const id of this._ui.ids) if (h.states[id]) s[id] = h.states[id];
  this._ui.setStates(s);
 }
 getCardSize(){ return 16; }
 getGridOptions(){ return {columns: "full", rows: "auto", min_columns: 6}; }
}
if (!customElements.get("espar-heater-card")) customElements.define("espar-heater-card", EsparHeaterCard);
// Name used before the card was published
if (!customElements.get("chauffage-van-card")) customElements.define("chauffage-van-card", class extends EsparHeaterCard {});
window.customCards = window.customCards || [];
if (!window.customCards.some(c => c.type === "espar-heater-card"))
 window.customCards.push({type: "espar-heater-card", name: "Espar heater", description: "Espar / Eberspächer Airtronic next to an EasyStart Pro: thermostat, readings, timers, frost protection (FR / EN / DE)",
  documentationURL: "https://github.com/flori4n/espar-airtronic-esphome"});
