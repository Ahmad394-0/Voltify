#pragma once
// Dashboard page served by main.cpp. Pure ASCII on purpose (MSVC source encoding).
static const char DASHBOARD_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Voltify</title>
<style>
:root{--bg:#0b100d;--panel:#121915;--line:#243128;--ink:#e9f0ea;--dim:#80938a;--c:#5b6b61}
body[data-s="1"]{--c:#ffb454}
body[data-s="2"]{--c:#c6f26b}
body[data-s="3"]{--c:#ff7a59}
body[data-s="4"]{--c:#62e3c0}
*{box-sizing:border-box;margin:0}
body{background:var(--bg);color:var(--ink);font:15px/1.4 "Segoe UI",system-ui,sans-serif;padding:18px;max-width:880px;margin:0 auto}
header{display:flex;justify-content:space-between;align-items:center;margin-bottom:18px}
.logo{font:700 18px Consolas,monospace;letter-spacing:.32em}
.link{font:12px Consolas,monospace;color:var(--dim);display:flex;gap:8px;align-items:center;text-align:right}
.dot{width:9px;height:9px;border-radius:50%;background:#5b6b61;flex:none}
.link.ok .dot{background:#c6f26b;box-shadow:0 0 8px #c6f26b}
.link.lost .dot,.link.waiting .dot{background:#ff7a59}
.hero{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:22px}
.row{display:flex;align-items:center}
.bat{position:relative;flex:1;height:112px;border:3px solid var(--c);border-radius:14px;overflow:hidden}
.nub{width:12px;height:44px;background:var(--c);border-radius:0 6px 6px 0;margin-left:2px}
.fill{position:absolute;inset:0 auto 0 0;width:0;background:var(--c);opacity:.28;transition:width .5s}
body[data-s="2"] .fill{background:repeating-linear-gradient(110deg,var(--c) 0 16px,#9fd14f 16px 32px);background-size:46px 100%;animation:mv 1.1s linear infinite}
@keyframes mv{to{background-position:46px 0}}
.pct{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;font:700 54px Consolas,monospace}
.state{margin-top:18px;display:flex;justify-content:space-between;align-items:baseline;flex-wrap:wrap;gap:6px}
.st{font:700 26px Consolas,monospace;letter-spacing:.12em;color:var(--c)}
.eta{color:var(--dim);font:14px Consolas,monospace}
.warn{display:none;margin-top:14px;padding:10px 12px;border-radius:8px;background:#3a1812;border:1px solid #ff7a59;color:#ffb3a1;font:700 13px Consolas,monospace}
.tiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin:12px 0}
.tile{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:14px}
.tile b{display:block;font:12px Consolas,monospace;letter-spacing:.14em;color:var(--dim);font-weight:400}
.tile span{font:600 30px Consolas,monospace}
.tile i{font:13px Consolas,monospace;color:var(--dim);font-style:normal;margin-left:4px}
.tile small{display:block;margin-top:2px;color:var(--dim);font:12px Consolas,monospace}
.chart{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:12px}
canvas{width:100%;height:190px;display:block}
.leg{display:flex;gap:16px;font:12px Consolas,monospace;color:var(--dim);margin-top:6px}
.leg u{text-decoration:none;color:var(--c)}
.leg s{text-decoration:none;color:#8ab4ff}
body.stale .hero,body.stale .tiles{opacity:.45}
</style></head>
<body data-s="0">
<header><div class="logo">VOLTIFY</div><div class="link" id="link"><span id="lt">connecting</span><span class="dot"></span></div></header>
<div class="hero">
 <div class="row"><div class="bat"><div class="fill" id="fill"></div><div class="pct" id="pct">--</div></div><div class="nub"></div></div>
 <div class="state"><div class="st" id="st">NO CELL</div><div class="eta" id="eta"></div></div>
 <div class="warn" id="warn"></div>
</div>
<div class="tiles">
 <div class="tile"><b>CELL VOLTAGE</b><span id="v">--</span><i>V</i><small id="vraw"></small></div>
 <div class="tile"><b>CURRENT</b><span id="a">--</span><i>mA</i><small id="araw"></small></div>
 <div class="tile"><b>TIME</b><span id="t">--</span><small id="tl"></small></div>
</div>
<div class="chart"><canvas id="cv"></canvas>
 <div class="leg"><u>&#9632; voltage (filtered)</u><s>&#9632; current (filtered)</s></div></div>
<script>
const $=id=>document.getElementById(id);
const ST=["NO CELL","IDLE","CHARGING","DISCHARGING","FULL"];
const H=[],MAX=150;
function fm(m){if(m<=0)return"--";if(m<60)return m+" min";return Math.floor(m/60)+" h "+String(m%60).padStart(2,"0")+" min"}
function draw(){
 const c=$("cv"),r=devicePixelRatio||1,w=c.clientWidth,h=c.clientHeight;
 c.width=w*r;c.height=h*r;const g=c.getContext("2d");g.scale(r,r);g.clearRect(0,0,w,h);
 g.strokeStyle="#243128";g.lineWidth=1;
 for(let i=0;i<=4;i++){const y=4+(h-8)*i/4;g.beginPath();g.moveTo(0,y);g.lineTo(w,y);g.stroke()}
 if(H.length<2)return;
 let mx=500;H.forEach(p=>mx=Math.max(mx,Math.abs(p.a)));
 const line=(f,col)=>{g.strokeStyle=col;g.lineWidth=2;g.beginPath();
  H.forEach((p,i)=>{const x=w*i/(MAX-1),y=f(p);i?g.lineTo(x,y):g.moveTo(x,y)});g.stroke()};
 line(p=>4+(h-8)*(1-(p.v-2800)/1600),getComputedStyle(document.body).getPropertyValue("--c"));
 line(p=>4+(h-8)*(0.5-p.a/(2*mx)),"#8ab4ff");
}
function link(k,t){$("link").className="link "+k;$("lt").textContent=t;document.body.classList.toggle("stale",k!=="ok")}
function render(d){
 if(!d){link("lost","dashboard lost the PC program");return}
 link(d.status,d.status==="ok"?d.source:(d.note||d.status));
 const on=d.status==="ok"&&d.present===1;
 document.body.dataset.s=d.status==="ok"?d.state:0;
 $("st").textContent=d.status==="ok"?ST[d.state]:"NO DATA";
 $("pct").textContent=on?d.soc+"%":"--";
 $("fill").style.width=on?d.soc+"%":"0";
 $("v").textContent=on?(d.avg_mv/1000).toFixed(3):"--";
 $("vraw").textContent=on?"raw "+d.mv+" mV":"";
 $("a").textContent=on?(d.avg_ma>0?"+":"")+d.avg_ma:"--";
 $("araw").textContent=on?"raw "+d.ma+" mA":"";
 const w=$("warn");
 if(on&&d.cutoff){w.style.display="block";w.textContent=d.cutoff==1?"UNDERVOLTAGE: cell is below the safe minimum":"OVERVOLTAGE: cell is above the safe maximum"}else w.style.display="none";
 let eta="",tt="--",tl="";
 if(on&&d.state==2){eta="full in about "+fm(d.minutes);tt=fm(d.minutes);tl="until full"}
 else if(on&&d.state==3){eta="empty in about "+fm(d.minutes);tt=fm(d.minutes);tl="until empty"}
 else if(on&&d.state==4){eta="fully charged"}
 $("eta").textContent=eta;$("t").textContent=tt;$("tl").textContent=tl;
 if(on){H.push({v:d.avg_mv,a:d.avg_ma});if(H.length>MAX)H.shift()}else if(d.status==="ok"&&H.length)H.length=0;
 draw();
}
async function tick(){try{const r=await fetch("/data",{cache:"no-store"});render(await r.json())}catch(e){render(null)}}
setInterval(tick,400);tick();addEventListener("resize",draw);
</script></body></html>)HTML";
