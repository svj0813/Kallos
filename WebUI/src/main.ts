// @ts-nocheck
import {
  getComboBoxState,
  getHaloTelemetry,
  getSliderState,
  getToggleState,
  initPreset,
  openAudioSettings,
  savePreset,
  selectPreset,
  setEngineParam,
} from './juceBridge';

const jSliders = {
  drone:       getSliderState('DRONE_LEVEL',    undefined, 0.72),
  timbre:      getSliderState('FILTER_ENV_AMT', { start: -1, end: 1 }, 0.67),
  shimmer:     getSliderState('SHIMMER_AMT',    undefined, 0.58),
  space:       getSliderState('AMBIENCE_MIX',   undefined, 0.66),
  size:        getSliderState('AMBIENCE_DECAY', undefined, 0.70),
  chorus:      getSliderState('SYNTH_DETUNE',   undefined, 0.32),
  damp:        getSliderState('SPACE_DAMP',     undefined, 0.40),
  air:         getSliderState('AIR_NOISE',      undefined, 0.54),
  master:      getSliderState('MASTER_VOL',     { start: 0, end: 1.5 }, 0.78),
  morphX:      getSliderState('MORPH_X',        undefined, 0.62),
  morphY:      getSliderState('MORPH_Y',        undefined, 0.38),
  droneOctave: getSliderState('DRONE_OCTAVE',   { start: 0, end: 2, interval: 1, numSteps: 3 }, 0.5),
};

const jCombos = {
  arpMode:    getComboBoxState('ARP_MODE',    { choices: ['OFF', 'CHORD STRUM', 'UP', 'DOWN', 'UP/DOWN', 'CASCADE'] }, 0),
  arpRate:    getComboBoxState('ARP_RATE',    { choices: ['1/4', '1/8', '1/8D', '1/16'] }, 1),
  arpVoicing: getComboBoxState('ARP_VOICING', { choices: ['OCTAVES', 'OPEN 5THS', 'SUS2 / ADD9'] }, 0),
  droneKey:   getComboBoxState('DRONE_KEY',   { choices: ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'] }, 0),
};

const jToggles = {
  droneOn: getToggleState('DRONE_ON', true),
  swellOn: getToggleState('PRAYER_MACRO', false),
};

const engineKnobMap: Record<string, string> = {
  posA:  'OSC_A_POS',
  detA:  'SYNTH_DETUNE',
  lvlA:  'OSC_A_LEVEL',
  posB:  'OSC_B_POS',
  detB:  'SYNTH_DETUNE',
  lvlB:  'OSC_B_LEVEL',
  cut:   'FILTER_ENV_AMT',
  res:   'SYNTH_RES',
  drive: 'SYNTH_DRIVE',
  fenv:  'FILTER_ENV_AMT',
  uni:   'SYNTH_WIDTH',
  glide: 'SYNTH_GLIDE',
  atk:   'SYNTH_ATTACK',
  rel:   'SYNTH_RELEASE',
};

const faderParamIds = ['VOICE_SUB', 'VOICE_ROOT', 'VOICE_FIFTH', 'VOICE_OCT', 'VOICE_NINTH', 'VOICE_HIGH'];
const filterModeNorm: Record<string, number> = { LP24: 0, LP12: 0.33, BP: 0.67, HP: 1.0 };
const lfoShapeNorm: Record<string, number> = { SIN: 0, TRI: 0.5, SAW: 1.0, 'S&H': 1.0 };

const EM='#e07a35', ST='#9fb2bf', NS='http://www.w3.org/2000/svg';
const $=(s,r=document)=>r.querySelector(s), $$=(s,r=document)=>[...r.querySelectorAll(s)];
const dpr=1;
const FONT='"Barlow Condensed"';
function el(tag,a={},p){const e=document.createElementNS(NS,tag);for(const k in a)e.setAttribute(k,a[k]);p&&p.appendChild(e);return e}
function polar(cx,cy,r,deg){const a=(deg-90)*Math.PI/180;return[cx+r*Math.cos(a),cy+r*Math.sin(a)]}
function arc(cx,cy,r,a0,a1){const[x0,y0]=polar(cx,cy,r,a0),[x1,y1]=polar(cx,cy,r,a1);return`M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${a1-a0>180?1:0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`}
const clamp=(v,a=0,b=1)=>Math.min(b,Math.max(a,v));
function rng(seed){return()=>{seed|=0;seed=seed+0x6D2B79F5|0;let t=Math.imul(seed^seed>>>15,1|seed);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296}}

/* intensity ramps: dim ember -> hot filament, slate -> cold white */
const RE=[[0,[98,62,40]],[.45,[214,112,48]],[.8,[244,162,90]],[1,[255,228,192]]];
const RS=[[0,[58,68,76]],[.45,[122,146,162]],[.8,[178,198,211]],[1,[234,241,245]]];
function ramp(R,v){v=clamp(v);for(let i=1;i<R.length;i++)if(v<=R[i][0]){const[a,ca]=R[i-1],[b,cb]=R[i],u=(v-a)/(b-a);return`rgb(${ca.map((c,k)=>Math.round(c+(cb[k]-c)*u))})`}return`rgb(${R[R.length-1][1]})`}

const fit=$('#fit'), plugin=$('#plugin');
function rescale(){const s=Math.min(1,fit.clientWidth/960);plugin.style.transform=`scale(${s})`;fit.style.height=620*s+'px'}
new ResizeObserver(rescale).observe(fit);rescale();

const S={drone:true,swell:false,swellEnv:0,puck:{x:.62,y:.38},key:0,oct:1,mode:'ARP',rate:1,voicing:'OCT',fmode:'LP24'};
const reg={}, KNOBS=[];
const pct=v=>Math.round(v*100)+'';
const T0=performance.now();

/* ---------- knob ---------- */
function Knob(host,o){
  const size=o.size||56,def=o.v??.5,R=o.c?RS:RE,delay=o.delay??(400+KNOBS.length*45);let v=def,dv=0;
  const w=document.createElement('div');w.className='knob'+(o.inline?' inl':'');w.style.setProperty('--s',size+'px');
  if(o.pos){w.classList.add('abs');w.style.left=o.pos[0]+'px';w.style.top=o.pos[1]+'px'}
  const kw=document.createElement('div');kw.className='kw';
  const svg=el('svg',{viewBox:'0 0 100 100',class:'kr'});
  const ticks=[];for(let i=0;i<=10;i++){const a=-135+i*27,[x0,y0]=polar(50,50,46,a),[x1,y1]=polar(50,50,i%5?49:50.5,a);ticks.push(el('line',{x1:x0,y1:y0,x2:x1,y2:y1,'stroke-width':i%5?1.1:1.7,'stroke-linecap':'round'},svg))}
  el('path',{d:arc(50,50,41.5,-135,135),fill:'none',stroke:'#090909','stroke-width':4.2,'stroke-linecap':'round'},svg);
  el('path',{d:arc(50,50,43.6,-135,135),fill:'none',stroke:'rgba(255,255,255,.05)','stroke-width':.6},svg);
  const va=el('path',{fill:'none','stroke-width':2.8,'stroke-linecap':'round'},svg);
  kw.append(svg);kw.insertAdjacentHTML('beforeend','<div class="kshd"></div><div class="kskirt"><i class="knurl"></i></div><div class="kcap"></div><div class="kptr"><b></b></div>');
  const knurl=$('.knurl',kw),ptr=$('.kptr',kw);
  const lab=document.createElement('div');lab.className='klabel';lab.textContent=o.label;
  const val=document.createElement('div');val.className='kval';
  if(o.inline){const t=document.createElement('div');t.className='txt';t.append(lab,val);w.append(kw,t)}else w.append(kw,lab,val);
  host.appendChild(w);
  w.tabIndex=0;w.setAttribute('role','slider');w.setAttribute('aria-label',o.label);w.setAttribute('aria-valuemin',0);w.setAttribute('aria-valuemax',100);
  function render(){const a=-135+270*dv,c=ramp(R,dv);w.style.setProperty('--kc',c);w.style.setProperty('--g',dv.toFixed(3));
    va.setAttribute('d',dv>.004?arc(50,50,41.5,-135,a):'');va.setAttribute('stroke',c);
    ticks.forEach((t,i)=>{const on=i/10<=dv+.001;t.setAttribute('stroke',on?c:'rgba(255,255,255,.13)');t.setAttribute('stroke-opacity',on?(.45+.55*i/10).toFixed(2):1)});
    knurl.style.transform=ptr.style.transform=`rotate(${a.toFixed(2)}deg)`}
  function show(){val.textContent=(o.fmt||pct)(v);w.setAttribute('aria-valuenow',Math.round(v*100));w.setAttribute('aria-valuetext',val.textContent)}
  function set(n,silent,instant){v=clamp(n);if(instant){dv=v;render()}show();if(!silent&&o.on)o.on(v)}
  let sy,sv;
  w.addEventListener('pointerdown',e=>{if(e.button)return;w.setPointerCapture(e.pointerId);sy=e.clientY;sv=v;w.classList.add('drag')});
  w.addEventListener('pointermove',e=>{if(w.hasPointerCapture(e.pointerId))set(sv+(sy-e.clientY)/(e.shiftKey?700:170),false,true)});
  w.addEventListener('pointerup',e=>{w.releasePointerCapture(e.pointerId);w.classList.remove('drag')});
  w.addEventListener('wheel',e=>{e.preventDefault();set(v-Math.sign(e.deltaY)*.02,false,true)},{passive:false});
  w.addEventListener('dblclick',()=>set(def));
  w.addEventListener('keydown',e=>{const d={ArrowUp:.02,ArrowRight:.02,ArrowDown:-.02,ArrowLeft:-.02}[e.key];if(d){e.preventDefault();set(v+d*(e.shiftKey?.25:1),false,true)}});
  render();show();
  const api={set,get:()=>v,def,tick(now){if(now-T0<delay)return;const d=v-dv;if(Math.abs(d)>.0006){dv+=d*.14;render()}else if(dv!==v){dv=v;render()}}};
  KNOBS.push(api);if(o.id)reg[o.id]=api;return api;
}

/* ---------- top bar ---------- */
Knob($('#masterHost'),{id:'master',label:'OUTPUT',size:42,v:.78,inline:true,delay:300,fmt:v=>(v<.01?'-inf':(20*Math.log10(v*1.12)).toFixed(1))+' dB'});
$$('[role=tab]').forEach(b=>b.addEventListener('click',()=>{
  $$('[role=tab]').forEach(x=>x.setAttribute('aria-selected',x===b));
  $('#stage').classList.toggle('active',b.dataset.view==='stage');
  $('#engine-view').classList.toggle('active',b.dataset.view==='engine');
  if(b.dataset.view==='engine')drawEngineStatic();
}));

/* ---------- stage knobs ---------- */
const sk=$('#stageKnobs');
const sec=v=>(0.4+v*11.6).toFixed(1)+' s';
[
 {id:'drone',label:'DRONE',size:92,v:.72,pos:[40,22]},
 {id:'timbre',label:'TIMBRE',size:62,v:.46,pos:[118,156]},
 {id:'shimmer',label:'SHIMMER',size:62,v:.58,pos:[34,250],c:true},
 {id:'space',label:'SPACE',size:76,v:.66,pos:[100,340],c:true},
 {id:'size',label:'SIZE',size:76,v:.70,pos:[606,22],c:true,fmt:sec},
 {id:'chorus',label:'CHORUS',size:62,v:.32,pos:[688,146]},
 {id:'damp',label:'DAMP',size:62,v:.40,pos:[612,246],fmt:v=>(1+v*17).toFixed(1)+'k'},
 {id:'air',label:'AIR',size:92,v:.54,pos:[668,322],c:true}
].forEach(o=>Knob(sk,o));
$$('#stageKnobs .knob').forEach((k,i)=>{k.classList.add('rise');k.style.setProperty('--i',3+i*.6)});

/* ---------- observatory ring ---------- */
(()=>{const r=$('#ring');for(let i=0;i<120;i++){const a=i*3,long=i%10===0,[x0,y0]=polar(198,198,long?188.5:191,a),[x1,y1]=polar(198,198,194.5,a);
   el('line',{x1:x0,y1:y0+.6,x2:x1,y2:y1+.6,stroke:'rgba(255,255,255,.08)','stroke-width':long?1.2:.7},r);
   el('line',{x1:x0,y1:y0,x2:x1,y2:y1,stroke:long?'rgba(10,10,10,.95)':'rgba(10,10,10,.7)','stroke-width':long?1.2:.7},r)}
 [['BRIGHT',0],['WIDE',90],['WARM',180],['INTIMATE',270]].forEach(([t,a])=>{const[x,y]=polar(198,198,180,a);const tx=el('text',{x,y:y+3.5,'text-anchor':'middle','font-family':FONT,'font-weight':600,'font-size':7.2,fill:'rgba(217,214,207,.62)','letter-spacing':1},r);tx.textContent=t});
 S.arcEl=el('path',{fill:'none',stroke:EM,'stroke-width':2,'stroke-linecap':'round',style:'filter:drop-shadow(0 0 3px rgba(224,122,53,.8))'},r);
})();

/* ---------- lens ---------- */
const lens=$('#lens'),L=360;lens.width=L*dpr;lens.height=L*dpr;const lx=lens.getContext('2d');
const N=72,off=document.createElement('canvas');let lastFieldKey='';off.width=off.height=N;const ox=off.getContext('2d'),img=ox.createImageData(N,N),vig=new Float32Array(N*N);
for(let y=0;y<N;y++)for(let x=0;x<N;x++){const r=Math.hypot((x+.5)/N-.5,(y+.5)/N-.5)*2;vig[y*N+x]=r<1?Math.pow(1-r*r,.75):0}
function setPuck(x,y){let dx=x-.5,dy=y-.5,r=Math.hypot(dx,dy);if(r>.45){dx*=.45/r;dy*=.45/r}S.puck.x=.5+dx;S.puck.y=.5+dy;updateTele()}
function updateTele(){const t=$('#tele'),px=18+S.puck.x*L,py=18+S.puck.y*L;t.innerHTML=`X <b>${S.puck.x.toFixed(2)}</b>&nbsp; Y <b>${(1-S.puck.y).toFixed(2)}</b>`;t.style.left=(px+(S.puck.x>.6?-98:18))+'px';t.style.top=(py-32)+'px';$('#cx').textContent=S.puck.x.toFixed(3);$('#cy').textContent=(1-S.puck.y).toFixed(3);
 const a=Math.atan2(S.puck.y-.5,S.puck.x-.5)*180/Math.PI+90;S.arcEl.setAttribute('d',arc(198,198,186,a-12,a+12))}
lens.addEventListener('pointerdown',e=>{lens.setPointerCapture(e.pointerId);move(e)});
lens.addEventListener('pointermove',e=>{if(lens.hasPointerCapture(e.pointerId))move(e)});
function move(e){const r=lens.getBoundingClientRect();setPuck((e.clientX-r.left)/r.width,(e.clientY-r.top)/r.height)}
const HR=[.5,1,1.5,2,2.25,3];
function drawLens(t){
  const c=lx;c.setTransform(dpr,0,0,dpr,0,0);c.clearRect(0,0,L,L);c.save();c.beginPath();c.arc(L/2,L/2,L/2,0,7);c.clip();
  const g=c.createRadialGradient(L*.45,L*.38,10,L/2,L/2,L/2);g.addColorStop(0,'#141312');g.addColorStop(1,'#050505');c.fillStyle=g;c.fillRect(0,0,L,L);
  const fKey=`${S.puck.x.toFixed(3)}:${S.puck.y.toFixed(3)}:${reg.timbre.get().toFixed(2)}:${reg.shimmer.get().toFixed(2)}:${S.drone}:${S.swell}`;if(fKey!==lastFieldKey){lastFieldKey=fKey;
  const sx=S.puck.x*N,sy=S.puck.y*N,mx=N-sx,my=N-sy,k=.3+reg.timbre.get()*.55,sh=reg.shimmer.get(),en=(S.drone?.75+reg.drone.get()*.35:.36)*(S.swell?.55+S.swellEnv*.6:1),d=img.data;
  for(let y=0;y<N;y++)for(let x=0;x<N;x++){const i=y*N+x,vg=vig[i],j=i*4;if(!vg){d[j+3]=0;continue}
    const d1=Math.hypot(x-sx,y-sy),d2=Math.hypot(x-mx,y-my);let s=Math.sin(d1*k-t*2)+Math.sin(d2*k*1.13-t*1.55);s=s*s*.25;
    s+=sh*.32*Math.max(0,Math.sin(x*.7+t*2.4)*Math.sin(y*.7-t*1.8))*s;
    const w=clamp(d1/(d1+d2+1e-4)*1.25-.12),hot=Math.min(1,s*.7);
    d[j]=(224+31*hot)*(1-w)+159*w;d[j+1]=(122+90*hot)*(1-w)+(178+20*hot)*w;d[j+2]=(53+120*hot)*(1-w)+(191+20*hot)*w;d[j+3]=Math.min(255,s*vg*en*165)}
  ox.putImageData(img,0,0);}c.imageSmoothingEnabled=true;c.drawImage(off,0,0,L,L);
  c.strokeStyle='rgba(255,255,255,.035)';c.lineWidth=1;for(let r=30;r<L/2;r+=30){c.beginPath();c.arc(L/2,L/2,r,0,7);c.stroke()}
  c.beginPath();c.moveTo(L/2,0);c.lineTo(L/2,L);c.moveTo(0,L/2);c.lineTo(L,L/2);c.stroke();
  const px=S.puck.x*L,py=S.puck.y*L;
  c.strokeStyle='rgba(224,122,53,.16)';c.beginPath();c.moveTo(px,0);c.lineTo(px,L);c.moveTo(0,py);c.lineTo(L,py);c.stroke();
  const amp=14+52*(1-S.puck.y),fr=reg.faders||[];
  for(const pass of [0,1]){c.beginPath();for(let x=20;x<=L-20;x+=2){const u=(x-20)/(L-40);let y=0;HR.forEach((h,n)=>{y+=(fr[n]??.5)*Math.sin(u*Math.PI*2*h*(1.5+S.puck.x*2)+t*(1+n*.35))/(n*.6+1)});y=L/2+y*amp*.55*Math.sin(u*Math.PI);x===20?c.moveTo(x,y):c.lineTo(x,y)}
    c.strokeStyle=pass?'rgba(246,236,220,.8)':'rgba(224,122,53,.22)';c.lineWidth=pass?1.1:6;c.stroke()}
  for(let i=0;i<3;i++){const ph=(t*.4+i/3)%1;c.beginPath();c.arc(px,py,9+ph*70,0,7);c.strokeStyle=`rgba(224,122,53,${((1-ph)*.38).toFixed(3)})`;c.lineWidth=1;c.stroke()}
  c.beginPath();c.arc(px,py,10,0,7);c.strokeStyle='rgba(240,170,110,.95)';c.lineWidth=1.5;c.stroke();
  const pg=c.createRadialGradient(px-1.5,py-1.5,0,px,py,5.5);pg.addColorStop(0,'#fff6ea');pg.addColorStop(1,'#e8955a');c.beginPath();c.arc(px,py,5,0,7);c.fillStyle=pg;c.fill();
  c.restore();
}

/* ---------- library ---------- */
const PATCHES=[['CRYSTAL KALLOS','PAD'],['GLASS CATHEDRAL','CHOIR'],['NORTHERN DRIFT','DRONE'],['SALT MERIDIAN','TEXTURE'],['LUMEN FIELD','SWELL'],['HOLLOW ORBIT','ATMOS'],['TIDAL ARCHIVE','PULSE'],['ASH & VELLUM','KEYS']];
function art(i){const r=rng(i*977+13),s=el('svg',{width:40,height:40,viewBox:'0 0 42 42'}),type=i%4,c1=r()>.5?EM:ST,c2=c1===EM?ST:EM,dim='rgba(217,214,207,.28)';
  if(type===0)for(let k=0;k<6;k++)el('circle',{cx:21+(r()-.5)*6,cy:21+(r()-.5)*6,r:4+k*3,fill:'none',stroke:k%2?dim:c1,'stroke-opacity':.95-k*.12,'stroke-width':.8},s);
  else if(type===1)for(let k=0;k<7;k++){let d='';for(let x=4;x<=38;x+=2){const y=8+k*4.4+Math.sin(x*.25+k*.8+r())*2.2*(1+k*.1);d+=(x===4?'M':'L')+x+' '+y.toFixed(1)}el('path',{d,fill:'none',stroke:k===3?c1:dim,'stroke-width':k===3?1.2:.6},s)}
  else if(type===2){for(let k=0;k<24;k++){const a=k*15,len=6+r()*12,[x0,y0]=polar(21,21,4,a),[x1,y1]=polar(21,21,4+len,a);el('line',{x1:x0,y1:y0,x2:x1,y2:y1,stroke:k%6?dim:c1,'stroke-width':.8},s)}el('circle',{cx:21,cy:21,r:2,fill:c2},s)}
  else for(let y=0;y<7;y++)for(let x=0;x<7;x++){const v=r();el('circle',{cx:6+x*5,cy:6+y*5,r:.6+v*1.4,fill:v>.84?c1:dim},s)}
  return s}
const list=$('#libList');
PATCHES.forEach(([n,g],i)=>{const b=document.createElement('button');b.className='card';b.append(art(i));const t=document.createElement('div');t.innerHTML=`<div class="t">${n}</div><div class="g">${String(i+1).padStart(2,'0')} · ${g}</div>`;b.append(t);b.addEventListener('click',()=>applyPatch(i));list.append(b)});
let patchIdx=0;
function setName(name,meta){const p=$('#pname');p.classList.add('swap');setTimeout(()=>{p.textContent=name;$('#pmeta').textContent=meta;p.classList.remove('swap')},160)}
function applyPatch(i,silent){patchIdx=(i+PATCHES.length)%PATCHES.length;const r=rng(patchIdx*31+7);
  $$('.card').forEach((c,k)=>c.classList.toggle('on',k===patchIdx));
  const meta=`${String(patchIdx+1).padStart(2,'0')} · ${PATCHES[patchIdx][1]} · FACTORY`;
  if(silent){$('#pname').textContent=PATCHES[patchIdx][0];$('#pmeta').textContent=meta;return}
  setName(PATCHES[patchIdx][0],meta);
  ['drone','timbre','shimmer','space','size','chorus','damp','air','posA','posB','cut','res'].forEach(k=>reg[k]&&reg[k].set(.18+r()*.72));
  setPuck(.25+r()*.5,.25+r()*.5);faderApis.forEach(f=>f.set(.2+r()*.75));drawEngineStatic();}
$('#prev').onclick=()=>applyPatch(patchIdx-1);$('#next').onclick=()=>applyPatch(patchIdx+1);
$('#init').onclick=()=>{Object.values(reg).forEach(k=>k.set&&k.set(k.def));faderApis.forEach(f=>f.set(f.def));setPuck(.5,.5);$$('.card').forEach(c=>c.classList.remove('on'));setName('INIT PATCH','-- · USER');drawEngineStatic()};
$('#save').onclick=e=>{const b=e.currentTarget;b.textContent='SAVED';b.style.color='var(--ember)';setTimeout(()=>{b.textContent='SAVE';b.style.color=''},1200)};

/* ---------- engine: oscillators ---------- */
const kr=(h,arr)=>arr.forEach(o=>Knob($(h),{size:42,delay:0,...o}));
kr('#oscAK',[{id:'posA',label:'POS',v:.42,on:()=>drawWT('A')},{id:'detA',label:'DETUNE',v:.5,fmt:v=>((v-.5)*100).toFixed(0)+' ct'},{id:'lvlA',label:'LEVEL',v:.8}]);
kr('#oscBK',[{id:'posB',label:'POS',v:.64,c:true,on:()=>drawWT('B')},{id:'detB',label:'DETUNE',v:.56,c:true,fmt:v=>((v-.5)*100).toFixed(0)+' ct'},{id:'lvlB',label:'LEVEL',v:.62,c:true}]);
function wave(type,m,u){const p=u*Math.PI*2;if(type==='A'){let s=0,n=1+Math.floor(m*9);for(let h=1;h<=n;h++)s+=Math.sin(p*h)/h*(h===n?(m*9%1||1):1);return s*.62}
  const pw=.5-m*.38,sq=Math.tanh(Math.sin(p)*(1+m*14)+(pw-.5)*4);return(sq*(.55+m*.3)+Math.sin(p*3)*.25*(1-m))*.8}
function drawWT(id){const svg=$('#wt'+id);svg.innerHTML='';const F=15,m=reg['pos'+id].get(),act=Math.round(m*(F-1)),col=id==='A'?EM:ST;
  const defs=el('defs',{},svg),lg=el('linearGradient',{id:'wf'+id,x1:0,y1:0,x2:0,y2:1},defs);el('stop',{offset:0,'stop-color':col,'stop-opacity':.32},lg);el('stop',{offset:1,'stop-color':col,'stop-opacity':0},lg);
  for(let f=F-1;f>=0;f--){const ox=f*6.2+18,oy=88-f*4.6,W=180,H=26;let d='';for(let i=0;i<=72;i++){const u=i/72;d+=(i?'L':'M')+(ox+u*W).toFixed(1)+' '+(oy-wave(id,f/(F-1),u)*H).toFixed(1)}
    const on=f===act;if(on)el('path',{d:d+`L${ox+W} ${oy}L${ox} ${oy}Z`,fill:`url(#wf${id})`},svg);
    el('path',{d,fill:'none',stroke:on?col:`rgba(217,214,207,${(.06+.12*(1-f/F)).toFixed(3)})`,'stroke-width':on?1.6:.7,style:on?`filter:drop-shadow(0 0 2px ${col})`:''},svg)}
  const t=el('text',{x:8,y:15,'font-family':FONT,'font-weight':600,'font-size':9,fill:'rgba(217,214,207,.45)','letter-spacing':1.2},svg);t.textContent=`FRAME ${String(act+1).padStart(2,'0')} / ${F}`;
  const t2=el('text',{x:272,y:15,'text-anchor':'end','font-family':FONT,'font-weight':600,'font-size':9,fill:col,'letter-spacing':1.2},svg);t2.textContent=id==='A'?'GLASS':'BREATH'}

/* ---------- engine: filter ---------- */
const fmtHz=v=>{const f=20*Math.pow(1000,v);return f>=1000?(f/1000).toFixed(f>=10000?0:1)+'k':Math.round(f)+''};
kr('#filtK',[{id:'cut',label:'CUTOFF',v:.62,fmt:v=>fmtHz(v)+' Hz',on:drawFilter},{id:'res',label:'RES',v:.38,on:drawFilter},{id:'drive',label:'DRIVE',v:.22,on:drawFilter},{id:'fenv',label:'ENV',v:.5,fmt:v=>((v-.5)*200).toFixed(0)+'%'}]);
$$('#fmode button').forEach(b=>b.onclick=()=>{$$('#fmode button').forEach(x=>x.classList.toggle('on',x===b));S.fmode=b.dataset.m;drawFilter()});
function resp(f,fc,Q,m){const w=f/fc,den=Math.sqrt((1-w*w)**2+(w/Q)**2);if(m==='LP24'){const q=Math.sqrt(Q),dd=Math.sqrt((1-w*w)**2+(w/q)**2);return 1/(dd*dd)}if(m==='LP12')return 1/den;if(m==='HP')return w*w/den;return(w/Q)/den*Q*.5}
function drawFilter(){const svg=$('#filt');if(!svg||!reg.cut)return;svg.innerHTML='';const W=340,H=120,cut=reg.cut.get(),Q=.6+reg.res.get()*9,fc=20*Math.pow(1000,cut),dr=reg.drive?reg.drive.get():0;
  const defs=el('defs',{},svg),lg=el('linearGradient',{id:'ff',x1:0,y1:0,x2:0,y2:1},defs);el('stop',{offset:0,'stop-color':EM,'stop-opacity':.3},lg);el('stop',{offset:1,'stop-color':EM,'stop-opacity':0},lg);
  const yOf=db=>clamp(14+(18-db)*(H-22)/66,2,H-2);
  [100,1000,10000].forEach(f=>{const x=Math.log10(f/20)/3*W;el('line',{x1:x,x2:x,y1:0,y2:H,stroke:'rgba(255,255,255,.05)'},svg);const t=el('text',{x:x+3,y:H-5,'font-family':FONT,'font-weight':500,'font-size':9,fill:'rgba(217,214,207,.35)'},svg);t.textContent=f>=1000?f/1000+'k':f});
  [0,-24].forEach(db=>{el('line',{x1:0,x2:W,y1:yOf(db),y2:yOf(db),stroke:'rgba(255,255,255,.05)','stroke-dasharray':'2 3'},svg)});
  let d='';for(let i=0;i<=170;i++){const x=i/170*W,f=20*Math.pow(1000,i/170),db=20*Math.log10(resp(f,fc,Q,S.fmode)+1e-6)+dr*6,y=yOf(db);d+=(i?'L':'M')+x.toFixed(1)+' '+y.toFixed(1)}
  el('path',{d:d+`L${W} ${H}L0 ${H}Z`,fill:'url(#ff)'},svg);el('path',{d,fill:'none',stroke:EM,'stroke-width':1.6,style:'filter:drop-shadow(0 0 2px rgba(224,122,53,.8))'},svg);
  const hx=cut*W;el('line',{x1:hx,x2:hx,y1:0,y2:H,stroke:'rgba(224,122,53,.2)','stroke-dasharray':'2 3'},svg);
  el('circle',{cx:hx,cy:yOf(20*Math.log10(resp(fc,fc,Q,S.fmode))+dr*6),r:5,fill:'#121212',stroke:'#f0a870','stroke-width':1.6},svg);
  const t=el('text',{x:W-7,y:15,'text-anchor':'end','font-family':FONT,'font-weight':600,'font-size':9.5,fill:'rgba(217,214,207,.7)','letter-spacing':1},svg);t.textContent=`${S.fmode}  ${fmtHz(cut)} Hz  Q ${Q.toFixed(1)}`}
(()=>{const svg=$('#filt');const mv=e=>{const r=svg.getBoundingClientRect();reg.cut.set(clamp((e.clientX-r.left)/r.width),true,true);reg.res.set(clamp(1-(e.clientY-r.top)/r.height),true,true);drawFilter()};
  svg.addEventListener('pointerdown',e=>{svg.setPointerCapture(e.pointerId);mv(e)});svg.addEventListener('pointermove',e=>{if(svg.hasPointerCapture(e.pointerId))mv(e)})})();

/* ---------- engine: LFOs ---------- */
const RATES=[.1,.25,.5,1,2,4];
const SH=Array.from({length:16},(_,i)=>rng(i+99)()*2-1);
const lfos=[{el:$('#lfo1'),shape:'SIN',ri:1,col:EM,rgb:'224,122,53'},{el:$('#lfo2'),shape:'TRI',ri:0,col:ST,rgb:'159,178,191'}];
lfos.forEach(l=>{const sh=$('.shapes',l.el);['SIN','TRI','SAW','S&H'].forEach(n=>{const b=document.createElement('button');b.className='mini'+(n===l.shape?' on':'');b.textContent=n;b.onclick=()=>{l.shape=n;$$('.mini',sh).forEach(x=>x.classList.toggle('on',x===b))};sh.append(b)});
  const rb=$('.rate',l.el);rb.textContent=RATES[l.ri].toFixed(2)+' Hz';rb.onclick=()=>{l.ri=(l.ri+1)%RATES.length;rb.textContent=RATES[l.ri].toFixed(2)+' Hz'};rb.setAttribute('aria-label','Cycle LFO rate');l.cv=$('canvas',l.el)});
function lfoVal(s,p){const u=p%1;if(s==='SIN')return Math.sin(u*Math.PI*2);if(s==='TRI')return 1-4*Math.abs(u-.5);if(s==='SAW')return 1-2*u;return SH[Math.floor(p*8)%16]}
function drawLFO(l,t){const c=l.cv,w=c.clientWidth,h=c.clientHeight;if(!w)return;if(c.width!==w*dpr){c.width=w*dpr;c.height=h*dpr}const x=c.getContext('2d');x.setTransform(dpr,0,0,dpr,0,0);x.clearRect(0,0,w,h);
  x.strokeStyle='rgba(255,255,255,.05)';x.beginPath();x.moveTo(0,h/2);x.lineTo(w,h/2);for(let i=1;i<4;i++){x.moveTo(w*i/4,0);x.lineTo(w*i/4,h)}x.stroke();
  const A=h*.36;x.beginPath();for(let i=0;i<=w;i++){const p=i/w*2,y=h/2-lfoVal(l.shape,p)*A;i?x.lineTo(i,y):x.moveTo(i,y)}x.strokeStyle=l.col;x.lineWidth=1.4;x.shadowColor=`rgba(${l.rgb},.7)`;x.shadowBlur=5;x.stroke();x.shadowBlur=0;
  x.lineTo(w,h);x.lineTo(0,h);x.closePath();const g=x.createLinearGradient(0,0,0,h);g.addColorStop(0,`rgba(${l.rgb},.2)`);g.addColorStop(1,`rgba(${l.rgb},0)`);x.fillStyle=g;x.fill();
  const p=(t*RATES[l.ri])%2,px=p/2*w,v=lfoVal(l.shape,p),py=h/2-v*A;x.strokeStyle=`rgba(${l.rgb},.3)`;x.beginPath();x.moveTo(px,0);x.lineTo(px,h);x.stroke();
  x.beginPath();x.arc(px,py,3.5,0,7);x.fillStyle='#f6efe4';x.shadowColor=l.col;x.shadowBlur=10;x.fill();x.shadowBlur=0;
  x.font=`600 10px ${FONT}`;x.fillStyle='rgba(217,214,207,.5)';x.fillText((v>=0?'+':'')+v.toFixed(2),7,14)}

/* ---------- engine: faders ---------- */
const faderApis=[];reg.faders=[];
['SUB','ROOT','5TH','OCT','9TH','HI 5'].forEach((n,i)=>{const def=[.55,.9,.62,.74,.38,.28][i];let v=def;
  const f=document.createElement('div');f.className='fader';f.innerHTML=`<div class="fval"></div><div class="slot" tabindex="0" role="slider" aria-label="${n}" aria-valuemin="0" aria-valuemax="100"><div class="groove"><div class="fill"></div></div><div class="thumb"></div></div><div class="flabel">${n}</div>`;$('#faders').append(f);
  const slot=$('.slot',f),fill=$('.fill',f),th=$('.thumb',f),val=$('.fval',f);
  const set=n2=>{v=clamp(n2);reg.faders[i]=v;f.style.setProperty('--fc',ramp(RE,v));fill.style.height=v*100+'%';th.style.bottom=v*100+'%';val.textContent=(v<.01?'-inf':(20*Math.log10(v)).toFixed(1));slot.setAttribute('aria-valuenow',Math.round(v*100))};
  const mv=e=>{const r=slot.getBoundingClientRect();set(1-(e.clientY-r.top)/r.height)};
  slot.addEventListener('pointerdown',e=>{slot.setPointerCapture(e.pointerId);mv(e)});slot.addEventListener('pointermove',e=>{if(slot.hasPointerCapture(e.pointerId))mv(e)});
  slot.addEventListener('keydown',e=>{const d={ArrowUp:.02,ArrowDown:-.02}[e.key];if(d){e.preventDefault();set(v+d)}});slot.addEventListener('dblclick',()=>set(def));
  set(def);faderApis.push({set,def})});

/* ---------- engine: voice ---------- */
const ms=v=>{const m=2+Math.pow(v,2.2)*7998;return m>=1000?(m/1000).toFixed(2)+' s':Math.round(m)+' ms'};
kr('#voiceK',[{id:'uni',label:'UNISON',v:.43,c:true,fmt:v=>1+Math.round(v*7)+' v'},{id:'glide',label:'GLIDE',v:.2,c:true,fmt:ms},{id:'atk',label:'ATTACK',v:.58,fmt:ms,on:drawEnv},{id:'rel',label:'RELEASE',v:.72,fmt:ms,on:drawEnv}].map(o=>({...o,size:44})));
function drawEnv(){const svg=$('#env');if(!reg.rel)return;svg.innerHTML='';const W=340,H=70,a=reg.atk.get(),r=reg.rel.get(),ax=8+a*110,sx=ax+70,rx=sx+20+r*130;
  const defs=el('defs',{},svg),lg=el('linearGradient',{id:'ef',x1:0,y1:0,x2:0,y2:1},defs);el('stop',{offset:0,'stop-color':ST,'stop-opacity':.28},lg);el('stop',{offset:1,'stop-color':ST,'stop-opacity':0},lg);
  for(let i=1;i<6;i++)el('line',{x1:i*W/6,x2:i*W/6,y1:0,y2:H,stroke:'rgba(255,255,255,.045)'},svg);
  const d=`M8 ${H-8}C${8+(ax-8)*.6} ${H-10} ${ax-6} 12 ${ax} 12L${sx} 12C${sx+(rx-sx)*.25} ${H-10} ${rx-10} ${H-8} ${rx} ${H-8}`;
  el('path',{d:d+`L8 ${H-8}Z`,fill:'url(#ef)'},svg);el('path',{d,fill:'none',stroke:ST,'stroke-width':1.6,style:'filter:drop-shadow(0 0 2px rgba(159,178,191,.7))'},svg);
  [[ax,12],[sx,12],[rx,H-8]].forEach(([x,y])=>el('circle',{cx:x,cy:y,r:3,fill:'#121212',stroke:'#dfe8ee','stroke-width':1.2},svg));
  const t=el('text',{x:W-7,y:14,'text-anchor':'end','font-family':FONT,'font-weight':600,'font-size':9.5,fill:'rgba(217,214,207,.45)','letter-spacing':1.2},svg);t.textContent='AMP  A / R'}
function drawEngineStatic(){drawWT('A');drawWT('B');drawFilter();drawEnv()}

/* ---------- dock ---------- */
const KEYS=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
KEYS.forEach((k,i)=>{const b=document.createElement('button');b.textContent=k.replace('#','\u266F');b.className=(k.length>1?'sh':'')+(i===0?' on':'');b.setAttribute('aria-label','Key '+k);b.onclick=()=>{S.key=i;$$('#keys button').forEach((x,j)=>x.classList.toggle('on',j===i));status()};$('#keys').append(b)});
function segGroup(id,cb){$$('#'+id+' button').forEach((b,i)=>b.addEventListener('click',()=>{$$('#'+id+' button').forEach(x=>x.classList.toggle('on',x===b));cb(b.textContent,i);status()}))}
segGroup('oct',(t,i)=>S.oct=i);segGroup('mode',t=>S.mode=t);segGroup('voicing',t=>S.voicing=t);
const RATE_L=['1/4','1/8','1/16','1/8T','1/16T'];
$('#rdn').onclick=()=>{S.rate=Math.max(0,S.rate-1);$('#rate').textContent=RATE_L[S.rate];status()};
$('#rup').onclick=()=>{S.rate=Math.min(RATE_L.length-1,S.rate+1);$('#rate').textContent=RATE_L[S.rate];status()};
$('#swDrone').onclick=e=>{S.drone=!S.drone;e.currentTarget.setAttribute('aria-pressed',S.drone);status()};
$('#swSwell').onclick=e=>{S.swell=!S.swell;e.currentTarget.setAttribute('aria-pressed',S.swell);status()};
function status(){$('#status').innerHTML=`KEY <b>${KEYS[S.key]}</b> &nbsp;·&nbsp; OCT <b>${['I','II','III'][S.oct]}</b> &nbsp;·&nbsp; ${S.mode} <b>${RATE_L[S.rate]}</b> &nbsp;·&nbsp; <b>${S.voicing}</b>${S.drone?' &nbsp;·&nbsp; <i>DRONE</i>':''}${S.swell?' &nbsp;·&nbsp; <i style="color:var(--steel)">SWELL</i>':''}`}

/* ---------- meter ---------- */
const MW=100,MH=18,mc=$('#meter');mc.width=MW*dpr;mc.height=MH*dpr;const mx=mc.getContext('2d');const lv=[0,0],pk=[0,0],pkT=[0,0];
function drawMeter(t){mx.setTransform(dpr,0,0,dpr,0,0);mx.clearRect(0,0,MW,MH);
  const boot=t<1.6?Math.sin(Math.min(1,t/1.6)*Math.PI):0;
  const base=Math.max(boot,reg.master.get()*(S.drone?.66+reg.drone.get()*.3:.22)*(S.swell?.5+S.swellEnv*.6:1)*(t<1.6?t/1.6:1));
  for(let ch=0;ch<2;ch++){const tgt=clamp(base*(.84+.1*Math.sin(t*3.1+ch*1.7)+Math.random()*.08));lv[ch]+=(tgt-lv[ch])*(tgt>lv[ch]?.45:.07);
    if(lv[ch]>pk[ch]){pk[ch]=lv[ch];pkT[ch]=t}else if(t-pkT[ch]>1.2)pk[ch]=Math.max(lv[ch],pk[ch]-.01);
    const n=26,seg=MW/n;for(let i=0;i<n;i++){const u=i/n,on=u<lv[ch]||Math.floor(pk[ch]*n)===i;
      mx.fillStyle=u>.85?(on?'#ffe0bc':'rgba(255,224,188,.08)'):u>.62?(on?EM:'rgba(224,122,53,.08)'):(on?ST:'rgba(159,178,191,.08)');mx.fillRect(i*seg,ch*10+1,seg-1.4,6)}}}

/* ---------- loop ---------- */
const swLens=$('#swSwell');
let lastFrame=0,interacting=false;
window.addEventListener('pointerdown',()=>interacting=true);
window.addEventListener('pointerup',()=>interacting=false);
function frame(now){requestAnimationFrame(frame);
  if(!interacting && now-lastFrame<40)return;
  lastFrame=now;
  const t=(now-T0)/1000;S.swellEnv=.5+.5*Math.sin(t*.55);
  if(S.swell)swLens.style.setProperty('--lo',(.45+S.swellEnv*.55).toFixed(3));
  KNOBS.forEach(k=>k.tick(now));
  if($('#stage').classList.contains('active'))drawLens(t);else lfos.forEach(l=>drawLFO(l,t));
  drawMeter(t);}
applyPatch(0,true);setPuck(.62,.38);status();drawEngineStatic();requestAnimationFrame(frame);

// --- Bind v0 Hardware Controls to JUCE 9 APVTS ---
// 1. Clicking KALLOS brand opens Audio/MIDI Settings
const brandEl = $('.brand');
if (brandEl) {
  brandEl.style.cursor = 'pointer';
  brandEl.title = 'Audio & MIDI Settings (Ctrl+,)';
  brandEl.addEventListener('click', () => openAudioSettings());
}

// 2. Wire Stage & Engine Knobs -> JUCE
Object.entries(reg).forEach(([id, api]: [string, any]) => {
  if (!api || typeof api.set !== 'function') return;
  const origSet = api.set.bind(api);
  api.set = (n: number, silent?: boolean, instant?: boolean) => {
    origSet(n, silent, instant);
    if (silent) return;
    if (jSliders[id as keyof typeof jSliders]) {
      jSliders[id as keyof typeof jSliders].setNormalisedValue(clamp(n));
    } else if (engineKnobMap[id]) {
      setEngineParam(engineKnobMap[id], clamp(n));
    }
  };
});

// 3. Wire Harmonic Stack Faders -> JUCE
faderApis.forEach((f: any, idx: number) => {
  const origSet = f.set.bind(f);
  f.set = (n: number) => {
    origSet(n);
    if (faderParamIds[idx]) setEngineParam(faderParamIds[idx], clamp(n));
  };
});

// 4. Wire Filter Mode & LFOs -> JUCE
$$('#fmode button').forEach((b: any) => {
  b.addEventListener('click', () => {
    setEngineParam('FILTER_MODE', filterModeNorm[b.dataset.m] ?? 0);
  });
});

lfos.forEach((l: any, idx: number) => {
  const prefix = idx === 0 ? 'LFO1' : 'LFO2';
  $$('.mini', l.el).forEach((b: any) => {
    b.addEventListener('click', () => setEngineParam(`${prefix}_SHAPE`, lfoShapeNorm[b.textContent] ?? 0));
  });
  const rb = $('.rate', l.el);
  if (rb) {
    rb.addEventListener('click', () => setEngineParam(`${prefix}_RATE`, clamp(RATES[l.ri] / 8.0)));
  }
});

// 5. Wire Observatory XY Puck -> MORPH_X / MORPH_Y
const origSetPuck = setPuck;
setPuck = (x: number, y: number) => {
  origSetPuck(x, y);
  jSliders.morphX.setNormalisedValue(clamp(S.puck.x));
  jSliders.morphY.setNormalisedValue(clamp(1 - S.puck.y));
};

// 6. Wire Dock (Key, Octave, Arp/Chord, Rate, Voicing, Drone, Swell) -> JUCE
$$('#keys button').forEach((b: any, i: number) => {
  b.addEventListener('click', () => jCombos.droneKey.setChoiceIndex(i));
});
$$('#oct button').forEach((b: any, i: number) => {
  b.addEventListener('click', () => jSliders.droneOctave.setNormalisedValue(i / 2));
});
$$('#mode button').forEach((b: any) => {
  b.addEventListener('click', () => {
    jCombos.arpMode.setChoiceIndex(b.textContent === 'ARP' ? 2 : 0);
  });
});
const rateMapToJuce = [0, 1, 3, 2, 3];
$('#rdn')?.addEventListener('click', () => jCombos.arpRate.setChoiceIndex(rateMapToJuce[S.rate] ?? 1));
$('#rup')?.addEventListener('click', () => jCombos.arpRate.setChoiceIndex(rateMapToJuce[S.rate] ?? 1));
$$('#voicing button').forEach((b: any, i: number) => {
  b.addEventListener('click', () => jCombos.arpVoicing.setChoiceIndex(i));
});
$('#swDrone')?.addEventListener('click', () => jToggles.droneOn.setValue(S.drone));
$('#swSwell')?.addEventListener('click', () => jToggles.swellOn.setValue(S.swell));

// 7. Wire Preset Library, Prev/Next, INIT, SAVE -> JUCE
const rebuildLibraryFromTelemetry = () => {
  const tel = getHaloTelemetry();
  if (!tel.presets || tel.presets.length === 0) return;
  const host = $('#libList');
  if (!host) return;
  host.innerHTML = '';
  $('#libCount').textContent = String(tel.presets.length).padStart(2, '0');
  tel.presets.forEach((p: any, i: number) => {
    const cleanName = (p.name.includes('//') ? p.name.split('//')[1] : p.name).trim();
    const b = document.createElement('button');
    b.className = 'card' + (!tel.initMode && i === tel.activePreset ? ' on' : '');
    b.append(art(i));
    const t = document.createElement('div');
    t.innerHTML = `<div class="t">${cleanName}</div><div class="g">${String(i + 1).padStart(2, '0')} · ${p.category || 'FACTORY'}</div>`;
    b.append(t);
    b.addEventListener('click', () => {
      selectPreset(i);
      setName(cleanName, `${String(i + 1).padStart(2, '0')} · ${p.category || 'FACTORY'}`);
      $$('#libList .card').forEach((c: any, k: number) => c.classList.toggle('on', k === i));
    });
    host.append(b);
  });
};
rebuildLibraryFromTelemetry();

$('#prev')?.addEventListener('click', () => {
  const tel = getHaloTelemetry();
  const next = (tel.activePreset - 1 + tel.presets.length) % tel.presets.length;
  selectPreset(next);
  setTimeout(rebuildLibraryFromTelemetry, 60);
});
$('#next')?.addEventListener('click', () => {
  const tel = getHaloTelemetry();
  const next = (tel.activePreset + 1) % tel.presets.length;
  selectPreset(next);
  setTimeout(rebuildLibraryFromTelemetry, 60);
});
$('#init')?.addEventListener('click', () => {
  initPreset();
  setTimeout(rebuildLibraryFromTelemetry, 60);
});
$('#save')?.addEventListener('click', () => savePreset());

// 8. Sync live JUCE APVTS values & real stereo RMS meter into the Hardware UI
setInterval(() => {
  const tel = getHaloTelemetry();
  (['drone','timbre','shimmer','space','size','chorus','damp','air','master'] as const).forEach((k) => {
    const jVal = jSliders[k].getNormalisedValue();
    if (reg[k] && Math.abs(reg[k].get() - jVal) > 0.015) {
      reg[k].set(jVal, true, false);
    }
  });
  const jx = jSliders.morphX.getNormalisedValue();
  const jy = 1 - jSliders.morphY.getNormalisedValue();
  if (Math.abs(S.puck.x - jx) > 0.015 || Math.abs(S.puck.y - jy) > 0.015) {
    origSetPuck(jx, jy);
  }
  if (tel.presets.length > 0 && $('#libList')?.children.length !== tel.presets.length) {
    rebuildLibraryFromTelemetry();
  }
}, 120);
