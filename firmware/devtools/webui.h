#pragma once
#include <Arduino.h>
// Einfache Seite: Live-Log (Polling /log), Befehlszeile (POST /cmd), Marker-Schnellzugriff, Log speichern.
static const char WEBUI_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sauna-Steuerung</title>
<style>
:root{--bg:#fff;--fg:#1b1b1b;--mut:#666;--box:#f3f3f3;--acc:#0a6;--bd:#ccc;--g1:#1a8a4a;--g2:#1f6fd1;--g3:#d97a00;--g4:#8a3fc7;--g5:#0e9aa7}
@media(prefers-color-scheme:dark){:root{--bg:#161616;--fg:#e6e6e6;--mut:#999;--box:#1f1f1f;--acc:#3c9;--bd:#444;--g1:#4cc27c;--g2:#5fa2f5;--g3:#f0a030;--g4:#c08af0;--g5:#4cd0dc}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:14px system-ui,sans-serif;display:flex;flex-direction:column;height:100vh;height:100dvh;overflow:hidden;padding:0 16px}
header,#btns,#pend,form{flex:none}
header{display:flex;flex-wrap:wrap;gap:.5rem;align-items:center;padding:.6rem 0}
h1{font-size:1rem;margin:0 1rem 0 0}
#st{color:var(--mut);font-size:.85rem}
#vals{font-weight:600;font-variant-numeric:tabular-nums}#sws{display:flex;gap:.4rem}.sw{display:inline-flex;align-items:center;gap:.35rem;padding:.15rem .6rem;border:1px solid var(--bd);border-radius:999px;color:var(--mut)}.sw::before{content:'';width:.8rem;height:.8rem;border-radius:50%;background:var(--bd)}.sw.on{color:var(--fg);border-color:var(--acc)}.sw.on::before{background:var(--acc)}.sw.ok{color:var(--fg);border-color:#2a9d3c}.sw.ok::before{background:#2a9d3c}.sw.heat{color:var(--fg);border-color:#d33}.sw.heat::before{background:#d33}.sw.warn{color:var(--fg);border-color:#d97a00}.sw.warn::before{background:#d97a00}
#vals i{font-style:normal;color:var(--mut);font-weight:400}
#log{flex:1 1 0;min-height:0;overflow:auto;background:var(--box);border:1px solid var(--bd);border-radius:6px;padding:.5rem;margin:0;font:12px ui-monospace,Consolas,monospace;white-space:pre-wrap;word-break:break-all}
#log .i{color:var(--mut)}#log .m{color:var(--acc);font-weight:600}#log .a{color:var(--g2);font-weight:600}#log .bad{color:#d33}
#btns{display:flex;flex-wrap:wrap;gap:.4rem;padding:.4rem 0}
#btns button{border-width:2px}#btns button.v{border-style:dashed}
.g1{border-color:var(--g1)!important;color:var(--g1)}.g2{border-color:var(--g2)!important;color:var(--g2)}
.g3{border-color:var(--g3)!important;color:var(--g3)}.g4{border-color:var(--g4)!important;color:var(--g4)}.g5{border-color:var(--g5)!important;color:var(--g5)}
.card.g1,.card.g2,.card.g3,.card.g4,.card.g5{color:var(--fg)}
#pend{display:flex;flex-direction:column;gap:.3rem;max-height:30vh;overflow:auto}
.card{display:flex;flex-wrap:wrap;gap:.4rem;align-items:center;border:1px solid var(--acc);border-radius:6px;padding:.3rem .5rem}
.card b{min-width:6.5rem}.card input[type=text]{flex:0 1 9rem}.card input.o{width:3.5rem;flex:none}
form,.row{display:flex;gap:.5rem;padding:.6rem 0}
input[type=text]{flex:1;min-width:0;padding:.4rem;border:1px solid var(--bd);border-radius:6px;background:var(--bg);color:var(--fg)}
button{padding:.4rem .8rem;border:1px solid var(--bd);border-radius:6px;background:var(--box);color:var(--fg);cursor:pointer}
label{color:var(--mut);font-size:.85rem}
</style></head><body>
<header><h1>Sauna-Steuerung</h1><span id="st">verbinde…</span><span id="vals"></span><span id="sws"></span>
<label><input type="checkbox" id="auto" checked> mitscrollen</label>
<label><input type="checkbox" id="onlyinfo"> nur Marker/Infos</label>
<label><input type="checkbox" id="onlycmd"> nur Klartext (Befehle/Antworten)</label>
<button id="pause">Pause</button><button id="save">Log speichern</button><button id="clr">Leeren</button></header>
<pre id="log"></pre>
<div id="btns"></div><div id="pend"></div>
<form id="f"><input type="text" id="cmd" placeholder="mark Ein | note -20 temp=62 | status | log 10 | help" autocomplete="off" autofocus><button>Senden</button></form>
<script>
const $=id=>document.getElementById(id);let since=0,paused=false,lines=[];
const log=$('log');
function cls(l){return /^# [\d:,]+ Befehl/.test(l)?'m':/^# [\d:,]+ Antwort/.test(l)?'a':l[0]=='#'?'i':l.startsWith('{"mark"')||l.startsWith('{"note"')?'m':/"crc_[ab]":0/.test(l)?'bad':''}
function add(l){lines.push(l);if(lines.length>3000)lines.shift();draw1(l)}
function draw1(l){if($('onlycmd').checked&&!/^(# [\d:,]+ (Befehl|Antwort|>|tx)|\{"(mark|note)")/.test(l))return;
 if($('onlyinfo').checked&&cls(l)==''&&!/^\{"(mark|note)"/.test(l)&&l[0]!='#')return;
 const d=document.createElement('div');const c=cls(l);if(c)d.className=c;d.textContent=l;log.appendChild(d);
 while(log.childElementCount>3000)log.removeChild(log.firstChild);if($('auto').checked)log.scrollTop=log.scrollHeight}
function redraw(){log.textContent='';lines.forEach(draw1)}
$('onlyinfo').onchange=redraw;$('onlycmd').onchange=redraw;
async function poll(){if(!paused){try{const r=await fetch('/log?since='+since,{cache:'no-store'});
 if(r.status==200){const n=+r.headers.get('X-Next');const t=await r.text();
  if(n<since){lines=[];log.textContent=''}since=n;t.split('\n').forEach(l=>l&&add(l));$('st').textContent='verbunden, Zeile '+n}
 else $('st').textContent='HTTP '+r.status}catch(e){$('st').textContent='keine Verbindung (ESP neu gestartet?)'}}
 setTimeout(poll,1000)}
// Eingabe-Verlauf wie in der Shell (Pfeil hoch/runter), 10 Einträge, nur im Browser (kein RAM im ESP)
let hist=[],hi=0;try{hist=JSON.parse(localStorage.getItem('cmdhist')||'[]').slice(-10)}catch(x){}hi=hist.length;
$('cmd').onkeydown=e=>{if(e.key=='ArrowUp'&&hi>0){hi--;$('cmd').value=hist[hi];e.preventDefault()}
 else if(e.key=='ArrowDown'&&hi<hist.length){hi++;$('cmd').value=hi<hist.length?hist[hi]:'';e.preventDefault()}};
$('f').onsubmit=async e=>{e.preventDefault();const v=$('cmd').value.trim();if(!v)return;
 if(hist[hist.length-1]!=v){hist.push(v);if(hist.length>10)hist.shift()}hi=hist.length;try{localStorage.setItem('cmdhist',JSON.stringify(hist))}catch(x){}
 try{await fetch('/cmd',{method:'POST',body:v})}catch(x){add('# Senden fehlgeschlagen')}$('cmd').value=''};
$('pause').onclick=()=>{paused=!paused;$('pause').textContent=paused?'Weiter':'Pause'};
$('clr').onclick=()=>{lines=[];log.textContent=''};
$('save').onclick=()=>{const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([lines.join('\n')+'\n']));
 a.download='sauna-log-'+new Date().toISOString().slice(0,19).replace(/[:T]/g,'-')+'.txt';a.click()};
// Schnellzugriff: Marker sofort; Werte-Buttons legen den Zeitpunkt beim Klick fest, der Wert folgt in Ruhe.
// Gruppen: g1 Ofen ein/aus, g5 Verdampfer ein/aus, g2 Lüfter, g3 Einstellungen (set*, Versatz 0), g4 Beobachtungen (Versatz 5 s)
const MARKS=[['ofenein','g1'],['ofenaus','g1'],['verdampferein','g5'],['verdampferaus','g5'],['fanon','g2'],['fanoff','g2']];
const VALS=[['settemp',0,'g3'],['sethum',0,'g3'],['setduration',0,'g3'],['temp',5,'g4'],['hum',5,'g4'],['duration',5,'g4']]; // [Name, Versatz s vor dem Klick, Gruppe]
MARKS.forEach(([m,g])=>{const b=document.createElement('button');b.className=g;b.textContent=m;b.onclick=()=>send('mark '+m);$('btns').appendChild(b)});
[['Lüfter an senden','tx luefter an'],['Lüfter aus senden','tx luefter aus']].forEach(([l,c])=>{const b=document.createElement('button');b.className='g2';b.textContent=l;b.onclick=()=>{if(confirm(l+'? (nur nach: tx unlock, tx mitbedienteil 1, tx fenster cmd)'))send(c)};$('btns').appendChild(b)});
VALS.forEach(([n,off,g])=>{const b=document.createElement('button');b.className='v '+g;b.textContent=n+'=';b.onclick=()=>card(n,off,g);$('btns').appendChild(b)});
async function send(t){try{await fetch('/cmd',{method:'POST',body:t})}catch(x){add('# Senden fehlgeschlagen: '+t)}}
function card(name,off,g){const t0=Date.now(),d=document.createElement('div');d.className='card '+g;
 d.innerHTML='<b></b><input type="text" class="v" placeholder="Wert" autocomplete="off"><label>Versatz s davor</label><input type="text" class="o" inputmode="numeric"><button>Senden</button><button type="button" class="x">\u2715</button>';
 d.querySelector('b').textContent=name+'=  ('+new Date(t0).toLocaleTimeString()+')';
 const v=d.querySelector('.v'),o=d.querySelector('.o');o.value=off;
 const go=async()=>{const val=v.value.trim();if(!val){v.focus();return}
  const lag=Math.max(0,Math.round((Date.now()-t0)/1000+(+o.value||0)));
  await send('note -'+lag+' '+name+'='+val);d.remove()};
 d.querySelector('button').onclick=go;d.querySelector('.x').onclick=()=>d.remove();
 d.onkeydown=e=>{if(e.key=='Enter'){e.preventDefault();go()}};
 $('pend').appendChild(d);v.focus()}
async function vals(){try{const r=await fetch('/werte',{cache:'no-store'});if(r.status==200){const d=await r.json();
 const f=(v,a,u,m=30)=>v==null||a>m?'–':v+u;
 const hm=(v,a,m,s)=>{if(v==null||a>m)return '–';const t=Math.round(v*60),h=Math.floor(t/3600),mi=Math.floor(t%3600/60),sc=t%60;return h+':'+String(mi).padStart(2,'0')+(s?':'+String(sc).padStart(2,'0'):'')+' h'};
 $('vals').innerHTML='<i>Temp</i> '+f(d.tist,d.age_tist,' °C')+' <i>/ Soll</i> '+f(d.tsoll,d.age_tsoll,' °C',1e9)+' &nbsp; <i>Feuchte</i> '+f(d.hist,d.age_hist,' %')+' <i>/ Soll</i> '+f(d.hsoll,d.age_hsoll,' %',1e9)+' &nbsp; <i>Dauer</i> '+hm(d.dauer,d.age_dauer,1e9)+' <i>/ Rest</i> '+(d.rest==null||d.age_rest>30?'–':d.rest>0?hm(d.rest,0,1e9,true):'0:00')+' &nbsp; <i>Nachlauf</i> '+(d.nachlauf==null||d.age_nachlauf>30?'–':d.nachlauf>0?hm(d.nachlauf,0,1e9,true):'0:00');
 const lamp=(k,n,h)=>{const on=d[k],ht=d[h];const c=on&&ht!=null?(ht?' heat':' ok'):on?' on':'';return '<span class="sw'+c+'" title="'+(on==null?'unbekannt':on?(ht==null?'an':ht?'an, heizt':'an, Soll erreicht'):'aus')+'">'+n+(on&&ht?' heizt':'')+'</span>'};
 const tu=d.tuer=='zu'?[' ok','Tür zu']:d.tuer=='offen'?[' heat','Tür offen']:['','Tür?'];
 $('sws').innerHTML=lamp('ofen','Ofen','heizt_ofen')+lamp('verd','Verdampfer','heizt_verd')+'<span class="sw'+(d.fan?' on':'')+'" title="'+(d.fan==null?'unbekannt':d.fan?'an':'aus')+'">Lüfter</span>'+'<span class="sw'+(d.wasser_leer?' warn':d.wasser_leer==null?'':' on')+'" title="'+(d.wasser_leer==null?'unbekannt (Kandidat b3 Bit 0x40, Hypothese)':'Wasser '+(d.wasser_leer?'leer':'voll'))+'">Wasser '+(d.wasser_leer==null?'?':d.wasser_leer?'leer':'voll')+'</span>'+'<span class="sw'+tu[0]+'" title="'+(d.tuer||'unbekannt')+'">'+tu[1]+'</span>'}}catch(e){}
 setTimeout(vals,1000)}
poll();vals();
</script></body></html>)HTML";
