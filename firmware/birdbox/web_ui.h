/*
 * web_ui.h - Das komplette Dashboard als PROGMEM-String.
 *
 * Bewusst ohne externe Bibliotheken, damit die Seite auch dann laedt,
 * wenn die Box keinen Internetzugang hat (Hotspot-Modus).
 */
#pragma once

#include <Arduino.h>
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Birdbox</title>
<style>
:root{
  --bg:#10130f; --panel:#191d17; --panel2:#212619; --line:#2f3629;
  --fg:#e9eee2; --dim:#9aa791; --accent:#8fc65a; --accent2:#5fa8d3;
  --warn:#e0a33e; --bad:#d9614c; --radius:14px;
}
@media (prefers-color-scheme:light){
  :root{--bg:#f4f6f0;--panel:#fff;--panel2:#eef1e8;--line:#dde2d4;
        --fg:#1c211a;--dim:#5f6b56;--accent:#4d8b1f;--accent2:#2b6f96;}
}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);
  font:15px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
  padding-bottom:env(safe-area-inset-bottom)}
header{position:sticky;top:0;z-index:20;background:var(--panel);
  border-bottom:1px solid var(--line);padding:10px 14px;
  display:flex;align-items:center;gap:10px}
header h1{font-size:17px;margin:0;font-weight:650;letter-spacing:.2px}
header .sub{font-size:12px;color:var(--dim);margin-left:auto;text-align:right;line-height:1.3}
nav{display:flex;gap:4px;overflow-x:auto;background:var(--panel);
  border-bottom:1px solid var(--line);padding:0 8px;position:sticky;top:52px;z-index:19;
  scrollbar-width:none}
nav::-webkit-scrollbar{display:none}
nav button{flex:0 0 auto;background:none;border:none;color:var(--dim);
  padding:11px 13px;font-size:14px;cursor:pointer;border-bottom:2px solid transparent;
  font-family:inherit;white-space:nowrap}
nav button.on{color:var(--fg);border-bottom-color:var(--accent);font-weight:600}
main{max-width:820px;margin:0 auto;padding:14px}
section{display:none} section.on{display:block}
.card{background:var(--panel);border:1px solid var(--line);border-radius:var(--radius);
  padding:14px;margin-bottom:12px}
.card h2{margin:0 0 10px;font-size:14px;text-transform:uppercase;
  letter-spacing:.7px;color:var(--dim);font-weight:650}
.row{display:flex;align-items:center;gap:10px;padding:7px 0;flex-wrap:wrap}
.row+.row{border-top:1px solid var(--line)}
.row label{flex:1 1 190px;min-width:0}
.row .hint{display:block;font-size:12px;color:var(--dim);font-weight:400}
input[type=text],input[type=password],input[type=number],select{
  background:var(--panel2);border:1px solid var(--line);color:var(--fg);
  border-radius:9px;padding:8px 10px;font:inherit;font-size:14px;min-width:0;max-width:100%}
input[type=text],input[type=password]{width:200px}
input[type=number]{width:100px}
input[type=range]{flex:1 1 150px;accent-color:var(--accent);min-width:120px}
button.btn{background:var(--accent);color:#0d1108;border:none;border-radius:9px;
  padding:9px 15px;font:inherit;font-weight:600;cursor:pointer}
button.btn.sec{background:var(--panel2);color:var(--fg);border:1px solid var(--line)}
button.btn.danger{background:var(--bad);color:#fff}
button.btn:disabled{opacity:.45;cursor:not-allowed}
.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}
.sw{position:relative;width:46px;height:26px;flex:0 0 auto}
.sw input{opacity:0;width:100%;height:100%;margin:0;cursor:pointer}
.sw span{position:absolute;inset:0;background:var(--line);border-radius:99px;
  transition:.18s;pointer-events:none}
.sw span:after{content:"";position:absolute;left:3px;top:3px;width:20px;height:20px;
  background:#fff;border-radius:50%;transition:.18s}
.sw input:checked+span{background:var(--accent)}
.sw input:checked+span:after{transform:translateX(20px)}
.big{display:flex;align-items:center;gap:14px;padding:6px 0 12px}
.dot{width:52px;height:52px;border-radius:50%;background:var(--line);flex:0 0 auto;
  transition:.25s;box-shadow:0 0 0 0 rgba(143,198,90,.5)}
.dot.on{background:var(--accent);box-shadow:0 0 0 10px rgba(143,198,90,.13)}
.big .t1{font-size:19px;font-weight:650}
.big .t2{font-size:13px;color:var(--dim)}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(120px,1fr));gap:8px}
.stat{background:var(--panel2);border-radius:10px;padding:9px 11px}
.stat b{display:block;font-size:19px;font-weight:650;line-height:1.25}
.stat span{font-size:11.5px;color:var(--dim);text-transform:uppercase;letter-spacing:.4px}
.bar{height:8px;background:var(--panel2);border-radius:99px;overflow:hidden}
.bar i{display:block;height:100%;background:var(--accent);width:0;transition:.2s}
.bar i.b2{background:var(--accent2)}
table{width:100%;border-collapse:collapse;font-size:13.5px}
th,td{text-align:left;padding:6px 5px;border-bottom:1px solid var(--line);vertical-align:middle}
th{color:var(--dim);font-weight:600;font-size:11.5px;text-transform:uppercase;letter-spacing:.4px}
td.num,th.num{text-align:right;font-variant-numeric:tabular-nums}
.slist td:first-child{width:100%}
.mini{background:var(--panel2);border:1px solid var(--line);color:var(--fg);
  border-radius:7px;padding:5px 9px;font:inherit;font-size:12.5px;cursor:pointer}
.mini.d{color:var(--bad)}
#drop,#otaDrop,#resDrop{border:2px dashed var(--line);border-radius:var(--radius);
  padding:20px 14px;text-align:center;color:var(--dim);cursor:pointer;transition:.15s}
#drop.hot,#otaDrop.hot,#resDrop.hot{border-color:var(--accent);color:var(--fg);background:var(--panel2)}
.prog{height:6px;background:var(--panel2);border-radius:99px;overflow:hidden;margin-top:9px;display:none}
.prog.on{display:block}
.prog i{display:block;height:100%;background:var(--accent2);width:0;transition:.15s}
#toast{position:fixed;left:50%;bottom:22px;transform:translate(-50%,80px);
  background:var(--panel2);border:1px solid var(--line);color:var(--fg);
  padding:11px 17px;border-radius:11px;font-size:14px;z-index:120;
  transition:.25s;opacity:0;box-shadow:0 6px 22px rgba(0,0,0,.35);max-width:92vw}
#toast.on{transform:translate(-50%,0);opacity:1}
#toast.bad{border-color:var(--bad)}
.banner{background:var(--panel2);border:1px solid var(--accent);border-radius:var(--radius);
  padding:12px 14px;margin-bottom:12px;font-size:14px;display:none}
.banner.on{display:block}
.log{font:12px/1.55 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;
  background:var(--panel2);border-radius:10px;padding:10px;max-height:250px;
  overflow:auto;white-space:pre-wrap;word-break:break-word}
.gate{display:grid;grid-template-columns:44px 1fr 40px 1fr 40px;gap:7px;
  align-items:center;padding:5px 0;font-size:13px}
.gate+.gate{border-top:1px solid var(--line)}
.gate .g{color:var(--dim);font-variant-numeric:tabular-nums}
.gate .v{text-align:right;font-variant-numeric:tabular-nums;color:var(--dim)}
.gbar{display:grid;grid-template-columns:56px 1fr 34px;gap:8px;align-items:center;
  font-size:12.5px;padding:3px 0}
.gbar .g{color:var(--dim)}
.gbar .v{text-align:right;font-variant-numeric:tabular-nums;color:var(--dim)}
.pill{display:inline-block;padding:2px 9px;border-radius:99px;font-size:11.5px;
  background:var(--panel2);border:1px solid var(--line);color:var(--dim)}
.pill.ok{color:var(--accent);border-color:var(--accent)}
.pill.no{color:var(--bad);border-color:var(--bad)}
.pill.warn{color:var(--warn);border-color:var(--warn)}
.nets div{display:flex;align-items:center;gap:9px;padding:8px 4px;cursor:pointer;
  border-bottom:1px solid var(--line)}
.nets div:hover{background:var(--panel2)}
.nets .s{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.nets .r{font-size:12px;color:var(--dim);font-variant-numeric:tabular-nums}
.note{font-size:12.5px;color:var(--dim);margin-top:9px}

/* Zeitleiste: zeigt Einblenden, Ruf, Ausblenden und Ruhe im Verhaeltnis */
.tl-sum{margin:0 0 10px;font-size:13.5px;line-height:1.5;color:var(--fg)}
.tl{display:flex;height:30px;border-radius:8px;overflow:hidden;
    border:1px solid var(--line);background:var(--panel2)}
.tl .seg{display:flex;align-items:center;justify-content:center;min-width:5px;
    font-size:11px;font-weight:600;white-space:nowrap;overflow:hidden;
    transition:flex-grow .18s ease}
.tl .seg span{padding:0 4px;overflow:hidden;text-overflow:ellipsis}
.s-in{background:var(--accent2);opacity:.5;color:var(--fg);min-width:12px}
.s-play{background:var(--accent);color:#0d1108}
.s-out{background:var(--accent2);opacity:.5;color:var(--fg);min-width:12px}
.s-cool{background:var(--panel2);color:var(--dim)}
.tl-key{display:flex;flex-wrap:wrap;gap:12px;margin-top:8px;
    font-size:11.5px;color:var(--dim)}
.tl-key span{display:flex;align-items:center;gap:5px}
.tl-key i{width:10px;height:10px;border-radius:3px;display:inline-block;
    border:1px solid var(--line)}
.unit{font-size:12px;color:var(--dim);margin-left:-4px}
.slot{display:grid;grid-template-columns:34px 86px 1fr 46px;gap:9px;align-items:center;
  padding:8px 0;font-size:13.5px}
.slot+.slot{border-top:1px solid var(--line)}
.slot .v{text-align:right;font-variant-numeric:tabular-nums;color:var(--dim)}
/* ---------- Einrichtungsassistent ---------- */
.wiz{position:fixed;inset:0;background:rgba(8,10,7,.72);z-index:100;
  display:none;align-items:center;justify-content:center;padding:14px;
  backdrop-filter:blur(3px)}
.wiz.on{display:flex}
.wizbox{background:var(--panel);border:1px solid var(--line);border-radius:18px;
  width:100%;max-width:560px;max-height:92vh;display:flex;flex-direction:column;
  box-shadow:0 18px 50px rgba(0,0,0,.45)}
.wizhead{padding:15px 18px 10px;border-bottom:1px solid var(--line)}
.wizhead b{font-size:18px;display:block}
.wizhead span{font-size:12px;color:var(--dim)}
.wizbody{padding:16px 18px;overflow:auto;flex:1;font-size:14.5px}
.wizbody p{margin:0 0 11px}
.wizbody ul{margin:8px 0 11px;padding-left:20px}
.wizbody li{margin-bottom:5px}
.wizfoot{padding:12px 18px;border-top:1px solid var(--line);
  display:flex;align-items:center;gap:10px}
.dots{display:flex;gap:5px;margin:0 auto}
.dots i{width:7px;height:7px;border-radius:50%;background:var(--line);display:block}
.dots i.on{background:var(--accent)}
.dots i.done{background:var(--dim)}
.chk{display:flex;gap:10px;align-items:flex-start;padding:9px 0;font-size:14px}
.chk+.chk{border-top:1px solid var(--line)}
.chk .ic{flex:0 0 22px;font-size:16px;line-height:1.35;text-align:center}
.chk .tx{flex:1;min-width:0}
.chk .tx b{display:block;font-weight:600}
.chk .tx span{font-size:12.5px;color:var(--dim)}
.ok{color:var(--accent)} .no{color:var(--bad)} .wn{color:var(--warn)}
.fix{background:var(--panel2);border-left:3px solid var(--warn);border-radius:0 9px 9px 0;
  padding:10px 12px;margin:10px 0;font-size:13.5px}
.fix b{display:block;margin-bottom:5px}
.ask{display:flex;gap:9px;margin-top:12px}
</style>
</head>
<body>

<header>
  <h1>Birdbox</h1>
  <div class="sub"><span id="hNet">…</span><br><span id="hIp"></span></div>
</header>

<nav>
  <button class="on" data-t="status">Status</button>
  <button data-t="sounds">Sounds</button>
  <button data-t="sensor">Sensor</button>
  <button data-t="zeit">Zeitplan</button>
  <button data-t="wlan">WLAN</button>
  <button data-t="system">System</button>
</nav>

<main>
<div class="banner" id="setupBanner">
  <b>Willkommen!</b> Die Box hat noch kein WLAN. Trage unter
  <a href="#" onclick="tab('wlan');return false"><b>WLAN</b></a> dein Heimnetz ein –
  danach ist das Dashboard auch ohne Hotspot erreichbar.
</div>

<!-- ================= STATUS ================= -->
<section id="s-status" class="on">
  <div class="card">
    <div class="big">
      <div class="dot" id="dot"></div>
      <div>
        <div class="t1" id="presence">…</div>
        <div class="t2" id="presenceSub">&nbsp;</div>
      </div>
    </div>
    <div class="grid">
      <div class="stat"><b id="stMov">–</b><span>Bewegung cm</span></div>
      <div class="stat"><b id="stStill">–</b><span>Ruhend cm</span></div>
      <div class="stat"><b id="stMovE">–</b><span>Energie Bew.</span></div>
      <div class="stat"><b id="stStillE">–</b><span>Energie Ruhe</span></div>
    </div>
  </div>

  <div class="card">
    <h2>Wiedergabe</h2>
    <div class="row"><label>Läuft gerade<span class="hint" id="nowPlaying">nichts</span></label>
      <div class="bar" style="flex:1 1 100px"><i id="volBar"></i></div></div>
    <div class="row"><label>Box aktiv<span class="hint">Master-Schalter. Aus = die Box bleibt stumm.</span></label>
      <span class="sw"><input type="checkbox" id="c_enabled" data-cfg="enabled"><span></span></span></div>
    <div class="row"><label>Grundlautstärke<span class="hint">0–21. Der Tagesplan kann sie überschreiben.</span></label>
      <input type="range" min="1" max="21" id="c_volume" data-cfg="volume">
      <b id="volLbl" style="width:26px;text-align:right">–</b></div>
    <div class="btns">
      <button class="btn" onclick="post('/api/play')">Zufällig abspielen</button>
      <button class="btn sec" onclick="post('/api/stop')">Stopp</button>
    </div>
  </div>

  <div class="card">
    <h2>Was passiert, wenn jemand kommt</h2>
    <p class="tl-sum" id="tlSum">…</p>
    <div class="tl" id="tlBar">
      <div class="seg s-in"   id="tlIn"><span></span></div>
      <div class="seg s-play" id="tlPlay"><span></span></div>
      <div class="seg s-out"  id="tlOut"><span></span></div>
      <div class="seg s-cool" id="tlCool"><span></span></div>
    </div>
    <div class="tl-key">
      <span><i class="s-in"></i>Einblenden</span>
      <span><i class="s-play"></i>Ruf</span>
      <span><i class="s-out"></i>Ausblenden</span>
      <span><i class="s-cool"></i>Ruhe danach</span>
    </div>

    <div class="row"><label>Spieldauer<span class="hint" id="hMaxPlay">Wie lange ein Ruf höchstens dauert</span></label>
      <input type="number" id="c_maxPlaySec" data-cfg="maxPlaySec" min="0" max="3600"><span class="unit">s</span></div>
    <div class="row"><label>Ruhe danach<span class="hint">Bis die Box wieder auslösen darf</span></label>
      <input type="number" id="c_cooldownSec" data-cfg="cooldownSec" min="0" max="3600"><span class="unit">s</span></div>
    <div class="row"><label>Einblenden<span class="hint">Damit der Ruf nicht anspringt</span></label>
      <input type="number" id="c_fadeInMs" data-cfg="fadeInMs" min="0" max="10000" step="100"><span class="unit">ms</span></div>
    <div class="row"><label>Ausblenden<span class="hint">Zählt zur Spieldauer, nicht obendrauf</span></label>
      <input type="number" id="c_fadeOutMs" data-cfg="fadeOutMs" min="0" max="10000" step="100"><span class="unit">ms</span></div>
    <div class="row"><label>Nicht zweimal dasselbe<span class="hint">Wiederholung direkt hintereinander vermeiden</span></label>
      <span class="sw"><input type="checkbox" id="c_shuffleNoRepeat" data-cfg="shuffleNoRepeat"><span></span></span></div>
  </div>

  <div class="card">
    <h2>Ambient-Modus</h2>
    <div class="note" style="margin:0 0 8px">Statt eines einzelnen Rufs ein durchgehender
      Klang, solange jemand im Raum ist. Beim Weggehen blendet er aus. Die Sperrzeit
      gilt dabei nicht.</div>
    <div class="row"><label>Dauerklang<span class="hint">Ersetzt die Einzelauslösung</span></label>
      <span class="sw"><input type="checkbox" id="c_ambientMode" data-cfg="ambientMode"><span></span></span></div>
    <div class="row"><label>Datei<span class="hint">Leer = bei jedem Durchlauf eine andere aus dem Set</span></label>
      <input type="text" id="c_ambientFile" data-cfg="ambientFile" maxlength="40" placeholder="/sommer/wald.wav"></div>
    <div class="row"><label>Lautstärke<span class="hint">0 = Grundlautstärke übernehmen</span></label>
      <input type="number" id="c_ambientVolume" data-cfg="ambientVolume" min="0" max="21"></div>
  </div>

  <div class="card">
    <h2>Zähler</h2>
    <div class="grid">
      <div class="stat"><b id="kTrig">–</b><span>Auslösungen</span></div>
      <div class="stat"><b id="kPlays">–</b><span>Abgespielt</span></div>
      <div class="stat"><b id="kQuiet">–</b><span>Stumm-Zeit</span></div>
      <div class="stat"><b id="kCool">–</b><span>Sperrzeit</span></div>
      <div class="stat"><b id="kUp">–</b><span>Laufzeit</span></div>
      <div class="stat"><b id="kBoots">–</b><span>Neustarts</span></div>
    </div>
    <div class="btns"><button class="btn sec" onclick="post('/api/stats/reset',null,'Zähler zurückgesetzt')">Zähler zurücksetzen</button></div>
  </div>
</section>

<!-- ================= SOUNDS ================= -->
<section id="s-sounds">
  <div class="card">
    <h2>Sound-Set</h2>
    <div class="row"><label>Aktives Set<span class="hint">Unterordner auf der SD-Karte. „Wurzelverzeichnis" = alle Dateien direkt auf der Karte.</span></label>
      <select id="setSel" onchange="switchSet()"></select></div>
    <div class="row"><label>Automatisch nach Jahreszeit<span class="hint" id="seasonHint">Sucht Ordner <code>fruehling</code>, <code>sommer</code>, <code>herbst</code>, <code>winter</code></span></label>
      <span class="sw"><input type="checkbox" id="c_autoSeason" data-cfg="autoSeason"><span></span></span></div>
    <div class="note">Lege die Ordner einfach am PC auf der Karte an. Ohne passenden Ordner
      bleibt das aktuelle Set stehen – die Box wird nie stumm, nur weil ein Ordner fehlt.</div>
  </div>

  <div class="card">
    <h2>Hochladen</h2>
    <div id="drop">WAV-Dateien hierher ziehen oder tippen zum Auswählen<br>
      <span style="font-size:12.5px">Landet im Set <b id="dropSet">…</b> · mono, 16 Bit, 22050 Hz</span></div>
    <input type="file" id="fileIn" multiple accept=".wav" hidden>
    <div class="prog" id="upProg"><i></i></div>
    <div class="note">Beim Hochladen pausiert die Wiedergabe kurz, weil der Schreibzugriff
      auf die SD-Karte exklusiv ist.</div>
  </div>

  <div class="card">
    <h2>Sounds im aktiven Set</h2>
    <table class="slist"><thead><tr>
      <th>Datei</th><th class="num">Größe</th><th class="num">×</th><th>Aktiv</th><th></th>
    </tr></thead><tbody id="soundRows"><tr><td colspan="5">Lade…</td></tr></tbody></table>
    <div class="btns">
      <button class="btn sec" onclick="loadSounds(1)">Neu einlesen</button>
    </div>
  </div>
</section>

<!-- ================= SENSOR ================= -->
<section id="s-sensor">
  <div class="card">
    <h2>LD2410C</h2>
    <div class="row"><label>Verbindung<span class="hint" id="radarFw">–</span></label>
      <span class="pill" id="radarState">…</span></div>
    <div class="row"><label>UART benutzen<span class="hint">Aus = nur der OUT-Pin wird ausgewertet.
      Gates lassen sich dann nicht per Browser einstellen.</span></label>
      <span class="sw"><input type="checkbox" id="c_radarUart" data-cfg="radarUart"><span></span></span></div>
  </div>

  <div class="card">
    <h2>Auslösung</h2>
    <div class="row"><label>Signalquelle<span class="hint">UART liefert zusätzlich Distanz und Energie</span></label>
      <select id="c_useUartTrigger" data-cfg="useUartTrigger">
        <option value="0">OUT-Pin (GPIO 27)</option>
        <option value="1">UART-Daten</option></select></div>
    <div class="row"><label>Auf Bewegung reagieren</label>
      <span class="sw"><input type="checkbox" id="c_triggerOnMoving" data-cfg="triggerOnMoving"><span></span></span></div>
    <div class="row"><label>Auf ruhende Person reagieren<span class="hint">Löst auch aus, wenn jemand nur dasitzt</span></label>
      <span class="sw"><input type="checkbox" id="c_triggerOnStationary" data-cfg="triggerOnStationary"><span></span></span></div>
    <div class="row"><label>Mindest-Energie<span class="hint">0 = alles zählt. Höher = nur kräftige Signale.</span></label>
      <input type="range" min="0" max="100" id="c_minEnergy" data-cfg="minEnergy">
      <b id="minEnergyLbl" style="width:30px;text-align:right">–</b></div>
  </div>

  <div class="card">
    <h2>Reichweite</h2>
    <div class="row"><label>Max. Gate Bewegung<span class="hint">Ein Gate ≙ 0,75 m</span></label>
      <select id="c_maxMovingGate" data-cfg="maxMovingGate"></select></div>
    <div class="row"><label>Max. Gate ruhend</label>
      <select id="c_maxStillGate" data-cfg="maxStillGate"></select></div>
    <div class="row"><label>Inaktiv-Dauer<span class="hint">Wie lange Präsenz nach dem letzten Signal gehalten wird</span></label>
      <input type="number" id="c_holdSeconds" data-cfg="holdSeconds" min="0" max="255"> s</div>
  </div>

  <div class="card">
    <h2>Empfindlichkeit pro Gate</h2>
    <div class="note" style="margin:0 0 8px">Höherer Wert = <b>unempfindlicher</b>.
      Links Bewegung, rechts ruhend.</div>
    <div class="gate" style="color:var(--dim);font-size:11.5px;text-transform:uppercase;letter-spacing:.4px">
      <div class="g">Gate</div><div>Bewegung</div><div class="v"></div><div>Ruhend</div><div class="v"></div></div>
    <div id="gateRows"></div>
    <div class="btns">
      <button class="btn" onclick="radarWrite()">In den Sensor schreiben</button>
      <button class="btn sec" onclick="post('/api/radar/read',null,'Aus dem Sensor gelesen',loadConfig)">Aus dem Sensor lesen</button>
    </div>
    <div class="note">Die Werte bleiben dauerhaft im Sensor gespeichert – auch ohne ESP32.</div>
  </div>

  <div class="card">
    <h2>Klimasensor</h2>
    <div class="note" style="margin:0 0 8px">Optionaler DHT11 oder DHT22 an
      <b>GPIO 4</b> (auf dem DevKit als <code>D4</code> beschriftet), <code>VCC</code> an
      <b>3V3</b>, <code>GND</code> an <code>GND</code>. Welcher der beiden es ist, erkennt
      die Box selbst.</div>
    <div class="row"><label>Klimasensor benutzen<span class="hint" id="dhtState">–</span></label>
      <span class="sw"><input type="checkbox" id="c_dhtEnabled" data-cfg="dhtEnabled"><span></span></span></div>
    <div class="row"><label>Leseabstand<span class="hint">Sekunden zwischen zwei Messungen</span></label>
      <input type="number" id="c_dhtIntervalSec" data-cfg="dhtIntervalSec" min="3" max="255"><span class="unit">s</span></div>
    <div class="row"><label>Temperatur-Korrektur<span class="hint">Zehntelgrad. Im Gehäuse misst er meist zu warm.</span></label>
      <input type="number" id="c_dhtTempOffset" data-cfg="dhtTempOffset" min="-100" max="100"><span class="unit">/10 °C</span></div>
  </div>

  <div class="card">
    <h2>Auto-Kalibrierung</h2>
    <div class="note" style="margin:0 0 8px">Der Sensor misst den leeren Raum aus und setzt
      alle Schwellwerte selbst. <b>Während der Messung darf niemand im Erfassungsbereich
      sein</b> – auch nicht seitlich davon.</div>
    <div class="row"><label>Messdauer<span class="hint">Sekunden, in denen der Raum leer bleiben muss</span></label>
      <input type="number" id="calibSecs" value="10" min="5" max="60"></div>
    <div class="btns">
      <button class="btn" id="calibBtn" onclick="calibStart()">Kalibrierung starten</button>
    </div>
    <div class="note" id="calibMsg">Noch nicht ausgeführt.</div>
  </div>

  <div class="card">
    <h2>Live-Ansicht (Engineering-Modus)</h2>
    <div class="row"><label>Energie pro Gate anzeigen<span class="hint">Nur zum Einstellen einschalten –
      der Sensor sendet dabei deutlich mehr Daten.</span></label>
      <span class="sw"><input type="checkbox" id="engSw"><span></span></span></div>
    <div id="engBars" style="margin-top:10px"></div>
  </div>

  <div class="card">
    <h2>Distanzabhängige Lautstärke</h2>
    <div class="row"><label>Aktiv<span class="hint">Je näher jemand steht, desto leiser zwitschert es</span></label>
      <span class="sw"><input type="checkbox" id="c_distanceVolume" data-cfg="distanceVolume"><span></span></span></div>
    <div class="row"><label>Nah ab<span class="hint">cm – hier gilt die Mindestlautstärke</span></label>
      <input type="number" id="c_distNearCm" data-cfg="distNearCm" min="0" max="600"></div>
    <div class="row"><label>Fern ab<span class="hint">cm – hier gilt die volle Lautstärke</span></label>
      <input type="number" id="c_distFarCm" data-cfg="distFarCm" min="0" max="600"></div>
    <div class="row"><label>Mindestlautstärke</label>
      <input type="range" min="1" max="21" id="c_minVolume" data-cfg="minVolume">
      <b id="minVolLbl" style="width:26px;text-align:right">–</b></div>
  </div>

  <div class="card">
    <h2>Sensor-Wartung</h2>
    <div class="btns">
      <button class="btn sec" onclick="post('/api/radar/restart',null,'Sensor startet neu')">Sensor neu starten</button>
      <button class="btn danger" onclick="confirm('Sensor wirklich auf Werkseinstellungen zurücksetzen?')&&post('/api/radar/factory',null,'Sensor zurückgesetzt')">Werkseinstellungen</button>
    </div>
  </div>
</section>

<!-- ================= ZEITPLAN ================= -->
<section id="s-zeit">
  <div class="card">
    <h2>Uhrzeit</h2>
    <div class="row"><label>Aktuelle Zeit der Box</label><b id="clock">--:--:--</b></div>
    <div class="row"><label>NTP-Server<span class="hint">Nur nutzbar, wenn die Box im WLAN hängt</span></label>
      <input type="text" id="c_ntpServer" data-cfg="ntpServer" maxlength="39"></div>
    <div class="row"><label>Zeitzone<span class="hint">POSIX-TZ. Für Deutschland unverändert lassen.</span></label>
      <input type="text" id="c_tz" data-cfg="tz" maxlength="39"></div>
  </div>

  <div class="card">
    <h2>Tagesplan</h2>
    <div class="row"><label>Aktiv<span class="hint">Setzt die Lautstärke je nach Uhrzeit. Aus = immer Grundlautstärke.</span></label>
      <span class="sw"><input type="checkbox" id="c_scheduleEnabled" data-cfg="scheduleEnabled"><span></span></span></div>
    <div class="slot" style="color:var(--dim);font-size:11.5px;text-transform:uppercase;letter-spacing:.4px">
      <div>An</div><div>Ab</div><div>Lautstärke</div><div class="v"></div></div>
    <div id="slotRows"></div>
    <div class="note" id="slotNow">Es gilt jeweils das Fenster, dessen Startzeit zuletzt erreicht
      wurde – wie bei einer Heizungssteuerung. Lautstärke 0 bedeutet stumm.</div>
    <div class="note">Ohne gültige Uhrzeit (kein WLAN, kein NTP) wird der Plan ignoriert –
      die Box bleibt lieber hörbar als versehentlich taub.</div>
  </div>

  <div class="card">
    <h2>Ereignisse</h2>
    <div class="log" id="logBox">…</div>
    <div class="btns"><button class="btn sec" onclick="post('/api/log/clear',null,'Log geleert',loadLog)">Log leeren</button></div>
  </div>
</section>

<!-- ================= WLAN ================= -->
<section id="s-wlan">
  <div class="card">
    <h2>Verbindung</h2>
    <div class="row"><label>Status</label><span class="pill" id="wStat">…</span></div>
    <div class="row"><label>IP-Adresse</label><b id="wIp">–</b></div>
    <div class="row"><label>Signalstärke</label><b id="wRssi">–</b></div>
    <div class="row"><label>Hostname<span class="hint">Erreichbar als http://name.local</span></label>
      <input type="text" id="c_hostname" data-cfg="hostname" maxlength="24"></div>
  </div>

  <div class="card">
    <h2>Mit Heim-WLAN verbinden</h2>
    <div class="nets" id="nets"><div style="color:var(--dim);border:none">Noch nicht gesucht.</div></div>
    <div class="row"><label>Netzwerkname (SSID)</label>
      <input type="text" id="wSsid" maxlength="32" autocapitalize="off" autocorrect="off"></div>
    <div class="row"><label>Passwort</label>
      <input type="password" id="wPass" maxlength="64"></div>
    <div class="btns">
      <button class="btn sec" onclick="scan()">Netze suchen</button>
      <button class="btn" id="btnConn" onclick="connectWifi()">Verbinden &amp; speichern</button>
    </div>
    <div class="note">Der Test dauert bis zu 20 Sekunden. Der Hotspot bleibt währenddessen
      offen, du verlierst diese Seite also nicht.</div>
  </div>

  <div class="card">
    <h2>Eigener Hotspot</h2>
    <div class="row"><label>Name<span class="hint">Wird angezeigt, wenn kein WLAN erreichbar ist</span></label>
      <input type="text" id="c_apSsid" data-cfg="apSsid" maxlength="32"></div>
    <div class="row"><label>Passwort<span class="hint">Leer oder unter 8 Zeichen = offenes Netz</span></label>
      <input type="text" id="c_apPass" data-cfg="apPass" maxlength="64"></div>
    <div class="btns">
      <button class="btn sec" onclick="post('/api/wifi/ap',null,'Hotspot wird geöffnet')">Hotspot jetzt öffnen</button>
    </div>
  </div>
</section>

<!-- ================= SYSTEM ================= -->
<section id="s-system">
  <div class="card">
    <h2>Einrichtung</h2>
    <div class="row"><label>Alle Bauteile prüfen<span class="hint">Führt Schritt für Schritt durch Strom, SD-Karte, Audio, Sensor und Netzwerk</span></label>
      <button class="btn" onclick="wizOpen()">Assistent starten</button></div>
  </div>

  <div class="card">
    <h2>Gerät</h2>
    <div class="row"><label>Firmware</label><b id="sysFw">–</b></div>
    <div class="row"><label>Freier Arbeitsspeicher</label><b id="sysHeap">–</b></div>
    <div class="row"><label>SD-Karte</label><b id="sysSd">–</b></div>
    <div class="row"><label>Laufzeit</label><b id="sysUp">–</b></div>
    <div class="row"><label>Status-LED<span class="hint">Blinkt bei Präsenz</span></label>
      <span class="sw"><input type="checkbox" id="c_ledEnabled" data-cfg="ledEnabled"><span></span></span></div>
  </div>

  <div class="card">
    <h2>Home Assistant / MQTT</h2>
    <div class="row"><label>Aktiv<span class="hint" id="mqttState">–</span></label>
      <span class="sw"><input type="checkbox" id="c_mqttEnabled" data-cfg="mqttEnabled"><span></span></span></div>
    <div class="row"><label>Broker<span class="hint">IP oder Hostname, z. B. 192.168.1.10</span></label>
      <input type="text" id="c_mqttHost" data-cfg="mqttHost" maxlength="39"></div>
    <div class="row"><label>Port</label>
      <input type="number" id="c_mqttPort" data-cfg="mqttPort" min="1" max="65535"></div>
    <div class="row"><label>Benutzer<span class="hint">Leer lassen, wenn der Broker keinen Login verlangt</span></label>
      <input type="text" id="c_mqttUser" data-cfg="mqttUser" maxlength="24" autocapitalize="off"></div>
    <div class="row"><label>Passwort</label>
      <input type="password" id="c_mqttPass" data-cfg="mqttPass" maxlength="32"></div>
    <div class="row"><label>Basis-Topic</label>
      <input type="text" id="c_mqttTopic" data-cfg="mqttTopic" maxlength="24"></div>
    <div class="row"><label>Autodiscovery<span class="hint">Meldet die Box selbständig bei Home Assistant an</span></label>
      <span class="sw"><input type="checkbox" id="c_mqttDiscovery" data-cfg="mqttDiscovery"><span></span></span></div>
    <div class="note">Bei aktiver Autodiscovery erscheint in Home Assistant ein Gerät
      <b>Birdbox</b> mit vier Einträgen: <b>Präsenz</b> (jemand vor dem Sensor – der
      Auslöser für Automationen), <b>Distanz</b> in Zentimetern, <b>Aktiv</b> (Schalter,
      stellt die Box stumm) und <b>Läuft gerade</b> (Name des spielenden Sounds).</div>
    <div class="row"><label>Sensorwerte mitschicken<span class="hint">Bewegung und Ruhe getrennt, Distanzen,
      Signalstärke, Zähler, Lautstärkeregler</span></label>
      <span class="sw"><input type="checkbox" id="c_mqttDetail" data-cfg="mqttDetail"><span></span></span></div>
    <div class="row"><label>Als Auslöser anmelden<span class="hint">Erscheint in HA unter „Wenn“ – ohne Topic-Tipperei</span></label>
      <span class="sw"><input type="checkbox" id="c_mqttTriggers" data-cfg="mqttTriggers"><span></span></span></div>
    <div class="note">Auslöser: <b>Bewegung erkannt</b>, <b>Bewegung vorbei</b>,
      <b>Ruf gestartet</b>, <b>Ruf beendet</b>, <b>Duett-Antwort</b>. Sie liegen auf
      <code id="mqttEventTopic">birdbox/event</code> und feuern nur live – ein
      Neustart von Home Assistant löst sie nicht nachträglich aus.</div>
    <div class="row"><label>Duett<span class="hint">Antwortet, wenn eine zweite Box ruft</span></label>
      <span class="sw"><input type="checkbox" id="c_duetEnabled" data-cfg="duetEnabled"><span></span></span></div>
    <div class="row"><label>Antwort nach<span class="hint">Millisekunden Wartezeit</span></label>
      <input type="number" id="c_duetDelayMs" data-cfg="duetDelayMs" min="0" max="30000" step="100"></div>
    <div class="row"><label>Duett-Topic<span class="hint">Auf beiden Boxen gleich eintragen</span></label>
      <input type="text" id="c_duetTopic" data-cfg="duetTopic" maxlength="32" autocapitalize="off"></div>
    <div class="note">Beide Boxen brauchen denselben Broker und dasselbe Duett-Topic, aber
      <b>verschiedene Gerätenamen</b> – daran erkennt jede den eigenen Ruf und ignoriert ihn.
      Nur die ausgelöste Box meldet sich; eine Antwort löst keine weitere aus.</div>
    <div class="note">Kommandos an <code id="mqttCmdTopic">birdbox/cmd</code>:
      <code>play</code>, <code>stop</code>, <code>on</code>, <code>off</code>,
      <code>volume 12</code>, <code>set sommer</code>.
      Der Zustand liegt auf <code id="mqttStateTopic">birdbox/state</code>.</div>
  </div>

  <div class="card">
    <h2>Einstellungen sichern</h2>
    <div class="row"><label>Sicherung herunterladen<span class="hint">Alle Einstellungen als Textdatei – ohne WLAN- und MQTT-Passwort</span></label>
      <a class="btn" href="/api/backup" download style="text-decoration:none">Herunterladen</a></div>
    <div id="resDrop" style="margin-top:10px">Sicherung hierher ziehen oder tippen zum Wiederherstellen</div>
    <input type="file" id="resIn" accept=".txt" hidden>
    <div class="prog" id="resProg"><i></i></div>
    <div class="note">Praktisch, wenn du eine zweite Box baust – die neun Gate-Empfindlichkeiten
      musst du dann nicht noch einmal von Hand einstellen.</div>
  </div>

  <div class="card">
    <h2>Zugangsschutz</h2>
    <div class="row"><label>Benutzername<span class="hint">Leer lassen = kein Login nötig</span></label>
      <input type="text" id="c_webUser" data-cfg="webUser" maxlength="24" autocapitalize="off"></div>
    <div class="row"><label>Passwort</label>
      <input type="text" id="c_webPass" data-cfg="webPass" maxlength="32"></div>
    <div class="note">Nur ein einfacher Schutz vor Mitbewohnern, keine echte Absicherung –
      die Übertragung läuft unverschlüsselt.</div>
  </div>

  <div class="card">
    <h2>Firmware-Update (OTA)</h2>
    <div id="otaDrop">.bin-Datei hierher ziehen oder tippen</div>
    <input type="file" id="otaIn" accept=".bin" hidden>
    <div class="prog" id="otaProg"><i></i></div>
    <div class="note">In der Arduino IDE: <i>Sketch → Kompilierte Binärdatei exportieren</i>.
      Nicht die <code>.bootloader.bin</code> nehmen. Während des Updates die Box nicht ausschalten.</div>
  </div>

  <div class="card">
    <h2>Neustart &amp; Zurücksetzen</h2>
    <div class="btns">
      <button class="btn sec" onclick="confirm('Box neu starten?')&&post('/api/reboot',null,'Box startet neu…')">Neu starten</button>
      <button class="btn danger" onclick="confirm('Alle Einstellungen inklusive WLAN löschen?')&&post('/api/factory',null,'Zurückgesetzt, Box startet neu…')">Werkseinstellungen</button>
    </div>
    <div class="note">Alternativ: BOOT-Taste beim Einschalten mehr als 3 Sekunden gedrückt halten.</div>
  </div>
</section>
</main>

<!-- ================= EINRICHTUNGSASSISTENT ================= -->
<div class="wiz" id="wiz"><div class="wizbox">
  <div class="wizhead"><b id="wizTitle">…</b><span id="wizSub"></span></div>
  <div class="wizbody" id="wizBody"></div>
  <div class="wizfoot">
    <button class="btn sec" id="wizBack" onclick="wizGo(-1)">Zurück</button>
    <div class="dots" id="wizDots"></div>
    <button class="btn" id="wizNext" onclick="wizGo(1)">Weiter</button>
  </div>
</div></div>

<div id="toast"></div>

<script>
"use strict";
var CFG = {}, ST = {}, busy = false;

/* Abfrageintervall. Bewusst nicht schneller: der ESP32-Webserver nimmt immer
   nur eine Verbindung zur Zeit an, haeufigeres Abfragen macht ihn traeger,
   nicht schneller. Im Assistenten wird kurzzeitig verkuerzt. */
var POLL_MS = 2000;

/* ---------------- Grundfunktionen ---------------- */
function $(id){return document.getElementById(id)}
function esc(s){return String(s==null?"":s).replace(/[<>&"]/g,function(c){
  return {"<":"&lt;",">":"&gt;","&":"&amp;","\"":"&quot;"}[c];})}
function toast(msg,bad){
  var t=$("toast"); t.textContent=msg; t.className="on"+(bad?" bad":"");
  clearTimeout(t._h); t._h=setTimeout(function(){t.className=""},2800);
}
function tab(name){
  var ns=document.querySelectorAll("nav button"), ss=document.querySelectorAll("section");
  for(var i=0;i<ns.length;i++) ns[i].classList.toggle("on", ns[i].dataset.t===name);
  for(var j=0;j<ss.length;j++) ss[j].classList.toggle("on", ss[j].id==="s-"+name);
  if(name==="sounds") loadSounds();
  if(name==="zeit")   loadLog();
  window.scrollTo(0,0);
}
document.querySelectorAll("nav button").forEach(function(b){
  b.onclick=function(){tab(b.dataset.t)};
});

function post(url,body,msg,then){
  var opt={method:"POST"};
  if(body) opt.body=body;
  return fetch(url,opt).then(function(r){
    if(!r.ok) return r.text().then(function(t){ throw new Error(t||("HTTP "+r.status)); });
    return r.text();
  }).then(function(t){
    if(msg) toast(msg);
    if(then) then(t);
    return t;
  }).catch(function(e){ toast(e.message,1); throw e; });
}
function fmtBytes(n){
  if(n<1024) return n+" B";
  if(n<1048576) return (n/1024).toFixed(0)+" kB";
  return (n/1048576).toFixed(1)+" MB";
}
function fmtUp(s){
  var d=Math.floor(s/86400), h=Math.floor(s%86400/3600), m=Math.floor(s%3600/60);
  if(d) return d+"d "+h+"h";
  if(h) return h+"h "+m+"m";
  return m+"m "+(s%60)+"s";
}
function hhmm(min){
  var h=Math.floor(min/60), m=min%60;
  return (h<10?"0":"")+h+":"+(m<10?"0":"")+m;
}
function parseHhmm(s){
  var m=/^(\d{1,2}):(\d{2})$/.exec((s||"").trim());
  if(!m) return null;
  var h=+m[1], mi=+m[2];
  if(h>23||mi>59) return null;
  return h*60+mi;
}

/* ---------------- Konfiguration ---------------- */
function loadConfig(){
  return fetch("/api/config").then(function(r){return r.json()}).then(function(c){
    CFG=c;
    ["c_maxMovingGate","c_maxStillGate"].forEach(function(id){
      var sel=$(id);
      if(sel.options.length) return;
      for(var g=2;g<=8;g++){
        var o=document.createElement("option");
        o.value=g; o.textContent=g+"  (bis "+(g*0.75).toFixed(2).replace(".",",")+" m)";
        sel.appendChild(o);
      }
    });
    buildGates();
    buildSlots();
    buildSets(c);

    document.querySelectorAll("[data-cfg]").forEach(function(el){
      var k=el.dataset.cfg, v;
      if(k==="cooldownSec") v=Math.round(c.cooldownMs/1000);
      else                  v=c[k];
      if(v===undefined) return;
      if(el.type==="checkbox") el.checked=!!v;
      else el.value=(typeof v==="boolean")?(v?1:0):v;
    });
    for(var g=0;g<9;g++){
      $("gm"+g).value=c.moveSens[g];  $("gmv"+g).textContent=c.moveSens[g];
      $("gs"+g).value=c.stillSens[g]; $("gsv"+g).textContent=c.stillSens[g];
    }
    for(var i=0;i<c.slots.length;i++){
      $("su"+i).checked=c.slots[i].used;
      $("ss"+i).value=hhmm(c.slots[i].start);
      $("sv"+i).value=c.slots[i].vol;
      $("svl"+i).textContent=c.slots[i].vol?c.slots[i].vol:"aus";
    }
    $("volLbl").textContent=c.volume;
    $("minVolLbl").textContent=c.minVolume;
    $("minEnergyLbl").textContent=c.minEnergy;
    $("setupBanner").classList.toggle("on", !c.wifiSsid);
    $("sysFw").textContent=c.fw;
    var base=c.mqttTopic||"birdbox";
    $("mqttCmdTopic").textContent=base+"/cmd";
    $("mqttStateTopic").textContent=base+"/state";
    $("mqttEventTopic").textContent=base+"/event";
    $("seasonHint").innerHTML="Sucht Ordner <code>fruehling</code>, <code>sommer</code>, "+
      "<code>herbst</code>, <code>winter</code>"+(c.season?" · aktuell wäre <b>"+esc(c.season)+"</b>":"");
    tlDraw();
  });
}

/* ---------- Zeitleiste ----------
   Zeichnet die vier Abschnitte im Verhaeltnis ihrer Dauer und schreibt
   darueber einen Satz in Klartext. Wird bei jeder Eingabe neu gerufen. */
function tlSec(v){
  if(v>=60){
    var m=Math.floor(v/60), r=Math.round(v%60);
    return r? (m+" min "+r+" s") : (m+" min");
  }
  return (Math.round(v*10)/10).toString().replace(".",",")+" s";
}

function tlDraw(){
  if(!$("tlBar")) return;
  var fin =(+$("c_fadeInMs").value||0)/1000;
  var fout=(+$("c_fadeOutMs").value||0)/1000;
  var maxP=+$("c_maxPlaySec").value||0;
  var cool=+$("c_cooldownSec").value||0;
  var amb =CFG.ambientMode;

  /* Ohne Hoechstdauer ist die Laenge unbekannt - dann eine plausible
     Beispieldauer annehmen, damit die Leiste ein Verhaeltnis zeigt. */
  var offen = (maxP===0);
  var ges   = offen ? Math.max(8, fin+fout+2) : maxP;
  var kern  = Math.max(0.1, ges-fin-fout);

  function seg(id,wert,text){
    var e=$(id);
    e.style.flexGrow=Math.max(wert,0.001);
    e.firstChild.textContent = (wert/ (ges+cool) > 0.11) ? text : "";
    e.title=text;
  }
  seg("tlIn",   fin,  tlSec(fin));
  seg("tlPlay", kern, offen?"ganze Datei":tlSec(kern));
  seg("tlOut",  fout, tlSec(fout));
  seg("tlCool", cool, cool?("Ruhe "+tlSec(cool)):"");

  var s;
  if(amb){
    s="<b>Ambient-Modus:</b> Der Klang blendet in "+tlSec(fin)+" auf und läuft, "+
      "solange jemand im Raum ist"+
      (offen?"":(" – höchstens "+tlSec(ges)))+
      ". Danach blendet er in "+tlSec(fout)+" aus"+
      (offen?".":(" und die Box bleibt "+tlSec(cool)+" still."));
  } else {
    s="Jemand wird erkannt, der Ruf blendet in "+tlSec(fin)+" auf und läuft "+
      (offen?"bis zum Ende der Datei":"noch "+tlSec(kern))+
      ", dann "+tlSec(fout)+" ausblenden. Anschließend bleibt die Box "+
      tlSec(cool)+" still, egal wer vorbeigeht.";
  }
  $("tlSum").innerHTML=s;
  $("hMaxPlay").textContent = offen
    ? "0 = die Datei läuft ganz durch"
    : (amb?"Höchstdauer am Stück":"Wie lange ein Ruf höchstens dauert");
}

["c_fadeInMs","c_fadeOutMs","c_maxPlaySec","c_cooldownSec"].forEach(function(id){
  var e=$(id);
  if(e) e.addEventListener("input",tlDraw);
});

function setCfg(key,val){
  var fd=new FormData();
  if(key==="cooldownSec"){ key="cooldownMs"; val=Math.max(0,Math.round(val))*1000; }
  fd.append(key,(typeof val==="boolean")?(val?1:0):val);
  return fetch("/api/config",{method:"POST",body:fd})
    .then(function(r){ if(!r.ok) throw new Error("HTTP "+r.status); return r.json(); })
    .then(function(c){ CFG=c; })
    .catch(function(e){ toast("Speichern fehlgeschlagen: "+e.message,1); });
}

document.addEventListener("input", function(e){
  var el=e.target;
  if(!el.dataset || !el.dataset.cfg) return;
  if(el.id==="c_volume")    $("volLbl").textContent=el.value;
  if(el.id==="c_minVolume") $("minVolLbl").textContent=el.value;
  if(el.id==="c_minEnergy") $("minEnergyLbl").textContent=el.value;
});
document.addEventListener("change", function(e){
  var el=e.target;
  if(!el.dataset || !el.dataset.cfg) return;
  var v=(el.type==="checkbox")?el.checked:el.value;
  setCfg(el.dataset.cfg,v).then(function(){
    toast("Gespeichert");
    /* Der Ambient-Schalter ändert, was die Zeitleiste bedeutet. */
    if(el.dataset.cfg==="ambientMode"){ CFG.ambientMode=!!v; tlDraw(); }
  });
});

/* ---------------- Sets ---------------- */
function buildSets(c){
  var sel=$("setSel");
  sel.innerHTML="";
  var o=document.createElement("option");
  o.value=""; o.textContent="Wurzelverzeichnis";
  sel.appendChild(o);
  (c.sets||[]).forEach(function(s){
    var e=document.createElement("option");
    e.value=s; e.textContent="/"+s;
    sel.appendChild(e);
  });
  sel.value=c.soundSet||"";
  $("dropSet").textContent=c.soundSet?("/"+c.soundSet):"Wurzelverzeichnis";
}
function switchSet(){
  var fd=new FormData();
  fd.append("name",$("setSel").value);
  post("/api/set",fd,"Set gewechselt",function(){ loadConfig(); loadSounds(); });
}

/* ---------------- Tagesplan ---------------- */
function buildSlots(){
  var box=$("slotRows");
  if(box.children.length) return;
  var h="";
  for(var i=0;i<4;i++){
    h+='<div class="slot">'+
       '<span class="sw" style="width:40px;height:23px"><input type="checkbox" id="su'+i+'"><span></span></span>'+
       '<input type="text" id="ss'+i+'" maxlength="5" placeholder="07:00" style="width:80px">'+
       '<input type="range" min="0" max="21" id="sv'+i+'">'+
       '<div class="v" id="svl'+i+'">–</div></div>';
  }
  box.innerHTML=h;
  for(var k=0;k<4;k++){
    (function(i){
      $("sv"+i).oninput=function(){ $("svl"+i).textContent=this.value>0?this.value:"aus"; };
      $("sv"+i).onchange=function(){ setCfg("slotVolume"+i,this.value).then(okSaved); };
      $("su"+i).onchange=function(){ setCfg("slotUsed"+i,this.checked).then(okSaved); };
      $("ss"+i).onchange=function(){
        var m=parseHhmm(this.value);
        if(m===null){ toast("Uhrzeit bitte als HH:MM angeben",1); return; }
        this.value=hhmm(m);
        setCfg("slotStart"+i,m).then(okSaved);
      };
    })(k);
  }
}
function okSaved(){ toast("Gespeichert"); }

/* ---------------- Gates ---------------- */
function buildGates(){
  var box=$("gateRows");
  if(box.children.length) return;
  var html="";
  for(var g=0;g<9;g++){
    var von=(g*0.75).toFixed(2).replace(".",","), bis=((g+1)*0.75).toFixed(2).replace(".",",");
    html+='<div class="gate" title="'+von+' – '+bis+' m">'+
      '<div class="g">'+g+'</div>'+
      '<input type="range" min="0" max="100" id="gm'+g+'">'+
      '<div class="v" id="gmv'+g+'">–</div>'+
      '<input type="range" min="0" max="100" id="gs'+g+'">'+
      '<div class="v" id="gsv'+g+'">–</div></div>';
  }
  box.innerHTML=html;
  for(var i=0;i<9;i++){
    (function(g){
      $("gm"+g).oninput=function(){ $("gmv"+g).textContent=this.value; };
      $("gs"+g).oninput=function(){ $("gsv"+g).textContent=this.value; };
    })(i);
  }
  var eb=$("engBars"), h2="";
  for(var k=0;k<9;k++){
    h2+='<div class="gbar"><div class="g">Gate '+k+'</div>'+
        '<div class="bar"><i id="eb'+k+'"></i></div><div class="v" id="ebv'+k+'">0</div></div>'+
        '<div class="gbar"><div class="g" style="opacity:.6">ruhend</div>'+
        '<div class="bar"><i class="b2" id="es'+k+'"></i></div><div class="v" id="esv'+k+'">0</div></div>';
  }
  eb.innerHTML=h2;
}

/* ---------- Auto-Kalibrierung ---------- */
var calibWasRunning=false;

function calibStart(){
  var fd=new FormData();
  fd.append("seconds",$("calibSecs").value);
  $("calibBtn").disabled=true;
  $("calibMsg").textContent="Messung läuft – bitte jetzt den Bereich verlassen.";
  post("/api/radar/calib",fd,null).catch(function(){ $("calibBtn").disabled=false; });
}

/* Wird bei jedem Status-Poll aufgerufen. */
function calibShow(s){
  var b=$("calibBtn"), m=$("calibMsg");
  if(!b||s.calib===undefined) return;

  b.disabled=(s.calib===1);
  if(s.calib===1){
    m.textContent=s.calibLeft>0
      ? ("Messung läuft – noch "+s.calibLeft+" s. Bitte nicht im Erfassungsbereich stehen.")
      : "Messung fertig, Sensor rechnet…";
    calibWasRunning=true;
    return;
  }
  m.textContent=s.calibMsg||"Noch nicht ausgeführt.";
  /* Nach dem Ende einmal die Regler nachziehen, sonst zeigen sie alte Werte. */
  if(calibWasRunning){
    calibWasRunning=false;
    if(s.calib===2){ loadConfig(); toast("Kalibrierung abgeschlossen"); }
    else if(s.calib===3) toast(s.calibMsg||"Kalibrierung fehlgeschlagen",1);
  }
}

function radarWrite(){
  var fd=new FormData();
  fd.append("maxMovingGate",$("c_maxMovingGate").value);
  fd.append("maxStillGate", $("c_maxStillGate").value);
  fd.append("holdSeconds",  $("c_holdSeconds").value);
  var mv=[],sv=[];
  for(var g=0;g<9;g++){ mv.push($("gm"+g).value); sv.push($("gs"+g).value); }
  fd.append("moveSens",mv.join(","));
  fd.append("stillSens",sv.join(","));
  toast("Schreibe in den Sensor…");
  post("/api/radar/write",fd,"Sensor hat die Werte übernommen",loadConfig);
}

$("engSw").onchange=function(){
  var on=this.checked;
  var fd=new FormData(); fd.append("on",on?1:0);
  post("/api/radar/eng",fd,on?"Engineering-Modus an":"Engineering-Modus aus");
};

/* ---------------- Status-Polling ----------------
   Der Webserver des ESP32 bedient nur einen Client gleichzeitig. Deshalb wird
   nie parallel abgefragt: die naechste Abfrage startet erst, wenn die vorige
   fertig ist. Bei verstecktem Tab pausiert die Abfrage ganz.                */
var pollBusy=false, pollTimer=null;

function schedulePoll(ms){
  clearTimeout(pollTimer);
  pollTimer=setTimeout(pollStatus, ms);
}
document.addEventListener("visibilitychange", function(){
  if(!document.hidden) schedulePoll(150);
});

function pollStatus(){
  if(pollBusy){ schedulePoll(POLL_MS); return Promise.resolve(); }
  if(document.hidden){ schedulePoll(POLL_MS); return Promise.resolve(); }

  pollBusy=true;
  var ctl = ("AbortController" in window) ? new AbortController() : null;
  var kill = setTimeout(function(){ if(ctl) ctl.abort(); }, 4000);

  function done(){
    pollBusy=false;
    clearTimeout(kill);
    schedulePoll(POLL_MS);
  }

  return fetch("/api/status", ctl?{signal:ctl.signal}:undefined)
    .then(function(r){return r.json()}).then(function(s){
    ST=s;
    $("hNet").textContent=s.net;
    $("hIp").textContent =s.ip;

    $("dot").classList.toggle("on",s.presence);
    $("presence").textContent=s.presence?(s.moving?"Bewegung erkannt":"Jemand ist da"):"Ruhe";
    var sub=[];
    if(!s.enabled)         sub.push("Box ist ausgeschaltet");
    else if(s.quiet)       sub.push("Tagesplan: gerade stumm");
    else if(s.slotVol>=0)  sub.push("Tagesplan: Lautstärke "+s.slotVol);
    if(s.cooldown>0)       sub.push("Sperrzeit noch "+s.cooldown+" s");
    if(!s.radarOk&&s.radarUart) sub.push("Sensor antwortet nicht per UART");
    $("presenceSub").textContent=sub.join(" · ")||"Bereit";

    $("stMov").textContent    = s.movDist   || "–";
    $("stStill").textContent  = s.stillDist || "–";
    $("stMovE").textContent   = s.movEnergy;
    $("stStillE").textContent = s.stillEnergy;

    var pl=s.playing||"";
    $("nowPlaying").textContent = pl?pl.replace(/^.*\//,""):"nichts";
    $("volBar").style.width=(s.vol/21*100)+"%";

    $("kTrig").textContent =s.triggers;
    $("kPlays").textContent=s.plays;
    $("kQuiet").textContent=s.supQuiet;
    $("kCool").textContent =s.supCool;
    $("kUp").textContent   =fmtUp(s.uptime);
    $("kBoots").textContent=s.boots;

    $("clock").textContent=s.time;
    $("slotNow").textContent = s.slot>=0
      ? ("Gerade gilt Fenster "+(s.slot+1)+" mit Lautstärke "+(s.slotVol||"aus")+".")
      : "Kein Fenster aktiv – es gilt die Grundlautstärke.";

    $("wStat").textContent=s.net;
    $("wStat").className  ="pill "+(s.sta?"ok":"");
    $("wIp").textContent  =s.ip;
    $("wRssi").textContent=s.sta?(s.rssi+" dBm"):"–";

    var rs=$("radarState");
    rs.textContent=s.radarUart?(s.radarOk?"verbunden":"keine Daten"):"nur OUT-Pin";
    rs.className  ="pill "+(s.radarUart?(s.radarOk?"ok":"no"):"");
    $("radarFw").textContent=s.radarFw?("Firmware "+s.radarFw):"–";
    calibShow(s);
    $("dhtState").textContent = s.dhtOk
      ? (s.dhtKind+": "+s.temp.toFixed(1).replace(".",",")+" °C, "+Math.round(s.hum)+" %")
      : (CFG.dhtEnabled?"antwortet nicht":"nicht angeschlossen");

    $("mqttState").textContent=s.mqtt;
    $("sysHeap").textContent=fmtBytes(s.heap);
    $("sysUp").textContent  =fmtUp(s.uptime);
    $("sysSd").textContent  =s.sdOk
      ?(s.sounds+" Sounds · "+fmtBytes(s.sdUsedKb*1024)+" / "+fmtBytes(s.sdSizeKb*1024))
      :"nicht gefunden";

    $("engSw").checked=s.eng;
    if(s.eng&&s.gm){
      for(var g=0;g<9;g++){
        $("eb"+g).style.width=s.gm[g]+"%"; $("ebv"+g).textContent=s.gm[g];
        $("es"+g).style.width=s.gs[g]+"%"; $("esv"+g).textContent=s.gs[g];
      }
    }
    if(wizOpenNow) wizLive();
    done();
    return s;
  }).catch(function(){
    $("hNet").textContent="keine Verbindung";
    done();
  });
}

/* ---------------- Sounds ---------------- */
function loadSounds(rescan){
  var url=rescan?"/api/sounds?rescan=1":"/api/sounds";
  return fetch(url).then(function(r){return r.json()}).then(function(list){
    var tb=$("soundRows");
    if(!list.length){
      tb.innerHTML='<tr><td colspan="5" style="color:var(--dim)">'+
        'Keine WAV-Dateien in diesem Set. Lade oben welche hoch.</td></tr>';
      return list;
    }
    var h="";
    list.forEach(function(s){
      var e=encodeURIComponent(s.path);
      h+='<tr><td>'+esc(s.path.replace(/^.*\//,""))+'</td>'+
         '<td class="num">'+fmtBytes(s.size)+'</td>'+
         '<td class="num">'+s.plays+'</td>'+
         '<td><span class="sw" style="width:40px;height:23px">'+
           '<input type="checkbox" '+(s.enabled?"checked":"")+
           ' onchange="toggleSound(\''+e+'\',this.checked)"><span></span></span></td>'+
         '<td style="white-space:nowrap">'+
           '<button class="mini" onclick="playOne(\''+e+'\')">▶</button> '+
           '<button class="mini" onclick="renameOne(\''+e+'\')">✎</button> '+
           '<button class="mini d" onclick="delOne(\''+e+'\')">✕</button></td></tr>';
    });
    tb.innerHTML=h;
    return list;
  });
}
function toggleSound(p,on){
  var fd=new FormData(); fd.append("path",decodeURIComponent(p)); fd.append("on",on?1:0);
  post("/api/sound/enable",fd,on?"Aktiviert":"Deaktiviert");
}
function playOne(p){
  var fd=new FormData(); fd.append("path",decodeURIComponent(p));
  post("/api/sound/play",fd,"Wird abgespielt");
}
function delOne(p){
  var name=decodeURIComponent(p);
  if(!confirm(name.replace(/^.*\//,"")+" wirklich löschen?")) return;
  var fd=new FormData(); fd.append("path",name);
  post("/api/sound/delete",fd,"Gelöscht",function(){loadSounds()});
}
function renameOne(p){
  var full=decodeURIComponent(p), name=full.replace(/^.*\//,"");
  var neu=prompt("Neuer Dateiname (mit .wav, keine Umlaute):",name);
  if(!neu||neu===name) return;
  var fd=new FormData(); fd.append("path",full); fd.append("name",neu);
  post("/api/sound/rename",fd,"Umbenannt",function(){loadSounds()});
}

/* ---------------- Upload ---------------- */
function uploadFiles(files,url,progEl,done){
  if(!files||!files.length) return;
  if(busy){ toast("Es läuft schon eine Übertragung",1); return; }
  busy=true;
  var queue=Array.prototype.slice.call(files), total=queue.length, idx=0;
  progEl.classList.add("on");

  function next(){
    if(!queue.length){
      busy=false;
      progEl.classList.remove("on");
      progEl.firstElementChild.style.width="0";
      if(done) done();
      return;
    }
    var f=queue.shift(); idx++;
    var fd=new FormData(); fd.append("file",f,f.name);
    var xhr=new XMLHttpRequest();
    xhr.open("POST",url);
    xhr.upload.onprogress=function(e){
      if(!e.lengthComputable) return;
      progEl.firstElementChild.style.width=(((idx-1)+e.loaded/e.total)/total*100)+"%";
    };
    xhr.onload=function(){
      if(xhr.status>=200&&xhr.status<300){ toast(f.name+" übertragen"); next(); }
      else { busy=false; progEl.classList.remove("on");
             toast(f.name+": "+(xhr.responseText||("HTTP "+xhr.status)),1); }
    };
    xhr.onerror=function(){ busy=false; progEl.classList.remove("on");
                            toast("Übertragung abgebrochen",1); };
    xhr.send(fd);
  }
  next();
}
function wireDrop(dropId,inputId,url,progId,done){
  var d=$(dropId), inp=$(inputId), pr=$(progId);
  d.onclick=function(){ inp.click(); };
  inp.onchange=function(){ uploadFiles(inp.files,url,pr,done); inp.value=""; };
  ["dragenter","dragover"].forEach(function(ev){
    d.addEventListener(ev,function(e){ e.preventDefault(); d.classList.add("hot"); });
  });
  ["dragleave","drop"].forEach(function(ev){
    d.addEventListener(ev,function(e){ e.preventDefault(); d.classList.remove("hot"); });
  });
  d.addEventListener("drop",function(e){ e.preventDefault(); uploadFiles(e.dataTransfer.files,url,pr,done); });
}
wireDrop("drop","fileIn","/api/upload","upProg",function(){ loadSounds(1); if(wizOpenNow) wizRender(); });
wireDrop("resDrop","resIn","/api/restore","resProg",function(){
  toast("Sicherung eingespielt");
  loadConfig(); loadSounds();
});
wireDrop("otaDrop","otaIn","/api/update","otaProg",function(){
  toast("Update übertragen – die Box startet neu");
  setTimeout(function(){ location.reload(); },9000);
});

/* ---------------- WLAN ---------------- */
function scan(){
  $("nets").innerHTML='<div style="color:var(--dim);border:none">Suche läuft…</div>';
  fetch("/api/wifi/scan?start=1").then(function(){ setTimeout(pollScan,1800); });
}
function pollScan(){
  fetch("/api/wifi/scan").then(function(r){return r.json()}).then(function(d){
    if(d.state==="running"){ setTimeout(pollScan,1200); return; }
    if(!d.nets.length){
      $("nets").innerHTML='<div style="color:var(--dim);border:none">Nichts gefunden.</div>';
      return;
    }
    d.nets.sort(function(a,b){return b.rssi-a.rssi});
    var h="";
    d.nets.forEach(function(n){
      if(!n.ssid) return;
      var bars=n.rssi>-60?"▁▃▅▇":n.rssi>-70?"▁▃▅":n.rssi>-80?"▁▃":"▁";
      h+='<div onclick="pick(this)" data-s="'+esc(n.ssid)+'">'+
         '<span class="s">'+esc(n.ssid)+(n.open?" 🔓":"")+'</span>'+
         '<span class="r">'+bars+" "+n.rssi+'</span></div>';
    });
    $("nets").innerHTML=h;
  });
}
function pick(el){ $("wSsid").value=el.dataset.s; $("wPass").focus(); }

function connectWifi(){
  var ssid=$("wSsid").value.trim();
  if(!ssid){ toast("Bitte einen Netzwerknamen angeben",1); return; }
  var b=$("btnConn"); b.disabled=true; b.textContent="Verbinde…";
  var fd=new FormData(); fd.append("ssid",ssid); fd.append("pass",$("wPass").value);
  return fetch("/api/wifi/connect",{method:"POST",body:fd})
    .then(function(r){return r.json()})
    .then(function(d){
      b.disabled=false; b.textContent="Verbinden & speichern";
      if(d.ok){
        toast("Verbunden! Neue Adresse: "+d.ip);
        $("setupBanner").classList.remove("on");
        alert("Geschafft.\n\nDie Box hängt jetzt im WLAN und ist erreichbar unter:\n\n"+
              "http://"+d.ip+"\nhttp://"+d.host+".local\n\n"+
              "Der Hotspot bleibt noch zwei Minuten offen.");
      } else toast("Verbindung fehlgeschlagen – Passwort prüfen",1);
      loadConfig();
      return d;
    })
    .catch(function(e){
      b.disabled=false; b.textContent="Verbinden & speichern";
      toast("Fehler: "+e.message,1);
    });
}

/* ---------------- Log ---------------- */
function loadLog(){
  fetch("/api/log").then(function(r){return r.json()}).then(function(l){
    if(!l.length){ $("logBox").textContent="Noch nichts passiert."; return; }
    $("logBox").textContent=l.map(function(e){
      var t;
      if(e.ts){
        var d=new Date(e.ts*1000);
        t=("0"+d.getHours()).slice(-2)+":"+("0"+d.getMinutes()).slice(-2)+":"+("0"+d.getSeconds()).slice(-2);
      } else t="+"+fmtUp(Math.floor(e.ms/1000));
      return t.padEnd(10)+" "+e.t;
    }).join("\n");
  });
}

/* ==========================================================
   Einrichtungsassistent
   ========================================================== */
var wizStep=0, wizOpenNow=false, SELF={}, wizAudioOk=null, wizSeen=false, wizEngWasOn=false;

function chk(state,title,detail){
  var ic = state==="ok" ? '<span class="ic ok">✓</span>'
         : state==="no" ? '<span class="ic no">✕</span>'
         : state==="wn" ? '<span class="ic wn">!</span>'
                        : '<span class="ic" style="color:var(--dim)">·</span>';
  return '<div class="chk">'+ic+'<div class="tx"><b>'+title+'</b><span>'+detail+'</span></div></div>';
}
function fix(title,body){ return '<div class="fix"><b>'+title+'</b>'+body+'</div>'; }

var WIZ=[
{
  t:"Willkommen", s:"Schritt für Schritt durch alle Bauteile",
  body:function(){
    return "<p>Dieser Assistent prüft der Reihe nach, ob alles funktioniert: "+
      "Stromversorgung, SD-Karte, Verstärker, Lautsprecher, Radarsensor und Netzwerk.</p>"+
      "<p>Er verändert nichts an deiner Verkabelung – er sagt dir nur, was er sieht, "+
      "und bei einem Problem, woran es typischerweise liegt.</p>"+
      "<p>Du kannst jederzeit abbrechen und später unter <b>System → Assistent starten</b> "+
      "weitermachen.</p>";
  }
},
{
  t:"Board und Strom", s:"Läuft der ESP32 stabil?", auto:true,
  body:function(){
    var s=SELF, h="";
    h+=chk("ok","Board erkannt", s.chip+" · "+s.cores+" Kerne · "+s.mhz+" MHz");
    h+=chk("ok","Flash-Speicher", (s.flashKb/1024).toFixed(0)+" MB · Sketch belegt "+
        s.sketchKb+" kB, frei "+s.freeSketchKb+" kB");
    h+=chk(s.heap>60000?"ok":"wn","Arbeitsspeicher", fmtBytes(s.heap)+" frei");
    h+=chk(s.reset==="Brownout"?"no":"ok","Letzter Neustart", s.reset);
    h+=chk(s.otaReady?"ok":"wn","Firmware-Update über Browser",
        s.otaReady?"möglich":"nicht möglich – Partition Scheme ohne OTA");

    if(s.reset==="Brownout")
      h+=fix("Die Box hatte einen Spannungseinbruch",
        "Das ist der häufigste Fehler bei diesem Aufbau. Prüfe:<ul>"+
        "<li>Sitzt der <b>1000 µF Elko</b> zwischen 5 V und GND?</li>"+
        "<li>Liefert das Netzteil wirklich 2 A?</li>"+
        "<li>Ist das USB-Kabel kurz und ein echtes Datenkabel?</li></ul>");
    if(s.heap<=60000)
      h+=fix("Wenig Arbeitsspeicher frei",
        "Läuft meist trotzdem. Wenn die Box sporadisch neu startet, "+
        "schalte den Engineering-Modus des Sensors aus.");
    return h;
  }
},
{
  t:"SD-Karte", s:"Erkannt, lesbar und beschreibbar?", auto:true,
  body:function(){
    var s=SELF, h="";
    h+=chk(s.sdOk?"ok":"no","Karte erkannt",
        s.sdOk?(fmtBytes(s.sdSizeKb*1024)+" gesamt, "+fmtBytes(s.sdUsedKb*1024)+" belegt")
              :"Keine Karte gefunden");
    if(s.sdOk) h+=chk(s.sdWrite?"ok":"no","Schreibtest", s.sdWriteMsg);

    if(!s.sdOk)
      h+=fix("Karte wird nicht gefunden",
        "<ul><li>Ist sie als <b>FAT32</b> formatiert? exFAT geht nicht.</li>"+
        "<li>Karte höchstens 32 GB.</li>"+
        "<li>CS am <b>GPIO 5</b>, MISO 19, MOSI 23, SCK 18.</li>"+
        "<li>Das Modul braucht <b>3,3 V</b>, nicht 5 V.</li>"+
        "<li>Karte einmal herausnehmen und neu einsetzen.</li></ul>");
    else if(!s.sdWrite)
      h+=fix("Schreiben schlägt fehl",
        "Der Schreibschutz-Schieber an der Adapterkarte kann klemmen. "+
        "Sonst ist die Karte wahrscheinlich am Ende – probier eine andere.");
    return h;
  }
},
{
  t:"Sounds", s:"Sind Vogelstimmen auf der Karte?", auto:true,
  body:function(){
    var s=SELF, h="";
    h+=chk(s.sounds>0?"ok":"wn","Dateien gefunden",
        s.sounds+" WAV-Dateien im Set "+(s.set?("/"+s.set):"Wurzelverzeichnis")+
        (s.sounds?(", davon "+s.soundsOn+" aktiv"):""));
    if(s.setCount>0) h+=chk("ok","Sound-Sets", s.setCount+" Unterordner erkannt");

    if(!s.sounds)
      h+=fix("Noch keine Sounds vorhanden",
        "Du kannst sie später in Ruhe unter <b>Sounds</b> hochladen. Wichtig: "+
        "die Box spielt <b>WAV</b>, kein MP3. Umwandeln geht mit:<br>"+
        "<code>ffmpeg -i vogel.mp3 -ac 1 -ar 22050 -sample_fmt s16 vogel.wav</code>");
    return h;
  }
},
{
  t:"Audio", s:"Kommt Ton aus dem Lautsprecher?",
  body:function(){
    var h="<p>Gleich kommt ein Prüfton. Stell die Box so hin, dass du sie hörst.</p>";
    h+='<div class="ask"><button class="btn" onclick="wizTone()">Prüfton abspielen</button>'+
       '<button class="btn sec" onclick="wizTone(1)">Leiser</button></div>';
    h+='<div class="ask"><button class="btn sec" onclick="wizAudio(1)">Ich höre ihn</button>'+
       '<button class="btn sec" onclick="wizAudio(0)">Kein Ton</button></div>';
    if(wizAudioOk===1) h+=chk("ok","Audio funktioniert","Verstärker und Lautsprecher sind in Ordnung");
    if(wizAudioOk===0)
      h+=fix("Kein Ton – die üblichen Ursachen, in dieser Reihenfolge",
        "<ul><li>Der <b>SD-Pin des MAX98357A muss offen bleiben</b>. Auf GND ist das Modul stumm. "+
        "Das ist mit Abstand der häufigste Fehler.</li>"+
        "<li>DIN → GPIO 22, BCLK → GPIO 26, LRC → GPIO 25. Vertauschte Leitungen geben keinen Ton.</li>"+
        "<li>Lautsprecher an <b>+</b> und <b>−</b> des Moduls, nicht an GND.</li>"+
        "<li>VIN des Moduls an 5 V, GND gemeinsam mit dem ESP32.</li>"+
        "<li>GAIN offen = 9 dB. Für mehr Pegel auf GND legen.</li></ul>");
    return h;
  }
},
{
  t:"Radarsensor", s:"Antwortet der LD2410C?", auto:true,
  body:function(){
    var s=SELF, h="";
    h+=chk(s.radarUart?"ok":"wn","UART aktiviert", s.radarUart?"ja":"aus – nur der OUT-Pin wird gelesen");
    if(s.radarUart)
      h+=chk(s.radarOk?"ok":"no","Datenverbindung",
          s.radarOk?("Sensor meldet Firmware "+s.radarFw):"Keine Frames empfangen");

    if(s.radarUart&&!s.radarOk)
      h+=fix("Sensor antwortet nicht",
        "<ul><li><b>TX und RX müssen gekreuzt sein:</b> Sensor-TX an GPIO 16, Sensor-RX an GPIO 17. "+
        "Das ist der häufigste Fehler.</li>"+
        "<li>Der Sensor braucht <b>5 V</b> an VCC.</li>"+
        "<li>Die Firmware probiert beim Start 256000 und dann 115200 Baud. Nach dem Umstecken "+
        "einmal neu starten.</li>"+
        "<li>Ohne UART funktioniert die Box trotzdem – dann stellst du den Sensor per "+
        "Handy-App ein und liest nur den OUT-Pin.</li></ul>");
    return h;
  }
},
{
  t:"Präsenz", s:"Erkennt der Sensor dich?", live:true,
  body:function(){
    var h="<p>Geh jetzt vor die Box und beweg dich ein wenig. Sobald der Sensor "+
          "anschlägt, springt die Anzeige um.</p>";
    h+='<div class="big"><div class="dot" id="wizDot"></div><div>'+
       '<div class="t1" id="wizPres">warte…</div>'+
       '<div class="t2" id="wizPresSub">&nbsp;</div></div></div>';
    h+=chk(wizSeen?"ok":"","Präsenz mindestens einmal erkannt",
        wizSeen?"Der Sensor arbeitet":"Noch nichts gesehen");
    if(!wizSeen)
      h+=fix("Nichts passiert, obwohl du davorstehst?",
        "<ul><li>Die <b>Antennenseite</b> (glatte Seite mit dem Mäandermuster) muss nach vorn zeigen.</li>"+
        "<li><b>Kein Metall</b> im Strahlengang – vor allem nicht der Lautsprechermagnet.</li>"+
        "<li>Mindestens 5 mm Abstand zur Gehäusewand, Wand höchstens 2 mm dick.</li>"+
        "<li>OUT-Pin am <b>GPIO 27</b>.</li></ul>");
    return h;
  }
},
{
  t:"Reichweite", s:"Wie weit soll die Box schauen?", live:true, eng:true,
  body:function(){
    var h="<p>Die Balken zeigen, wie stark jedes Gate anschlägt. Ein Gate entspricht 0,75 m. "+
          "Geh ein paar Schritte zurück und beobachte, welche Gates reagieren.</p>";
    h+='<div id="wizBars"></div>';
    h+='<div class="row" style="border:none"><label>Reichweite Bewegung</label>'+
       '<select id="wizGate" onchange="wizSetGate()"></select></div>';
    h+='<div class="note">Faustregel für eine Birdbox: Gate 3 (2,25 m). '+
       'Höher heißt, sie zwitschert auch, wenn jemand nur durch den Flur läuft.</div>';
    h+='<div class="ask"><button class="btn" onclick="wizWriteGate()">In den Sensor schreiben</button></div>';
    h+="<p class='note'>Statt die Empfindlichkeit selbst zu schieben, kann der Sensor den "+
       "leeren Raum ausmessen und alle Schwellen selbst setzen. Dafür musst du "+
       "<b>10 Sekunden lang aus dem Erfassungsbereich heraus</b>.</p>";
    h+='<div class="ask"><button class="btn sec" id="wizCalib" onclick="wizCalib()">'+
       'Automatisch kalibrieren</button></div>';
    h+='<div class="note" id="wizCalibMsg"></div>';
    return h;
  }
},
{
  t:"Netzwerk und Zeit", s:"Ist die Box erreichbar?", auto:true,
  body:function(){
    var s=SELF, h="";
    h+=chk(s.sta?"ok":"wn","WLAN",
        s.sta?("verbunden, "+s.rssi+" dBm"):"nicht verbunden – die Box läuft im Hotspot-Modus");
    h+=chk("ok","Adresse", "http://"+s.ip+(s.hostname?("  ·  http://"+s.hostname+".local"):""));
    h+=chk(s.timeOk?"ok":"wn","Uhrzeit",
        s.timeOk?s.time:"noch nicht synchronisiert – ohne WLAN bleibt der Tagesplan aus");
    if(s.mqttEnabled) h+=chk(s.mqttOk?"ok":"no","MQTT", s.mqtt);

    if(s.mqttEnabled&&s.mqttOk)
      h+="<p class='note'>In Home Assistant liegen jetzt vier Einträge: "+
         "<b>Präsenz</b> meldet, ob jemand vor dem Sensor ist – damit schaltest du Licht. "+
         "<b>Distanz</b> gibt den Abstand in Zentimetern. "+
         "<b>Aktiv</b> ist ein Schalter, der die Box stumm stellt. "+
         "<b>Läuft gerade</b> zeigt den Namen des spielenden Sounds.</p>";

    if(!s.sta)
      h+=fix("Ohne WLAN fehlen zwei Dinge",
        "Der Tagesplan und die automatische Jahreszeit brauchen die Uhrzeit, und die kommt "+
        "per NTP aus dem Internet. Alles andere funktioniert auch im Hotspot-Modus. "+
        "Einrichten unter <b>WLAN</b>.");
    if(s.sta&&s.rssi<-78)
      h+=fix("Schwaches Signal",
        "Unter −78 dBm brechen Uploads gern ab. Stell die Box näher an den Router "+
        "oder plane einen Repeater ein.");
    return h;
  }
},
{
  t:"Fertig", s:"Zusammenfassung", auto:true,
  body:function(){
    var s=SELF, h="", probleme=0;
    function line(ok,name,hint){ if(!ok) probleme++; return chk(ok?"ok":"wn",name,hint); }

    h+=line(s.reset!=="Brownout","Stromversorgung", s.reset!=="Brownout"?"stabil":"Spannungseinbruch aufgetreten");
    h+=line(s.sdOk&&s.sdWrite,"SD-Karte", s.sdOk&&s.sdWrite?"lesbar und beschreibbar":"prüfen");
    h+=line(s.sounds>0,"Sounds", s.sounds+" Dateien");
    h+=line(wizAudioOk!==0,"Audio", wizAudioOk===1?"bestätigt":(wizAudioOk===0?"kein Ton":"nicht geprüft"));
    h+=line(!s.radarUart||s.radarOk,"Sensor (UART)", s.radarUart?(s.radarOk?"verbunden":"keine Daten"):"nicht genutzt");
    h+=line(wizSeen,"Präsenzerkennung", wizSeen?"getestet":"nicht getestet");
    h+=line(s.sta,"WLAN", s.sta?"verbunden":"Hotspot-Modus");

    h+= probleme===0
      ? "<p style='margin-top:14px'><b>Alles in Ordnung.</b> Stell die Box hin und probier sie aus.</p>"
      : "<p style='margin-top:14px'>"+probleme+" Punkt"+(probleme>1?"e":"")+" solltest du dir noch ansehen. "+
        "Du kannst den Assistenten jederzeit erneut starten.</p>";
    h+="<p class='note'>Tipp: Lade dir unter <b>System → Einstellungen sichern</b> eine Sicherung "+
       "herunter, sobald alles passt.</p>";
    return h;
  }
}];

function wizOpen(){
  wizStep=0; wizOpenNow=true; wizAudioOk=null; wizSeen=false;
  $("wiz").classList.add("on");
  wizRender();
}
function wizClose(){
  wizOpenNow=false;
  POLL_MS=2000;
  $("wiz").classList.remove("on");
  if(wizEngWasOn){
    var fd=new FormData(); fd.append("on",0);
    fetch("/api/radar/eng",{method:"POST",body:fd});
    wizEngWasOn=false;
  }
}
function wizGo(d){
  if(d>0 && wizStep===WIZ.length-1){
    var fd=new FormData(); fd.append("done",1);
    post("/api/setup/done",fd,"Einrichtung abgeschlossen");
    wizClose();
    return;
  }
  var next=wizStep+d;
  if(next<0){ wizClose(); return; }
  wizStep=next;
  wizRender();
}
function wizRender(){
  var st=WIZ[wizStep];
  $("wizTitle").textContent=st.t;
  $("wizSub").textContent =st.s;
  $("wizBack").textContent=wizStep===0?"Abbrechen":"Zurück";
  POLL_MS = st.live ? 700 : 2000;   // Live-Schritte brauchen mehr Takt
  $("wizNext").textContent=wizStep===WIZ.length-1?"Fertig":"Weiter";

  var dots="";
  for(var i=0;i<WIZ.length;i++)
    dots+='<i class="'+(i===wizStep?"on":(i<wizStep?"done":""))+'"></i>';
  $("wizDots").innerHTML=dots;

  // Engineering-Modus nur im Reichweiten-Schritt
  if(st.eng && !wizEngWasOn){
    var fd=new FormData(); fd.append("on",1);
    fetch("/api/radar/eng",{method:"POST",body:fd});
    wizEngWasOn=true;
  } else if(!st.eng && wizEngWasOn){
    var f2=new FormData(); f2.append("on",0);
    fetch("/api/radar/eng",{method:"POST",body:f2});
    wizEngWasOn=false;
  }

  if(st.auto){
    $("wizBody").innerHTML="<p style='color:var(--dim)'>Prüfe…</p>";
    fetch("/api/selftest").then(function(r){return r.json()}).then(function(s){
      SELF=s;
      if(WIZ[wizStep]===st) $("wizBody").innerHTML=st.body();
    }).catch(function(){
      $("wizBody").innerHTML="<p class='no'>Die Box antwortet nicht. Seite neu laden.</p>";
    });
  } else {
    $("wizBody").innerHTML=st.body();
    if(st.eng) wizBuildGateSel();
  }
}

/* Live-Anzeige waehrend Praesenz- und Reichweiten-Schritt */
function wizLive(){
  var st=WIZ[wizStep];
  if(!st || !st.live) return;

  wizCalibShow(ST);

  if($("wizDot")){
    $("wizDot").classList.toggle("on",ST.presence);
    $("wizPres").textContent=ST.presence?"Erkannt!":"warte…";
    $("wizPresSub").textContent=ST.movDist?("Bewegung in "+ST.movDist+" cm"):
      (ST.stillDist?("Ruhend in "+ST.stillDist+" cm"):"kein Ziel");
    if(ST.presence && !wizSeen){ wizSeen=true; setTimeout(wizRender,400); }
  }

  if($("wizBars") && ST.gm){
    var h="";
    for(var g=0;g<9;g++){
      var m=ST.gm[g], s=ST.gs[g];
      h+='<div class="gbar"><div class="g">Gate '+g+'</div>'+
         '<div class="bar"><i style="width:'+m+'%"></i></div>'+
         '<div class="v">'+m+'</div></div>';
    }
    $("wizBars").innerHTML=h;
  } else if($("wizBars") && !ST.eng){
    $("wizBars").innerHTML='<div class="note">Ohne UART gibt es keine Live-Balken. '+
      'Stell die Reichweite stattdessen per Handy-App ein (HLKRadarTool).</div>';
  }
}
function wizBuildGateSel(){
  var sel=$("wizGate");
  if(!sel) return;
  sel.innerHTML="";
  for(var g=2;g<=8;g++){
    var o=document.createElement("option");
    o.value=g; o.textContent=g+" – bis "+(g*0.75).toFixed(2).replace(".",",")+" m";
    sel.appendChild(o);
  }
  sel.value=CFG.maxMovingGate||3;
}
function wizSetGate(){ /* Wert wird erst beim Schreiben uebernommen */ }
function wizWriteGate(){
  var g=$("wizGate").value;
  var fd=new FormData();
  fd.append("maxMovingGate",g);
  fd.append("maxStillGate",Math.min(g,CFG.maxStillGate||2));
  fd.append("holdSeconds",CFG.holdSeconds||2);
  post("/api/radar/write",fd,"Reichweite gespeichert",loadConfig);
}
function wizCalib(){
  var fd=new FormData();
  fd.append("seconds",10);
  var b=$("wizCalib"), m=$("wizCalibMsg");
  if(b) b.disabled=true;
  if(m) m.textContent="Messung läuft – bitte jetzt zurücktreten.";
  post("/api/radar/calib",fd,null).catch(function(){ if(b) b.disabled=false; });
}
/* Wird aus der Live-Anzeige des Assistenten gefüttert. */
function wizCalibShow(s){
  var b=$("wizCalib"), m=$("wizCalibMsg");
  if(!b||!m||s.calib===undefined) return;
  b.disabled=(s.calib===1);
  if(s.calib===1) m.textContent="Messung läuft – noch "+s.calibLeft+" s.";
  else if(s.calib===2){ m.textContent="Fertig. Die Schwellen stehen jetzt im Sensor."; }
  else if(s.calib===3) m.textContent=s.calibMsg||"Kalibrierung fehlgeschlagen.";
}
function wizTone(quiet){
  var fd=new FormData();
  fd.append("freq",880); fd.append("ms",1500);
  fd.append("vol",quiet?6:(CFG.volume||14));
  post("/api/test/tone",fd);
}
function wizAudio(ok){ wizAudioOk=ok; wizRender(); }

/* ---------------- Start ---------------- */
loadConfig().then(function(){
  pollStatus();
  if(!CFG.wifiSsid) tab("wlan");
  else if(!CFG.setupDone) setTimeout(wizOpen,600);
});
</script>
</body>
</html>
)rawliteral";
