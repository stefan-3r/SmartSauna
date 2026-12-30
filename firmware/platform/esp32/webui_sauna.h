#pragma once
#include <Arduino.h>
#include "lang_gen.h"
// Sauna-Seite (Web-Frontend): gleiche Logik und Gestaltung wie das Display (docs/de/ui.md). Zeichnet das UiModel aus GET /ui,
// Bedienung per POST /ui/event (nur Admin). Quelle: docs/UI/mood-entwurf.html. Die Render-Funktion ist rein (tools/uitest/sauna-render.test.mjs).
static const char SAUNA_HTML[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="Sauna"><meta name="theme-color" content="#f2f2f2">
<link rel="icon" href="/favicon.svg" type="image/svg+xml"><link rel="apple-touch-icon" href="/apple-touch-icon.png">
<title>Sauna</title>
<style>
:root{--schwarz:#000;--grau:#6b6b6b;--linie:#cfcfcf;--weiss:#fff;--orange:#f07800;--blau:#0047bb;--gelb:#ffcc00;--rot:#d40000}
*{box-sizing:border-box}
body{margin:0;background:#e9e9e9;font-family:"Helvetica Neue",Arial,sans-serif;color:var(--schwarz);display:flex;flex-direction:column;align-items:center;min-height:100vh;padding:16px 0}
.s{width:320px;height:480px;background:var(--weiss);position:relative;overflow:hidden;box-shadow:0 0 0 1px #999;display:flex;flex-direction:column;padding:48px 16px 16px;gap:12px}
.s.off{opacity:.45}
#wrap{position:relative;flex:none}#wrap .s{position:absolute;left:0;top:0;transform-origin:0 0}body.voll{padding:0;background:#fff}body.voll .s{box-shadow:none}
.bar{background:#f2f2f2;position:absolute;top:0;left:0;right:0;height:40px;display:flex;align-items:center;padding:0 12px;gap:10px}
.bar.red{background:var(--rot);color:var(--weiss)}
.bar .ico{width:28px;height:28px;stroke-width:1.7}.bar .mode{font-size:15px;font-weight:600;display:flex;align-items:center;gap:6px}
.bar .right{margin-left:auto;display:flex;gap:12px;align-items:center;color:var(--grau)}
.bar.red .right{color:var(--weiss)}
.sync{width:12px;height:12px;border-radius:50%;background:#f5a000;flex:none;margin-right:-4px}.sync.s1{animation:blink 1s steps(1,end) infinite}.sync.s2{background:#d32f2f}.bar.red .sync{box-shadow:0 0 0 2px var(--weiss)}@keyframes blink{50%{opacity:.3}}   /* Abgleich mit der Leistungseinheit: blinkt = setzt den Befehl um, rot = setzt ihn nicht um */
.bar .ib.an{color:#c77700}.bar.red .ib.an{color:var(--weiss)}
.zs{background:#fff3c4;border-radius:12px;padding:3px 10px 3px 8px;gap:6px;font-size:16px}.bar .zs .ico{width:22px;height:22px}.zs{cursor:pointer}.zs.druck{background:#e8cf70!important}
.halb{cursor:pointer;display:inline-block;width:17px;height:28px;overflow:hidden;flex:none;margin-left:-10px;color:var(--grau)}.halb .ico{margin-left:-11px}
.nok{color:var(--grau);opacity:.3}.bar.red .nok{color:var(--weiss);opacity:.55}
.chip{display:inline-flex;align-items:center;gap:4px;background:var(--gelb);color:var(--schwarz);border-radius:10px;padding:2px 8px;font-size:12px;font-weight:600}
.ib{background:none;border:0;padding:0;margin:0;color:inherit;cursor:pointer;display:inline-flex;align-items:center;gap:6px;font:inherit;font-weight:600}
.ib.chip{background:var(--gelb);border-radius:10px;padding:2px 8px}
[data-k]{transition:transform .08s,background-color .08s,box-shadow .12s;-webkit-tap-highlight-color:transparent}
.druck{transform:scale(.97);background-color:rgba(0,0,0,.08)!important}.zeile.druck{transform:none}
[data-k=heiss].druck{background-color:#fdeedf!important}[data-k=feucht].druck{background-color:#e2eaf7!important}.ib.chip.druck{background-color:#d9ad00!important}
.bar .ib.druck:not(.chip){background-color:rgba(0,0,0,.2)!important;box-shadow:0 0 0 6px rgba(0,0,0,.2);border-radius:6px}.bar.red .ib.druck:not(.chip){background-color:rgba(0,0,0,.3)!important;box-shadow:0 0 0 6px rgba(0,0,0,.3)}
.wartet{box-shadow:0 0 0 3px var(--schwarz)}[data-k=heiss].wartet{box-shadow:0 0 0 3px var(--orange)}[data-k=feucht].wartet{box-shadow:0 0 0 3px var(--blau)}.zeile.wartet{box-shadow:inset 4px 0 0 var(--schwarz)}
.ico{width:22px;height:22px;stroke:currentColor;fill:none;stroke-width:2;stroke-linecap:round;stroke-linejoin:round;flex:none}
.ico.m{width:36px;height:36px;stroke-width:1.8}.ico.l{width:56px;height:56px;stroke-width:1.8}.ico.xl{width:104px;height:104px;stroke-width:1.6}.ico.ml{width:44px;height:44px;stroke-width:1.8}
.muted{color:var(--grau)}.stale{color:#b5b5b5}
.btn{border:2px solid var(--schwarz);border-radius:12px;background:var(--weiss);color:inherit;display:flex;align-items:center;justify-content:center;gap:12px;font:inherit;font-size:18px;font-weight:600;cursor:pointer}
.btn.empf{position:relative}.btn.empf::before,.btn.empf::after{content:attr(data-t);position:absolute;top:21px;right:-20px;width:104px;line-height:26px;text-align:center;font-size:15px;font-weight:500;color:#141414;background:rgba(255,204,0,.9);transform:rotate(45deg);clip-path:polygon(0 0,2px 4.33px,0 8.67px,2px 13px,0 17.33px,2px 21.67px,0 26px,104px 26px,102px 21.67px,104px 17.33px,102px 13px,104px 8.67px,102px 4.33px,104px 0);pointer-events:none}.btn.empf::before{content:'';background:rgba(0,0,0,.3);transform:translate(0,2px) rotate(45deg)}.btn.small{font-size:16px;height:48px;padding:0 14px}.btn.ghost{border-color:var(--linie)}.btn.dis{opacity:.35}
.huge{font-size:104px;font-weight:300;line-height:.95;letter-spacing:-3px}.xbig{font-size:92px;font-weight:300;line-height:.95;letter-spacing:-3px}
.mid{font-size:60px;font-weight:300;line-height:1;letter-spacing:-1px}.small{font-size:36px;font-weight:300;line-height:1}.unit{font-size:.38em;font-weight:400;letter-spacing:0}
.track{height:10px;background:#ececec;border-radius:5px;position:relative;margin-top:8px}.track.thin{height:6px}.track>i{position:absolute;left:0;top:0;bottom:0;border-radius:5px}
.lbl{font-size:14px;color:var(--grau)}.ziel-gross{color:var(--grau);text-align:right;font-size:24px;line-height:1.1}.ziel-gross small{display:block;font-size:13px}.ziel-mittel{font-size:18px}
.feucht-info{font-size:36px;font-weight:300;line-height:1}.wort{width:44px;font-size:13px;color:var(--grau);text-align:center;flex:none}
.val{display:flex;align-items:center;gap:10px}.val .ziel{margin-left:auto;text-align:right}
.hint{background:#fff3c4;border-radius:12px;padding:12px 14px}.hint .t{display:flex;align-items:center;gap:8px;font-size:17px;font-weight:600}
.zeile{display:flex;align-items:center;gap:12px;min-height:56px;border:0;border-bottom:1px solid var(--linie);background:none;color:inherit;font:inherit;font-size:20px;width:100%;text-align:left;cursor:pointer;padding:0}
.zeile.warn{background:var(--gelb);border-radius:10px;padding:0 8px;width:calc(100% - 0px)}.zeile.dis{opacity:.4}.zeile .w{margin-left:auto;font-size:18px;color:var(--grau);text-align:right}.zeile .ico.pf{width:18px;height:18px;color:var(--grau)}
.sw{width:51px;height:31px;border-radius:16px;background:#e9e9ea;position:relative;flex:none;transition:background .2s;display:inline-block}.sw::after{content:'';position:absolute;top:2px;left:2px;width:27px;height:27px;border-radius:50%;background:#fff;box-shadow:0 2px 4px rgba(0,0,0,.3);transition:left .2s}.sw.on{background:#34c759}.sw.on::after{left:22px}
.kachel{flex:1;height:84px;border:2px solid var(--linie);border-radius:14px;background:none;font:inherit;font-size:18px;font-weight:600;color:var(--grau);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;cursor:pointer;padding:0}.kachel.on{color:var(--schwarz)}.kachel.on.h{border-color:var(--orange);background:#fdeedf}.kachel.on.f{border-color:var(--blau);background:#e2eaf7}
.pm{width:120px;height:88px;border:2px solid var(--schwarz);border-radius:14px;background:var(--weiss);display:flex;align-items:center;justify-content:center;cursor:pointer;touch-action:manipulation;user-select:none}.pm .ico{width:44px;height:44px;stroke-width:2.4}
button.sb{cursor:pointer;background:none;border:0;font-family:inherit;padding:6px 0 6px 8px;font-weight:400}div.sb{cursor:pointer}
.karte{width:138px;height:200px;border-radius:16px;padding:8px 6px 12px 10px;display:flex;flex-direction:column;justify-content:space-between;background:none;font:inherit;color:inherit;text-align:left;border:0}
.karte.on{border:1.5px solid #cfcfcf;cursor:pointer}.karte.full{width:100%;height:144px}.karte.off{color:#9a9a9a}.karte .track{margin-top:0}
.kr{display:flex;align-items:stretch;gap:2px}.kz{font-weight:300;letter-spacing:-3px;line-height:1}.ks{display:flex;flex-direction:column;align-items:center;justify-content:space-between;width:38px;padding-top:2px}.ku{font-size:19px}
.kzl{font-size:17px}.kmid{display:flex;justify-content:center}.kcol{display:flex;flex-direction:column;gap:6px}.kcol .lbl{text-align:left}.kwz{display:flex;gap:12px}
.pin{position:absolute;inset:0;background:var(--weiss)}.pin .x{position:absolute;left:0;top:0;width:56px;height:48px;background:none;border:0;font-size:22px;color:inherit;cursor:pointer}.pin h1{position:absolute;top:30px;left:0;right:0;margin:0;font-size:24px;font-weight:500;text-align:center}.pin .sub{position:absolute;top:64px;left:0;right:0;text-align:center;font-size:14px;color:var(--grau)}.pin .sub.err{left:50%;right:auto;transform:translateX(-50%);white-space:nowrap;background:var(--gelb);color:var(--schwarz);border-radius:10px;padding:1px 12px;top:62px}.pin .sub.err:empty{display:none}
.dots{position:absolute;top:89px;left:91px;display:flex;gap:22px}.dots i{width:18px;height:18px;border-radius:50%;border:2px solid var(--schwarz)}.dots i.on{background:var(--schwarz)}.dots.err{animation:wackel .12s linear 4}@keyframes wackel{25%{transform:translateX(-12px)}75%{transform:translateX(12px)}}
.pad{position:absolute;top:128px;left:16px;display:grid;grid-template-columns:repeat(3,90px);grid-auto-rows:78px;gap:9px}.pad button{border:2px solid var(--schwarz);border-radius:14px;background:var(--weiss);color:inherit;font:inherit;font-size:32px;display:flex;align-items:center;justify-content:center;cursor:pointer;touch-action:manipulation}.pin.zu .pad button,.pin.zu .dots i{color:#c4c4c4;border-color:#c4c4c4}.gesperrt{position:absolute;left:40px;top:230px;width:240px;height:130px;border-radius:14px;background:var(--gelb);display:flex;flex-direction:column;align-items:center;justify-content:center;font-size:24px;gap:8px}.gesperrt b{font-size:48px;font-weight:400}
.grow{flex:1}.center{text-align:center}
.lst{flex:1;min-height:0;overflow-y:auto;margin:0 -16px;padding:0 16px;background:linear-gradient(#fff 30%,rgba(255,255,255,0)) top/100% 32px no-repeat local,linear-gradient(rgba(255,255,255,0),#fff 70%) bottom/100% 32px no-repeat local,linear-gradient(rgba(0,0,0,.18),rgba(0,0,0,0)) top/100% 12px no-repeat scroll,linear-gradient(rgba(0,0,0,0),rgba(0,0,0,.18)) bottom/100% 12px no-repeat scroll}.lst::-webkit-scrollbar{width:4px}.lst::-webkit-scrollbar-thumb{background:#9a9a9a;border-radius:2px}.lst .zeile:last-child{border-bottom:0}.lst.kompakt .zeile{min-height:46px;font-size:18px}.lst.kompakt .zeile .w{font-size:16px}.lst.kompakt .ico{width:20px;height:20px}
.toast{position:absolute;left:16px;right:16px;bottom:72px;background:var(--schwarz);color:var(--weiss);border-radius:12px;padding:10px;font-weight:500;font-size:18px;text-align:center;pointer-events:none}.toast.warn{background:var(--gelb);color:var(--schwarz)}.toast.err{background:var(--rot);color:var(--weiss)}
#foot{font-size:12px;color:#555;margin:10px 16px 0;max-width:320px;text-align:center}#foot a{color:#555}
</style></head><body>
<svg width="0" height="0" style="position:absolute"><defs>
<symbol id="plus" viewBox="0 0 24 24"><path d="M12 4v16M4 12h16"/></symbol>
<symbol id="minus" viewBox="0 0 24 24"><path d="M4 12h16"/></symbol>
<symbol id="weiter" viewBox="0 0 24 24"><path d="M9 5l7 7-7 7"/></symbol>
<symbol id="zurueck" viewBox="0 0 24 24"><path d="M15 5l-7 7 7 7"/></symbol>
<symbol id="regler" viewBox="0 0 24 24"><path d="M4 7h10M18 7h2M4 17h4M12 17h8"/><circle cx="16" cy="7" r="2"/><circle cx="10" cy="17" r="2"/></symbol>
<symbol id="flamme" viewBox="0 0 24 24"><path d="M12 2c1 4 5 6 5 11a5 5 0 0 1-10 0c0-3 2-4 2-7 1.5 1 2.5 2.5 2.5 4 1-2 .5-5.5.5-8z"/></symbol>
<symbol id="tropfen" viewBox="0 0 24 24"><path d="M12 2.5S5 10.5 5 15a7 7 0 0 0 14 0c0-4.5-7-12.5-7-12.5z"/></symbol>
<symbol id="thermo" viewBox="0 0 24 24"><path d="M12 14.8V4.5a2 2 0 0 0-4 0v10.3a4 4 0 1 0 4 0z"/><path d="M15.5 5h2.5M15.5 8.5h2.5M15.5 12h2.5"/></symbol><symbol id="thermo-voll" viewBox="0 0 24 24"><path d="M12 14.8V4.5a2 2 0 0 0-4 0v10.3a4 4 0 1 0 4 0z" fill="currentColor"/><path d="M15.5 5h2.5M15.5 8.5h2.5M15.5 12h2.5"/></symbol><symbol id="blasen" viewBox="0 0 24 24"><circle cx="8.5" cy="16.5" r="4.2"/><circle cx="17.5" cy="17.5" r="2"/><circle cx="15.5" cy="9.5" r="2.8"/><circle cx="8" cy="6.5" r="1.6"/><circle cx="19.5" cy="4" r="1.3"/></symbol><symbol id="blasen-voll" viewBox="0 0 24 24"><circle cx="8.5" cy="16.5" r="4.2" fill="currentColor"/><circle cx="17.5" cy="17.5" r="2" fill="currentColor"/><circle cx="15.5" cy="9.5" r="2.8" fill="currentColor"/><circle cx="8" cy="6.5" r="1.6" fill="currentColor"/><circle cx="19.5" cy="4" r="1.3" fill="currentColor"/></symbol>
<symbol id="timer" viewBox="0 0 24 24"><path d="M12 3.5A8.5 8.5 0 1 1 5.99 5.99M12 3.5v4M12 12L8.2 8.2"/></symbol>
<symbol id="luefter" viewBox="0 0 24 24"><circle cx="12" cy="12" r="1.6"/><path d="M12 10.4c0-4 1-7 3.5-7s3 3.5-1.5 6.2M13.4 12.8c3.4 2 5.5 4.4 4.2 6.5s-4.5.6-4.6-4.6M10.6 12.8c-3.5 2-6.6 2.6-7.9.5s1.3-4.4 5.8-1.9"/></symbol>
<symbol id="zahnrad" viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z"/></symbol>
<symbol id="wlan" viewBox="0 0 24 24"><path d="M2 8.8a15 15 0 0 1 20 0M5 12.6a10 10 0 0 1 14 0M8.5 16.4a5 5 0 0 1 7 0"/><circle cx="12" cy="20" r=".8"/></symbol>
<symbol id="wlan-x" viewBox="0 0 24 24"><use href="#wlan"/><path d="M3 21L21 3"/></symbol>
<symbol id="mqtt" viewBox="0 0 24 24"><path d="M5 3h14a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2z"/><path fill="currentColor" d="M6 18v-4a4 4 0 0 1 4 4z"/><path d="M6 10.5A7.5 7.5 0 0 1 13.5 18"/><path d="M6 6.2A11.8 11.8 0 0 1 17.8 18"/></symbol>
<symbol id="mqtt-x" viewBox="0 0 24 24"><use href="#mqtt"/><path d="M3 21L21 3"/></symbol>
<symbol id="tuer-offen" viewBox="0 0 24 24"><path d="M5 17V1.5h11V17M1 17h4M13.5 17H23M5 1.5l8.5 5v15.5L5 17"/><circle cx="10.5" cy="12.5" r=".9"/></symbol>
<symbol id="wasser-leer" viewBox="0 0 24 24"><path d="M5.5 4h13l-1.7 16H7.2z"/><path d="M7.6 16.2q1.1-1.4 2.2 0t2.2 0 2.2 0 2.2 0"/><path d="M3 21L21 3"/></symbol>
<symbol id="schloss" viewBox="0 0 24 24"><path d="M5 10.5h14V21H5zM8 10.5V7a4 4 0 0 1 8 0v3.5M12 14.5v2.5"/></symbol>
<symbol id="lampe" viewBox="0 0 24 24"><path d="M5 13a7 7 0 0 1 14 0zM12 3v3M9.5 16.5h5"/></symbol>
<symbol id="lampe-an" viewBox="0 0 24 24"><path fill="currentColor" d="M5 13a7 7 0 0 1 14 0z"/><path d="M12 3v3M12 16v4.5M7 15.5l-2.5 3.5M17 15.5l2.5 3.5"/></symbol>
<symbol id="schliessen" viewBox="0 0 24 24"><path d="M5 5l14 14M19 5L5 19"/></symbol>
<symbol id="uhr" viewBox="0 0 24 24"><circle cx="12" cy="12" r="8.5"/><path d="M12 7v5l3.2 2.2"/></symbol>
<symbol id="wecker" viewBox="0 0 24 24"><circle cx="12" cy="13" r="7.5"/><path d="M12 9v4.2l2.6 1.6M4.2 5.2l3-2.2M19.8 5.2l-3-2.2M6.5 20.2L5 22M17.5 20.2L19 22"/></symbol>
<symbol id="licht" viewBox="0 0 24 24"><path d="M9.5 16v-1.2c0-.9-.5-1.6-1.2-2.3A6 6 0 1 1 15.7 12.5c-.7.7-1.2 1.4-1.2 2.3V16z M9.5 19h5M10.5 21.5h3M2 9h1.5M20.5 9H22M4.5 3.5l1 1M19.5 3.5l-1 1"/></symbol>
<symbol id="licht-gedimmt" viewBox="0 0 24 24"><path d="M9.5 16v-1.2c0-.9-.5-1.6-1.2-2.3A6 6 0 1 1 15.7 12.5c-.7.7-1.2 1.4-1.2 2.3V16z M9.5 19h5M10.5 21.5h3"/></symbol>
<symbol id="licht-aus" viewBox="0 0 24 24"><use href="#licht-gedimmt"/><path d="M3 21L21 3"/></symbol>
<symbol id="aus" viewBox="0 0 24 24"><path d="M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"/></symbol>
<symbol id="haken" viewBox="0 0 24 24"><path d="M4 12.5l5 5L20 6.5"/></symbol>
<symbol id="achtung" viewBox="0 0 24 24"><path d="M12 3L2 20h20L12 3zM12 10v4.5"/><circle cx="12" cy="17.2" r=".7"/></symbol>
</defs></svg>
<div id="wrap"><div id="app" class="s"></div></div><div id="foot"></div>
<script>
)HTML" TR_WEB_JS R"HTML(
const F=(t,a)=>t.replace(/%[su%]/g,x=>x=='%%'?'%':a);
const I=(n,c,st)=>'<svg class="ico '+(c||'')+'"'+(st?' style="'+st+'"':'')+'><use href="#'+n+'"/></svg>';
const OR='color:var(--orange)',BL='color:var(--blau)';
const ICON={HOT:['flamme',OR],HUMID:['tropfen',BL],FREE:['regler',''],VENT_NOW:['luefter',''],VENT_ABORT:['luefter',''],PROGRAM:['regler',''],TIMER:['wecker',''],READY_AT:['wecker',''],SYSTEM:['zahnrad',''],WATER_FILLED:['blasen',''],TEMP:['thermo',''],HUMIDITY:['blasen',''],DURATION:['timer',''],REMAINING:['timer',''],VENT_AFTER:['luefter',''],VENT_DURATION:['luefter',''],AFTERHEAT:['thermo',''],SLEEP_AFTER:['licht-aus',''],CLOCK_OFF:['uhr',''],BRIGHT_NORMAL:['licht',''],BRIGHT_DIM:['licht-gedimmt',''],RESTART:['aus',''],CHILD_LOCK:['schloss',''],LIGHT_AFTER:['lampe',''],INFO:['wlan','']};
function esc(s){return String(s==null?'':s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
function sb(gear,ic,n,lab,cls,ico){const c=I(ic,ico||'');return gear?'<button class="ib '+(cls||'')+'" data-k="status" data-n="'+n+'" aria-label="'+lab+'">'+c+'</button>':'<span class="'+(cls||'')+'">'+c+'</span>'}   // Leistensymbol: auf der Startseite Tipp -> Info-Zeile n
function rechts(m,gear){let r='';if(m.sync)r+='<span class="sync s'+m.sync+'" role="img" aria-label="'+(m.sync==2?T['a11y.sync_fault']:T['a11y.sync_pending'])+'"'+(m.sync==1?' style="animation-delay:-'+(Date.now()%1000)+'ms"':'')+'></span>';   // Blinkphase an der Uhr ausrichten: jeder Neuaufbau der Seite startet die Animation sonst von vorn
 if(m.kisi&&!(gear&&m.state=='AUS'&&m.zeit))r+=sb(gear,'schloss',8,T['setting.child_lock']);   // mit Zeitstart-Chip steht es halb dahinter (modeLabel)
 const eng=gear&&m.lampe&&(m.wasser||m.tuer||((m.kisi||m.sync)&&(m.state!='AUS'||m.zeit)));   // dann ist kein Platz für WLAN/MQTT "alles gut"
 if(m.wasser)r+=sb(gear,'wasser-leer',1,T['info.water_empty'],'chip');if(m.tuer)r+=sb(gear,'tuer-offen',2,T['msg.door_open'],'chip');
 if(m.mqttAn&&!(eng&&m.mqtt))r+=m.mqtt?sb(gear,'mqtt',5,T['a11y.mqtt_on']):sb(gear,'mqtt-x',5,T['a11y.mqtt_off'],'nok');
 if(!(eng&&m.wlan))r+=m.wlan?sb(gear,'wlan',3,T['a11y.wlan_on']):sb(gear,'wlan-x',3,T['a11y.wlan_off'],'nok');
 if(gear&&m.lampe)r+='<button class="ib'+(m.licht?' an':'')+'" data-k="licht" aria-pressed="'+!!m.licht+'" aria-label="'+T[m.licht?'a11y.light_off':'a11y.light_on']+'">'+I(m.licht?'lampe-an':'lampe')+'</button>';
 if(gear||(m.screen!='MENU'&&m.screen!='WERT_DIALOG'&&m.screen!='ZEIT_DIALOG'))r+='<button class="ib" data-k="gear" aria-label="'+T['page.menu']+'">'+I('zahnrad')+'</button>';return r}
function bar(m,links,gear,back){if(m.bus){const st=sb(gear,'achtung',0,T['msg.no_power_unit']);   // rote Leiste nur mit Warndreieck; auf Unterseiten bleibt Zurück erreichbar
  return '<div class="bar red">'+(gear?'':(back||''))+st+'<span class="right">'+rechts(m,gear)+'</span></div>'}
 return '<div class="bar">'+links+'<span class="right">'+rechts(m,gear)+'</span></div>'}
const ZURUECK='<button class="ib" data-k="back" aria-label="'+T['a11y.back']+'">'+I('zurueck')+'</button>';
function zurueck(t,sym){return '<span class="mode">'+ZURUECK+(sym||'')+esc(t)+'</span>'}
function name(m){return m.modus=='TROPFEN'?T['program.steam']:T['program.dry']}
function mtxt(m,k){return m.steam===false?T[k]:name(m)+' · '+T[k]}   // ohne Verdampfer kein Programmname
function msym(m){return m.modus=='TROPFEN'?I('tropfen','',BL):I('flamme','',OR)}
function modeLabel(m){const s=m.state;
 if(s=='AUFHEIZEN')return '<span class="mode">'+msym(m)+mtxt(m,'status.heating')+'</span>';
 if(s=='BETRIEBSBEREIT')return '<span class="mode">'+msym(m)+(m.steam===false?'':name(m)+' · ')+I('haken')+T['status.ready']+'</span>';
 if(s=='LUEFTEN_NACHHEIZEN')return '<span class="mode">'+I('luefter')+T['vent.and_drying']+'</span>';
 if(m.zeit)return '<span class="mode zs" role="button" data-k="status" data-n="6" aria-label="'+T['a11y.open_timer']+'">'+I('wecker')+'<span>'+esc(m.zeit)+'</span>'+(m.wasser&&m.tuer?'':m.zeitP==2?I('tropfen','',BL):I('flamme','',OR))+'</span>'+(m.kisi?'<span class="halb" role="button" data-k="status" data-n="8" aria-label="'+T['setting.child_lock']+'">'+I('schloss')+'</span>':'');   // Zeitstart scharf: Wecker, Zielzeit, Programm (nur Startseite)
 return '<span class="mode muted">'+T['state.off']+'</span>'}
function track(p,farbe,dünn,rechts){return '<div class="track'+(dünn?' thin':'')+'"><i style="width:'+(+p||0)+'%;'+(rechts?'left:auto;right:0;':'')+'background:'+farbe+'"></i></div>'}   // rechts: Balken von rechts verankert, wird links kürzer (Prognose bis bereit)
function btn(k,ic,txt,extra,dis,emp){return '<button class="btn grow'+(dis?' dis':'')+(emp?' empf':'')+'"'+(emp?' data-t="'+T['button.next']+'"':'')+' data-k="'+k+'" style="'+(extra||'')+'">'+ic+txt+'</button>'}
function karte(o,sv){   // Karte: Zahl, rechts Symbol über Einheit, Ziel, Balken; Tipp öffnet die Einstellung (Ereignis soll). Dreistellig: kleinere Zahl. on=false: nur grauer Wert
 const fs=(o.num.length>2&&o.num.indexOf(':')<0)?48:68;
 const pb=Math.max(0,Math.round(fs*0.153-4.3));   // Einheit auf die Grundlinie der Zahl (Arial: Grundlinie 0,153 em über der Unterkante bei line-height 1; Einheit 19 px: 4,3 px)
 const side='<span class="ks" style="padding-bottom:'+pb+'px">'+(o.on?I(o.ic,'',o.st+';width:36px;height:36px'):'<span style="height:36px"></span>')+'<span class="ku">'+o.unit+'</span></span>';
 const zr='<div class="kr"><span class="kz'+(o.on?sv:'')+'" style="font-size:'+fs+'px">'+esc(o.num)+'</span>'+side+'</div>';
 const ziel=o.on&&o.ziel?'<span class="lbl kzl">'+esc(o.ziel)+'</span>':'';
 if(!o.on)return '<div class="karte off">'+zr+'</div>';
 return '<button class="karte on'+(o.mid?' full':'')+'" data-k="soll" data-n="'+o.n+'">'+(o.mid?'<div class="kmid"><div class="kcol">'+zr+ziel+'</div></div>':zr+ziel)+track(o.p,o.f,false,o.r)+'</button>'}
function hhmm(d){return String(d.getHours()).padStart(2,'0')+':'+String(d.getMinutes()).padStart(2,'0')}
function home(m){const s=m.state,v=m.veraltet?' stale':'',h=bar(m,modeLabel(m),true);
 if(s=='AUS'){const cap=t=>'<span class="lbl" style="font-weight:400;font-size:19px">'+esc(t)+'</span>';
  if(m.steam===false)return h+btn('heiss',I('flamme','xl',OR),T['button.start_big']+cap(m.heissInfo),'flex-direction:column;gap:6px;font-size:34px',0,0);   // ohne Verdampfer: eine große Taste
  return h+btn('heiss',I('flamme','xl',OR),T['program.dry']+cap(m.heissInfo),'flex-direction:column;gap:6px;font-size:34px',0,m.empf==1)+btn('feucht',I('tropfen','xl',BL),T['program.steam']+cap(m.feuchtGesperrt?T['info.water_empty']:m.feuchtInfo),'flex-direction:column;gap:6px;font-size:34px',m.feuchtGesperrt,m.empf==2)}
 if(s=='WARTET_AUF_LUEFTUNG')return h+btn('heiss',I('flamme','l',OR),T[m.steam===false?'button.start_big':'program.dry'],'flex:1;flex-direction:column;gap:4px;font-size:34px')+(m.steam===false?'':btn('feucht',I('tropfen','l',BL),T['program.steam'],'flex:1;flex-direction:column;gap:4px;font-size:34px',m.feuchtGesperrt))+
  '<div class="hint"><div class="t">'+I('luefter')+T['vent.not_ventilated']+'</div><div style="display:flex;align-items:center;gap:6px;font-size:16px;margin:6px 0 10px 2px">'+I('timer','','width:18px;height:18px')+F(T['vent.starts_in'],Math.ceil(m.restSek/60))+'</div>'+
  '<div style="display:flex;gap:10px"><button class="btn small" style="flex:1;height:52px" data-k="lueften">'+T['vent.now']+'</button><button class="btn small" style="height:52px;background:transparent;border-color:rgba(0,0,0,.35);font-weight:400" data-k="skip">'+T['button.skip']+'</button></div></div>';
 const aus='<div class="grow"></div><button class="btn small ghost" data-k="aus" style="align-self:flex-end;width:120px">'+I('aus')+T['button.off']+'</button>';
 if(s=='AUFHEIZEN'||s=='BETRIEBSBEREIT'){   // gleiche Größe in allen Phasen
  const k=o=>karte(o,v);
  if(m.steam===false)return h+k({num:m.istT,unit:'°C',ic:m.hO?'thermo-voll':'thermo',st:OR,ziel:m.ziele?F(T['main.target_temp'],m.sollT):'',p:m.bT,f:'var(--orange)',n:0,on:true,mid:true})+   // ohne Verdampfer: Temperatur in voller Breite
   k({num:m.rest,unit:'h',ic:'timer',st:'',ziel:F(T[m.etaAnzeige?'main.ready_at':'main.of_hours'],m.etaAnzeige?m.bereitUm||hhmm(new Date(Date.now()+m.etaMin*60000)):m.gesamt),p:m.bZ,f:'var(--schwarz)',n:2,on:true,mid:true,r:!!m.etaAnzeige})+aus;
  return h+'<div class="kwz">'+k({num:m.istT,unit:'°C',ic:m.hO?'thermo-voll':'thermo',st:OR,ziel:m.ziele?F(T['main.target_temp'],m.sollT):'',p:m.bT,f:'var(--orange)',n:0,on:true})+
   k({num:m.istH,unit:'%',ic:m.hV?'blasen-voll':'blasen',st:BL,ziel:m.wasser?T['info.water_empty']:m.ziele?F(T['main.target_humidity'],m.sollH):'',p:m.bH,f:'var(--blau)',n:1,on:!!m.zeigeH})+'</div>'+
   k({num:m.rest,unit:'h',ic:'timer',st:'',ziel:F(T[m.etaAnzeige?'main.ready_at':'main.of_hours'],m.etaAnzeige?m.bereitUm||hhmm(new Date(Date.now()+m.etaMin*60000)):m.gesamt),p:m.bZ,f:'var(--schwarz)',n:2,on:true,mid:true,r:!!m.etaAnzeige})+aus}
 if(s=='LUEFTEN_NACHHEIZEN')return h+'<div class="center" style="margin-top:8px">'+I('luefter','','width:88px;height:88px;stroke-width:1.6')+'<div data-k="soll" data-n="2" role="button" style="cursor:pointer;width:100%"><div class="val" style="justify-content:center;margin-top:6px">'+I('timer','ml')+'<span class="huge'+v+'">'+esc(m.rest)+'</span></div><div class="lbl ziel-mittel" style="margin-top:4px">'+T['main.hours_left']+' · '+F(T['main.of_hours'],esc(m.gesamt))+'</div>'+track(m.bZ,'var(--schwarz)',1)+'</div></div>'+
  '<div class="val" style="margin-top:12px">'+I('thermo','m')+'<span class="mid'+v+'">'+esc(m.istT)+'<span class="unit"> °C</span></span></div>'+aus.replace('data-k="aus"','data-k="abbrechen"').replace(I('aus')+T['button.off'],T['button.cancel']).replace('width:120px','width:140px');
 return h}
const AKT_ZEILE={VENT_NOW:1,VENT_ABORT:1,WATER_FILLED:1};   // Listenzeilen, die etwas an der Anlage auslösen (Wartezustand bis zur Antwort)
function liste(m){let x=bar(m,zurueck(m.title),false,ZURUECK)+'<div class="lst'+(m.items.length>5?' kompakt':'')+'">';   // scrollbar; ab 6 Zeilen gestaucht (System: 7)
 m.items.forEach((it,i)=>{const ic=ICON[it.id]||['',''];const sym=ic[0]?I(ic[0],m.screen=='PROGRAMM_WAHL'||m.screen=='SYSTEM_LISTE'||m.screen=='MENU'?'':'m',ic[1]):'';
  if(it.t==3){const f=it.s==2;x+='<div style="display:flex;gap:10px;margin:12px 0"><button class="kachel'+(f?'':' on h')+'" data-k="item" data-n="10">'+I('flamme','m',OR)+T['program.dry']+'</button><button class="kachel'+(f?' on f':'')+'" data-k="item" data-n="11">'+I('tropfen','m',BL)+T['program.steam']+'</button></div>';return}   // Programmwahl als zwei Kacheln
  if(it.t==4){const a=it.k==1;x+='<button class="btn" data-k="item" data-n="'+i+'" style="width:100%;height:'+(a?64:52)+'px;margin-top:14px;'+(a?'background:var(--gelb);border-color:var(--gelb);font-size:16px':'')+'">'+I(a?'achtung':'aus')+(a?T['setting.restart_confirm']:esc(it.l))+'</button>'+(a?'':'<div class="lbl center" style="margin-top:6px">'+T['setting.tap_twice']+'</div>');return}   // Taster (Neustart), scharf: gelb mit Rückfrage
  if(it.t==2){x+='<div class="zeile'+(it.k==1?' warn':'')+'" style="cursor:default">'+sym+esc(it.l)+'<span class="w">'+esc(it.v)+'</span></div>';return}   // reine Anzeige: kein Pfeil, nicht antippbar
  const sw=it.t==1;   // Schalter (Ein/Aus) wie unter iOS
  x+='<button class="zeile'+(it.e?'':' dis')+(it.k==1?' warn':'')+'" data-k="item" data-n="'+i+'"'+(AKT_ZEILE[it.id]?' data-a="1"':'')+(sw?' role="switch" aria-checked="'+!!it.s+'"':'')+'>'+sym+esc(it.l)+'<span class="w">'+(sw?'<span class="sw'+(it.s?' on':'')+'"></span>':esc(it.v))+'</span>'+(sw?'':I('weiter','pf'))+'</button>'});
 x+='</div>';if(m.start)x+='<button class="btn" data-k="start" style="height:64px;font-size:22px">'+T['button.start']+'</button>';return x}
function dialog(m){const f=(+m.dlg.f||0)*4.901,fa={ORANGE:'var(--orange)',BLAU:'var(--blau)',SCHWARZ:'var(--schwarz)'}[m.dlg.c]||'var(--schwarz)';
 return bar(m,zurueck(m.dlg.l),false,ZURUECK)+'<div style="position:relative;width:240px;height:240px;margin:4px auto 0"><svg width="240" height="240" viewBox="0 0 240 240" style="position:absolute;inset:0;transform:rotate(135deg)">'+
  '<circle cx="120" cy="120" r="104" fill="none" stroke="#ececec" stroke-width="10" stroke-linecap="round" stroke-dasharray="490.1 653.5"/>'+
  '<circle cx="120" cy="120" r="104" fill="none" stroke="'+fa+'" stroke-width="10" stroke-linecap="round" stroke-dasharray="'+f.toFixed(1)+' 653.5"/></svg>'+
  '<div style="position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center"><div class="xbig" style="font-size:'+(m.dlg.v.length>6?64:76)+'px">'+esc(m.dlg.v.split(' ')[0])+(m.dlg.v.indexOf(' ')>0?'<span class="unit">'+esc(m.dlg.v.slice(m.dlg.v.indexOf(' ')))+'</span>':'')+'</div></div></div>'+
  '<div style="display:flex;justify-content:space-between;margin-top:6px"><button class="pm" data-k="minus" data-hold="1" aria-label="'+T['a11y.minus']+'">'+I('minus')+'</button><button class="pm" data-k="plus" data-hold="1" aria-label="'+T['a11y.plus']+'">'+I('plus')+'</button></div>'+
  (m.dlg.i?'<div class="lbl" style="text-align:center">'+esc(m.dlg.i)+'<br>'+esc(m.dlg.i2)+'</div>':'')+
  '<div class="grow"></div><button class="btn small" data-k="fertig">'+T['button.done']+'</button>'}
function info(m){const lv=['','color:#7a5c00','color:var(--rot)'];   // scrollbar; Stufe 1 Warnung, 2 Störung; nur die Zeile Wasser leer ist antippbar (e)
 return bar(m,zurueck(T['page.info']),false,ZURUECK)+'<div class="lst kompakt">'+m.items.map((it,i)=>(it.e?'<button class="zeile'+(m.focus===i?' fokus':'')+'" data-k="item" data-n="'+i+'" data-a="1">':'<div class="zeile'+(m.focus===i?' fokus':'')+'" style="cursor:default">')+esc(it.l)+'<span class="w" style="'+(lv[it.k]||'')+(it.k?';font-weight:600':'')+'">'+esc(it.v)+'</span>'+(it.e?'</button>':'</div>')).join('')+'</div>'}
function zeitdialog(m){const v=String(m.dlg.v),sp=(n,t)=>'<div style="width:128px;display:flex;flex-direction:column;align-items:center;gap:12px"><button class="pm" style="width:128px;height:96px" data-k="zeit" data-n="'+(n*2)+'" data-hold="1" aria-label="'+T['a11y.plus']+'">'+I('plus')+'</button><div class="xbig" style="font-size:76px">'+esc(t)+'</div><button class="pm" style="width:128px;height:96px" data-k="zeit" data-n="'+(n*2+1)+'" data-hold="1" aria-label="'+T['a11y.minus']+'">'+I('minus')+'</button></div>';   // Uhrzeit: Stunde und Minute, Plus über und Minus unter der Zahl
 return bar(m,zurueck(m.dlg.l),false,ZURUECK)+'<div style="display:flex;justify-content:space-between;align-items:center;margin-top:8px">'+sp(0,v.slice(0,2))+'<span class="xbig" style="font-size:76px">:</span>'+sp(1,v.slice(3,5))+'</div><div class="grow"></div><button class="btn small" data-k="fertig">'+T['button.done']+'</button>'}
function pin(m){const z=m.sperre>0,b=(n,t,l)=>'<button'+(z?' disabled':' data-k="pin" data-n="'+n+'"')+(l?' aria-label="'+l+'"':'')+'>'+t+'</button>';
 let pad='';for(let i=1;i<10;i++)pad+=b(i,i);pad+='<span></span>'+b(0,0)+b(10,I('zurueck','m'),T['a11y.delete']);
 return '<div class="pin'+(z?' zu':'')+'"><button class="x" data-k="back" aria-label="'+T['button.cancel']+'">'+I('schliessen')+'</button><h1>'+esc(m.title)+'</h1><div class="sub'+(m.pinF?' err':'')+'">'+(z?'':esc(m.dlg.l))+'</div><div class="dots'+(m.pinF&&!z?' err':'')+'">'+[0,1,2,3].map(i=>'<i'+(i<m.pinN?' class="on"':'')+'></i>').join('')+'</div><div class="pad">'+pad+'</div>'+
  (z?'<div class="gesperrt">'+T['main.locked']+'<b>'+Math.floor(m.sperre/60)+':'+String(m.sperre%60).padStart(2,'0')+'</b></div>':'')+'</div>'}
function pinEcho(wurzel,n){const d=[...wurzel.querySelectorAll('.dots i')];let c=wurzel.querySelectorAll('.dots i.on').length;if(c==4)c=0;c=n==10?Math.max(0,c-1):c+1;
 d.forEach((x,i)=>x.classList.toggle('on',i<c));const s=wurzel.querySelector('.sub.err');if(s){s.classList.remove('err');s.textContent=''}return c==4}   // true: Code vollständig
function pinNachfuehren(p,m){const h=p.querySelector('h1'),s=p.querySelector('.sub'),z=m.sperre>0;   // false: anderer Aufbau nötig. Die Tasten bleiben stehen, sonst verfallen Tipps
 if(z||p.classList.contains('zu')||h.textContent!=m.title)return false;
 s.textContent=m.dlg.l;s.classList.toggle('err',!!m.pinF);const d=p.querySelector('.dots');d.classList.toggle('err',!!m.pinF);[...d.children].forEach((x,i)=>x.classList.toggle('on',i<m.pinN));return true}
function render(m){const body=m.screen=='PIN'?pin(m):m.screen=='HOME'?home(m):m.screen=='WERT_DIALOG'?dialog(m):m.screen=='ZEIT_DIALOG'?zeitdialog(m):m.screen=='INFO'?info(m):liste(m);
 return body+(m.msg?'<div class="toast'+(['',' warn',' err'][m.msgArt]||'')+'">'+esc(m.msg)+'</div>':'')}
function foot(m){let t=m.plant=='SIM'?T['web.system_sim']:m.plant=='LIVE'?'':T['web.system_monitor'];
 if(!m.rw)t+=' '+T['web.read_only'];if(m.dev)t+=' <a href="/analyse">'+T['web.analysis']+'</a>';return t.trim()}
if(typeof document!=='undefined'&&document.getElementById){
 document.documentElement.lang=T['web.lang'];document.title=T['web.title'];
 const app=document.getElementById('app'),fo=document.getElementById('foot');let kette=Promise.resolve(),pinOffen=0,tipps=0,last='',hold=null,ro=false,down=0,pend=null,gedrueckt=null;
 const AKTION={heiss:1,feucht:1,aus:1,lueften:1,skip:1,abbrechen:1,start:1};   // geht an die Anlage: Rahmen bleibt betont, bis die Steuerung reagiert hat (höchstens 1,5 s)
 const KEY=t=>t.replace(/"restSek":(\d+)/,(m,s)=>'"restSek":'+Math.ceil(s/60));   // Sekundenzähler nicht als Änderung werten: sonst baut jede Sekunde das DOM neu und Klicks gehen verloren
 let seite='';
 function zeichne(m){const p=app.querySelector('.pin');if(m.screen=='PIN'&&p&&pinNachfuehren(p,m)){seite=m.screen+m.title;return}const s=m.screen+m.title,l=app.querySelector('.lst'),y=l&&s==seite?l.scrollTop:0;seite=s;ro=!m.rw;app.innerHTML=render(m);const n=app.querySelector('.lst');if(n)n.scrollTop=y;const fk=app.querySelector('.fokus');if(fk)fk.scrollIntoView({block:'nearest'});fo.innerHTML=foot(m)}
 async function poll(){try{const vor=tipps,r=await fetch('/ui',{cache:'no-store'});if(r.status==200){const t=await r.text();app.classList.remove('off');
   if(!pend&&!pinOffen&&vor==tipps&&Date.now()-down>2000&&KEY(t)!=KEY(last)){last=t;zeichne(JSON.parse(t))}}else app.classList.add('off')}catch(e){app.classList.add('off')}
  setTimeout(poll,1000)}
 async function send(k,n,el){if(ro){return}const akt=el&&(AKTION[k]||el.dataset.a);if(akt){el.classList.add('wartet');pend={key:KEY(last),seit:Date.now()}}
  const post=()=>fetch('/ui/event',{method:'POST',body:k+(n!=null&&n!=''?' '+n:'')}).catch(()=>{});kette=kette.then(post);await kette;setTimeout(akt?warte:refresh,120)}   // Kette: Reihenfolge schneller Tipps (Code) bleibt erhalten
 async function warte(){   // Wartezustand: neu zeichnen, sobald sich das Modell geändert hat; sonst nach 1,5 s Hinweis statt stiller Untätigkeit
  try{const r=await fetch('/ui',{cache:'no-store'});if(r.status==200){const t=await r.text();if(KEY(t)!=pend.key){pend=null;last=t;zeichne(JSON.parse(t));return}}}catch(e){}
  if(Date.now()-pend.seit<1500){setTimeout(warte,150);return}
  pend=null;app.querySelectorAll('.wartet').forEach(x=>x.classList.remove('wartet'));
  app.insertAdjacentHTML('beforeend','<div class="toast warn">'+T['web.no_reaction']+'</div>');setTimeout(()=>{const x=app.querySelector('.toast');if(x&&x.textContent==T['web.no_reaction'])x.remove()},3000)}
 async function refresh(){try{const vor=tipps,r=await fetch('/ui',{cache:'no-store'});if(r.status==200){const t=await r.text();if(pinOffen||vor!=tipps)return;last=t;zeichne(JSON.parse(t))}}catch(e){}}
 async function pinTipp(n){if(ro)return;const fertig=pinEcho(app,+n),nr=++tipps;pinOffen++;   // Punkte sofort, Senden im Hintergrund
  kette=kette.then(()=>fetch('/ui/event',{method:'POST',body:'pin '+n}).catch(()=>{}));await kette;pinOffen--;last='';if(fertig&&nr==tipps)setTimeout(refresh,120)}
 app.addEventListener('click',e=>{const t=e.target.closest('[data-k]');if(!t||t.dataset.hold)return;if(t.dataset.k=='pin'){if(!e.detail)pinTipp(t.dataset.n);return}send(t.dataset.k,t.dataset.n,t)});
 app.addEventListener('pointerdown',e=>{down=Date.now();const d=e.target.closest('[data-k]');if(d&&!ro){d.classList.add('druck');gedrueckt=d}if(d&&d.dataset.k=='pin')pinTipp(d.dataset.n);   // Ziffern zählen beim Aufsetzen
  const t=e.target.closest('[data-hold]');if(!t)return;send(t.dataset.k,t.dataset.n);
  hold=setTimeout(()=>{hold=setInterval(()=>send(t.dataset.k,t.dataset.n),130)},450)});
 const stop=()=>{clearTimeout(hold);clearInterval(hold);hold=null};
 ['pointerup','pointercancel'].forEach(ev=>document.addEventListener(ev,()=>{setTimeout(()=>{down=0},60);const g=gedrueckt;gedrueckt=null;if(g)setTimeout(()=>g.classList.remove('druck'),Math.max(0,120-(Date.now()-down)))}));   // Druck mindestens 120 ms sichtbar   // Neuzeichnen erst nach dem Loslassen (Klick kommt vorher an)
 ['pointerup','pointerleave','pointercancel'].forEach(ev=>app.addEventListener(ev,stop));
 poll()}
// Skalierung: Layout bleibt 320 px breit, wird per Transform bis KMAX (iPhone-Pro-Max-Breite) vergrößert; auf dem Handy füllt die Seite den Schirm
(function(){if(typeof document=='undefined')return;const KMAX=1.35,w=document.getElementById('wrap'),a=document.getElementById('app'),fo=document.getElementById('foot');
 function fit(){const vw=innerWidth,vh=innerHeight,voll=vw<=500,pad=voll?0:16,fh=voll?0:fo.offsetHeight+10,av=vh-2*pad-fh,k=Math.min(KMAX,vw/320,av/480),h=voll?av/k:480;
  document.body.classList.toggle('voll',voll);a.style.width='320px';a.style.height=h+'px';a.style.transform='scale('+k+')';w.style.width=320*k+'px';w.style.height=h*k+'px'}
 fit();addEventListener('resize',fit);addEventListener('orientationchange',fit);new MutationObserver(fit).observe(fo,{childList:true})})();
</script></body></html>)HTML";
