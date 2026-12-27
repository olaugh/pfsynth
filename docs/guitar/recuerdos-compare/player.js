import {preparePerformance} from '../performance.js'
import {changes,mapped,pdfBar,applyTab} from './comparison.js?v=3'
const $=id=>document.getElementById(id), press=(id,v)=>$(id).setAttribute('aria-pressed',v)
const bars=[],passes={},pitchSteps=[]
let score,alt,index=2,t=0,playing=false,loop=false,other=false,ctx,node,ready,last=-1
const clock=v=>Math.floor(v/60)+':'+String(Math.floor(v%60)).padStart(2,'0')
const name=n=>['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12]+(Math.floor(n/12)-1)
const error=e=>{$('status').textContent=e.message||e}
async function fetchData(url){
 const r=await fetch(url)
 if(!r.ok)throw Error('Cannot load '+url)
 return r
}
let comparing=false,loading=false
async function init(){
 score=preparePerformance(await (await fetchData('../pieces/tarrega-recuerdos/score.json')).json())
 score.notes.forEach((n,j)=>{
  const m=n.measure
  if(n.performedMeasure!==bars.length){
   const pass=passes[m]=(passes[m]||0)+1
   const pdf=mapped(m)?pdfBar(m,pass):null
   const mask=changes[m]||''
   bars.push({m,pdf,mask,notes:[],offset:j,start:Math.max(0,n.start-.012)})
  }
  bars.at(-1).notes.push(n)
 })
 alt=applyTab(bars,score.tuning)
 other=new URLSearchParams(location.search).has('pick')
 press('ours',!other);press('theirs',other)
 bars[0].start=0
 bars.forEach((b,i)=>{
  b.changed=b.notes.flatMap((n,j)=>b.mask[j]==='p'?[j]:[])
  for(const j of b.changed)pitchSteps.push(b.offset+j)
  b.end=bars[i+1]?.start??score.duration
  const label='Bar '+(i+1)+' · score '+b.m+(b.pdf?' / PDF '+b.pdf:' · unpaired')
  $('bar').add(new Option(label,i))
  const el=document.createElement('button')
  el.title=label;el.setAttribute('aria-label',label)
  el.className=b.mask.includes('p')?'p':b.mask?'s':''
  el.style.height=7+b.mask.replaceAll('.','').length+'px'
  el.onclick=()=>go(i)
  $('map').append(el)
 })
 $('seek').max=score.duration
 $('status').textContent=''
 $('play').disabled=false
 go(index)
}
function draw(){
 const b=bars[index],w=Math.max(325,$('sheet').clientWidth),left=24,dx=(w-left-4)/b.notes.length
 const dy=w<550?20:22,H=dy*6+38
 const x=i=>left+(i+.5)*dx
 $('bar').value=index
 $('both').disabled=!b.pdf || $('play').disabled && !ready
 $('order').textContent=comparing?(other?'2 / 2 · 14domino’s pick':'1 / 2 · pfsynth'):
   !b.pdf?'No alternate bar here.':b.mask?'pfsynth → 14domino’s pick':'Same notes and positions in this bar.'
 Array.from($('map').children).forEach((el,i)=>el.classList.toggle('on',i===index))
 const count=alt&&b.pdf?2:1
 let s='<svg viewBox="0 0 '+w+' '+(count*H+21)+'" role="img" aria-label="Tab, high E at top">'
 for(let row=0;row<count;row++){
  const top=row*H
  const title=row?'14domino’s pick  /  PDF '+b.pdf:'pfsynth  /  score '+b.m
  s+='<text x="0" y="'+(top+17)+'" font-size="14" font-weight="600" fill="'+(other===!!row||!b.pdf?'#8ee1cc':'#c2cccc')+'">'+title+'</text>'
  for(let j=0;j<6;j++){
   const y=top+42+dy*j
   s+='<text x="3" y="'+(y+4)+'" font-size="12" fill="#a6b5b6">'+'eBGDAE'[j]+'</text><path stroke="#465456" d="M20 '+y+'H'+w+'"/>'
  }
 }
 b.notes.forEach((n,i)=>{
  const kind=b.mask[i],c=kind==='s'?'#ffcb76':kind==='p'?'#ff9990':'#e0e6e4',xx=x(i)
  if(i===0||Math.floor(n.beat)!==Math.floor(b.notes[i-1].beat)){
    s+='<path stroke="#596465" d="M'+(xx-dx/2)+' 28v'+(count*H-34)+'"/><text fill="#a3b2b2" x="'+xx+'" text-anchor="middle" y="'+(count*H+14)+'" font-size="12">'+(1+Math.floor(n.beat)%3)+'</text>'
  }
  for(let r=0;r<count;r++){
   const note=r?alt[b.offset+i]:n, y=r*H+42+dy*(note.string-1)
   if(kind==='s'||kind==='p')s+='<rect x="'+(xx-dx*.47)+'" y="'+(r*H+28)+'" width="'+dx*.94+'" height="'+(H-34)+'" rx="3" fill="'+c+'" opacity=".09"/><text text-anchor="middle" x="'+xx+'" y="'+(r*H+35)+'" fill="'+c+'" font-size="8">'+(kind==='s'?'◆':'▲')+'</text>'
   if(kind==='p')s+='<rect x="'+(xx-dx*.46)+'" y="'+(y-9)+'" width="'+dx*.92+'" height="18" rx="4" fill="#ff9990"/>'
   s+='<text x="'+xx+'" y="'+(y+4)+'" font-family="monospace" font-weight="bold" font-size="'+Math.min(17,dx*.79)+'" text-anchor="middle" stroke="'+(kind==='p'?'none':'#1a2426')+'" stroke-width="3" paint-order="stroke" fill="'+(kind==='p'?'#180d0c':c)+'">'+note.fret+'</text>'
  }
 })
 $('sheet').innerHTML=s+'<rect id="cursor" y="25" width="'+dx+'" height="'+(count*H-28)+'" fill="#8ee1cc" opacity=".25"/></svg>'
 $('sheet').onclick=e=>{
  const rect=$('sheet').querySelector('svg').getBoundingClientRect()
  const scale=w/rect.width
  const x=(e.clientX-rect.left)*scale, y=(e.clientY-rect.top)*scale
  const row=count===2 && y>=H
  const i=Math.max(0,Math.min(b.notes.length-1,Math.floor((x-left)/dx)))
  const target=y%H<26||y>=count*H?t:b.notes[i].start-.003
  if(count===2 && row!==other){
   t=target
   selectTab(row)
  }else seek(target)
 }
 $('hint').textContent=!b.pdf?'Outside the comparison. Both play pfsynth.':b.m===31?'Russell drops to E4 on beat two in all three passes. The PDF holds F♯4.':b.m===3||b.m===4?'Listen for the open high E versus fret 5 on the B string.':!b.mask?'Same pitches and positions.':'Tap a highlighted fret to inspect that change.'
 last=-1
 update()
}
function update(){
 const b=bars[index]
 $('clock').textContent=clock(t)+' / '+clock(score.duration)
 $('seek').value=t
 const i=Math.max(0,b.notes.findLastIndex(n=>n.start<=t+.004))
 if(last===i)return
 last=i
 $('cursor').setAttribute('x',24+i*($('sheet').clientWidth-28)/b.notes.length)
 const desc=n=>name(n.pitch)+' · '+['high E','B','G','D','A','low E'][n.string-1]+' '+(n.fret?'fret '+n.fret:'open')
 const kind=b.mask[i]
 $('cursor').setAttribute('stroke',kind==='p'?'white':'none')
 $('cursor').setAttribute('stroke-opacity','1')
 $('cursor').setAttribute('fill-opacity','.24')
 $('cursor').removeAttribute('opacity')
 $('pitchBox').hidden=!b.changed.length
 if(b.changed.length){
  const j=b.changed.find(k=>k>=i)??b.changed.at(-1)
  const n=b.notes[j], step=b.offset+j
  const delta=alt[step].pitch-n.pitch
  const target=n.pitch+delta
  const direction=delta>0?'higher':'lower'
  const distance={1:'one semitone',2:'two semitones',12:'one octave'}[Math.abs(delta)]
  $('pitchBox').classList.toggle('preview',i!==j)
  $('where').textContent=(i===j?'Selected':i<j?'Upcoming':'Last change')+' · pluck '+(j+1)+' · beat '+(1+Math.floor(n.beat)%3)
  $('pair').textContent=name(n.pitch)+'  →  '+name(target)+'  '+(delta>0?'↑':'↓')
  $('interval').textContent='PDF '+distance+' '+direction+' than pfsynth'+(alt?' · fret '+n.fret+' → '+alt[step].fret:'')
 }
 $('detail').textContent=(kind==='s'?'◆ String':kind==='p'?'▲ Pitch':'Pluck')+' '+(i+1)+'  ·  '+desc(b.notes[i])+(alt&&b.pdf&&kind&&kind!=='.'?'  →  '+desc(alt[b.offset+i]):'')
}
function seek(v){
 t=Math.max(0,v)
 node?.port.postMessage({type:'seek',t})
 update()
}
function go(i){
 index=(i+bars.length)%bars.length
 t=bars[index].start
 draw();seek(t)
}
function tick(v){
 if(!playing||loading)return
 if(comparing && v>=bars[index].end){
  t=bars[index].start
  if(!other)selectTab(true)
  else {
   comparing=false
   playing=false
   $('play').textContent='▶ Play'
   selectTab(false)
  }
  return
 }
 if(loop&&v>=bars[index].end){seek(bars[index].start);return}
 t=v
 if(v>=bars[index].end&&index<bars.length-1){index++;draw()}
 else update()
}
async function audio(){
 ctx=new AudioContext({sampleRate:44100})
 await ctx.resume()
 const [wasm,ir]=await Promise.all([fetchData('../pfguitar.wasm').then(r=>r.arrayBuffer()),fetchData('../bodies/g05.wav').then(r=>r.arrayBuffer()).then(b=>ctx.decodeAudioData(b)),ctx.audioWorklet.addModule('../guitar-worklet.js')])
 node=new AudioWorkletNode(ctx,'pfguitar',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2]})
 const body=ctx.createConvolver()
 body.normalize=false;body.buffer=ir
 const gain=ctx.createGain()
 gain.connect(ctx.destination)
 const filters=['lowshelf','highshelf','lowpass'].map((type,i)=>{
  const f=ctx.createBiquadFilter();f.type=type;f.frequency.value=[275,1450,4200][i];f.gain.value=[4,-6,0][i];f.Q.value=-3;return f
 })
 node.connect(body)
 body.connect(filters[0]).connect(filters[1]).connect(filters[2]).connect(gain)
 const level=2.45/Math.sqrt(ir.getChannelData(0).reduce((a,x)=>a+x*x,0))
 gain.gain.value=level*10**(-1/20)
 await new Promise((resolve,reject)=>{
  node.port.onmessage=({data:d})=>{
   if(d.type==='ready'){
    for(const p of d.params)if(p.name in score.instrumentSettings)node.port.postMessage({type:'param',index:p.index,value:score.instrumentSettings[p.name]})
    ready=true;load();resolve()
   }
   if(d.type==='error'){error(d.text);reject(Error(d.text))}
   if(d.type==='loaded'){loading=false;if(!d.ok)error('Score load failed.')}
   if(d.type==='tick')tick(d.t)
   if(d.type==='end'){if(loop){seek(bars[index].start);node.port.postMessage({type:'play'})}else{toggle(false);go(0)}}
  }
  node.port.postMessage({type:'wasm',bytes:wasm},[wasm])
 })
}
function load(){
 if(!ready)return
 loading=true
 const source=other?alt:score.notes
 const b=bars[index]
 const notes=(comparing?source.slice(b.offset,b.offset+b.notes.length):source).map(n=>['a','m','i'].includes(n.pluck)?{...n,pluck_position:.22,pluck_tilt:(n.pluck_tilt??0)-1.6}:n)
 node.port.postMessage({type:'score',notes,duration:score.duration,loadingProfiles:score.loadingProfiles,tuning:score.tuning,seek:t})
 if(playing)node.port.postMessage({type:'play'})
}
async function toggle(v){
 $('play').disabled=true
 $('both').disabled=true
 try{
  if(!ready)await audio()
  await ctx.resume()
  playing=v
  node.port.postMessage({type:v?'play':'pause'})
  $('play').textContent=v?'Pause':'▶ Play'
 }catch(e){error(e)}finally{$('play').disabled=false;$('both').disabled=!bars[index].pdf}
}
function cancelPair(){
 if(!comparing)return
 comparing=false
 draw();load()
}
function step(dir,onlyPitch){
 cancelPair()
 if(!score)return
 const current=bars[index].offset+last
 const slot=onlyPitch
   ? dir>0 ? pitchSteps.find(k=>k>current)??pitchSteps[0] : pitchSteps.findLast(k=>k<current)??pitchSteps.at(-1)
   : (current+dir+score.notes.length)%score.notes.length
 if(playing){playing=false;node.port.postMessage({type:'pause'});$('play').textContent='▶ Play'}
 const n=score.notes[slot]
 index=n.performedMeasure-1
 t=n.start-.003
 draw();seek(t)
}
$('prevPitch').onclick=()=>step(-1,true)
$('nextPitch').onclick=()=>step(1,true)
window.addEventListener('keydown',e=>{
 if(e.altKey||e.ctrlKey||e.metaKey||e.target.matches('input,select')||!['ArrowLeft','ArrowRight'].includes(e.key))return
 e.preventDefault()
 step(e.key==='ArrowLeft'?-1:1,false)
})
$('both').onclick=()=>{
 loop=false;press('loop',false)
 comparing=true
 t=bars[index].start
 selectTab(false)
 if(!playing)toggle(true)
}
$('play').onclick=()=>toggle(!playing)
for(const id of ['ours','theirs','sheet','nav','map','seek','loop']){
 $(id).addEventListener(id==='seek'?'input':'click',cancelPair,true)
}
$('bar').addEventListener('change',cancelPair,true)
$('loop').onclick=()=>press('loop',loop=!loop)
$('next').onclick=()=>go(index+1)
$('back').onclick=()=>go(index-1)
$('bar').onchange=e=>go(+e.target.value)
$('seek').oninput=e=>{const v=+e.target.value;index=Math.max(0,bars.findLastIndex(b=>b.start<=v));t=v;draw();seek(v)}
$('jump').onclick=()=>{
 for(let k=1;k<=bars.length;k++){
  const i=(index+k)%bars.length
  if(bars[i].mask&&bars[i].mask.includes($('filter').value))return go(i)
 }
}
function selectTab(usePDF){
 if(!alt)return
 other=usePDF
 press('ours',!other);press('theirs',other)
 draw();load()
}
$('ours').onclick=()=>selectTab(false)
$('theirs').onclick=()=>selectTab(true)
window.onresize=()=>{if(bars.length)draw()}
init().catch(error)
