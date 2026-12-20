"""The Home Assistant card in a headless Chrome, with made-up states: what it shows and
which Home Assistant calls each click makes. Skipped when Chrome is not installed."""
import html
import json
import pathlib
import re
import shutil
import subprocess

import pytest

CARD = pathlib.Path(__file__).parent.parent.parent / "ha-card" / "espar-heater-card.js"
CHROME = next((c for c in ("google-chrome", "chromium", "chromium-browser") if shutil.which(c)), None)
pytestmark = pytest.mark.skipif(CHROME is None, reason="Chrome not installed")

P = "my_van"   # any device name: the card must find it by itself


def states(frost=True, **changes):
    s = {
        f"climate.{P}_heater": ("off", {"temperature": 21, "current_temperature": 4.0, "hvac_modes": ["off", "heat", "fan_only"], "min_temp": 8, "max_temp": 35}),
        f"select.{P}_run_time": ("Unlimited", {"options": ["Unlimited", "30 min", "1 h", "1 h 30", "2 h", "3 h", "4 h", "6 h", "8 h", "12 h"]}),
        f"switch.{P}_cohabitation": ("on", {}),
        f"sensor.{P}_cohabitation_status": ("Standby", {}),
        f"sensor.{P}_heater_state": ("IDLE", {}),
        f"sensor.{P}_heater_fault": ("OK", {}),
        f"sensor.{P}_remote_room_temperature": ("4.0", {"unit_of_measurement": "°C"}),
        f"sensor.{P}_regulating_temperature": ("2.1", {"unit_of_measurement": "°C"}),
        f"sensor.{P}_timer_1": ("Mon-Fri 07:00, heat 19.0 C, 30 min, off", {}),
        f"sensor.{P}_timer_2": ("Sat-Sun 09:30, fan, 20 min, on", {}),
        f"sensor.{P}_timer_3": ("unknown", {}),
        f"button.{P}_refresh": ("unknown", {}),
        f"sensor.{P}_wifi_signal": ("-31", {"unit_of_measurement": "dBm"}),
        f"sensor.{P}_fault_memory": ("None", {}),
    }
    if frost:
        s[f"switch.{P}_frost_protection"] = ("off", {})
        s[f"number.{P}_frost_protection_start_below"] = ("-3.0", {"min": -15, "max": 5, "step": 0.5})
        s[f"number.{P}_frost_protection_stop_at"] = ("4.0", {"min": 0, "max": 15, "step": 0.5})
    for k, v in changes.items():
        domain, name = k.split("__")
        s[f"{domain}.{P}_{name}"] = (v, s.get(f"{domain}.{P}_{name}", ("", {}))[1])
    return {k: {"entity_id": k, "state": v[0], "attributes": v[1], "last_changed": "2026-12-20T08:00:00+00:00",
                "last_updated": "2026-12-20T08:00:00+00:00"} for k, v in s.items()}


def run_card(tmp_path, st, language="en", clicks=(), config=None):
    page = f"""<!doctype html><html><head><meta charset="utf-8"></head><body style="width:900px">
<script>{CARD.read_text()}</script>
<espar-heater-card id="c"></espar-heater-card><pre id="log"></pre>
<script>
const log = [], c = document.getElementById("c");
window.onerror = m => log.push("ERR " + m);
const hass = {{language: {json.dumps(language)}, locale: {{language: {json.dumps(language)}}}, states: {json.dumps(st)},
  services: {{esphome: {{{P}_write_timer: {{}}}}}},
  callService: async (d, s, data) => {{ log.push("CALL " + d + "." + s + " " + JSON.stringify(data)); }}}};
c.setConfig({json.dumps(config or {})}); c.hass = hass;
const wait = ms => new Promise(r => setTimeout(r, ms));
(async () => {{
  try {{
    await wait(200);
    const r = c.shadowRoot;
    for (const sel of {json.dumps(list(clicks))}) {{ r.querySelector(sel).click(); await wait(60); }}
    await wait(1500);   // the setpoint is sent after a short pause
    log.push("TEXT " + r.querySelector(".root").innerText.replace(/\\n+/g, " | "));
  }} catch (e) {{ log.push("ERR " + e.message); }}
  document.getElementById("log").textContent = log.join("\\n");
}})();
</script></body></html>"""
    f = tmp_path / "card.html"
    f.write_text(page)
    out = subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--no-sandbox", "--virtual-time-budget=5000",
                          "--dump-dom", f.as_uri()], capture_output=True, text=True, timeout=120).stdout
    m = re.search(r'<pre id="log">(.*?)</pre>', out, re.S)
    assert m, "the page did not render"
    lines = html.unescape(m.group(1)).splitlines()
    assert not [x for x in lines if x.startswith("ERR")], lines
    calls = []
    for x in lines:
        if x.startswith("CALL "):
            name, data = x[5:].split(" ", 1)
            calls.append((name, json.loads(data)))
    text = next(x[5:] for x in lines if x.startswith("TEXT "))
    return text, calls


@pytest.mark.parametrize("language,words", [
    ("en", ["Heater", "Standby", "Unlimited", "Timer 1 · Mon–Fri · off", "Timer 2 · Sat–Sun · on", "Frost protection"]),
    ("fr", ["Chauffage", "En veille", "Infini", "Minuterie 1 · lun–ven · inactive", "Hors-gel"]),
    ("de", ["Standheizung", "Bereitschaft", "Unbegrenzt", "Timer 1 · Mo–Fr · inaktiv", "Frostschutz"]),
])
def test_languages(tmp_path, language, words):
    text, _ = run_card(tmp_path, states(), language)
    for w in words:
        assert w in text, f"{w!r} not shown in {language}"


def test_unknown_language_falls_back_to_english(tmp_path):
    text, _ = run_card(tmp_path, states(), "it")
    assert "Frost protection" in text


def test_frost_section_hidden_without_the_package(tmp_path):
    text, _ = run_card(tmp_path, states(frost=False))
    assert "Frost protection" not in text


def test_no_external_download():
    """The card loads nothing from the internet."""
    urls = set(re.findall(r"https?://[^\s\"'`)]+", CARD.read_text()))
    assert urls <= {"https://github.com/flori4n/espar-airtronic-esphome"}, urls


def test_clicks_call_home_assistant(tmp_path):
    _, calls = run_card(tmp_path, states(), clicks=[
        "#modes [data-v=fan_only]",
        '#durs [data-v="30 min"]',
        "#frost [data-act=ftog]",
        '#frost [data-act=fhi][data-v="0.5"]',
        "#plus",
    ])
    assert ("climate.set_hvac_mode", {"entity_id": f"climate.{P}_heater", "hvac_mode": "fan_only"}) in calls
    assert ("select.select_option", {"entity_id": f"select.{P}_run_time", "option": "30 min"}) in calls
    assert ("switch.turn_on", {"entity_id": f"switch.{P}_frost_protection"}) in calls
    assert ("number.set_value", {"entity_id": f"number.{P}_frost_protection_stop_at", "value": 4.5}) in calls
    assert ("climate.set_temperature", {"entity_id": f"climate.{P}_heater", "temperature": 22}) in calls


def test_timer_is_written_with_the_firmware_action(tmp_path):
    _, calls = run_card(tmp_path, states(), clicks=[
        "#pro [data-act=edit]", "#pro [data-act=mode][data-v=ventilation]", "#pro [data-act=save]"])
    assert calls == [(f"esphome.{P}_write_timer", {"timer": 1, "days": 62, "hour": 7, "minute": 0, "mode": "fan",
                                                   "setpoint": 20, "duration": 30, "active": False})]


def test_card_matches_the_firmware_texts(tmp_path):
    """The card reads texts the firmware writes: every heater state must have a label."""
    for state, label in [("HEATING", "Heating"), ("STARTUP", "Starting"), ("FAN", "Fan"), ("COOLDOWN", "Cooling down"),
                         ("INIT", "Initialising"), ("WAKING", "Waking up"), ("FAULT", "Fault")]:
        text, _ = run_card(tmp_path, states(sensor__heater_state=state))
        assert label in text, f"{state} is shown without its label"
