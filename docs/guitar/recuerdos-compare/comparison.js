// Observations by attack in the Mutopia source. No alternate score is bundled.
export const changes = {
3:'.................sss.sss',
4:'ssssssss.sssssss....s...',
5:'ssssssssssssssss....s...',
6:'ssssssss.sssssss....s...',
7:'ssssssssssssssssssssssss',
8:'ssssssssssssssssssssssss',
10:'ssssssssssssssss........',
11:'.ssssssssssssssssssssssss',
12:'.sssssssssssssssssssssss',
13:'.sssssssssssssssssssssss',
14:'ssssssssssssssssssss.sss',
15:'.ssssssssssssssssssssssss',
16:'ssssssssssssssssssssssss',
17:'.sss.sssssss.sss........',
26:'.....sss........ssssssss',
27:'.sssssssss...............',
28:'s.......................',
31:'.........ppp.ppp.ppp.ppp',
36:'s.......................',
43:'.sssssssssssssssssssssss',
44:'........p...............',
45:'........p...p...p...p...',
49:'s.......................',
54:'................ssssssss',
55:'ssssssssssss.sssssss.sss'
}
export const mapped = m => m!==37 && m<=55
export const pdfBar = (m,pass) => m>=38 ? m+14 : m>=21 && m<=35 && pass===2 ? m+16 : m

// Revoice the Mutopia performance in place by choosing a hand position.
// Keep unchanged plucks fixed. In the higher passages use the open G for
// the crossing in bars 5–6, then keep the thumb in position in 7–8.
function position(m,i,pitch){
  if(m===5 && pitch===55)return 0
  if(m===6)return pitch===55?0:4
  if(m===5 || m===7 || m===8)return 9
  if(m>=10 && m<=13)return 10
  if(m===14 || m===15)return 8
  if(m===16 || m===43)return 6
  if(m===26 && i<16)return 10
  return m===26 || m===27 || m>=54 ? 2 : 0
}
export function applyTab(bars,tuning) {
  const profiles=new Map(bars.flatMap(b=>b.notes.map(n=>[n.string+'-'+n.pitch,n.loadingProfile])))
  const result=[]
  for(const b of bars){
    b.notes.forEach((n,i)=>{
      const kind=b.mask[i]
      if(!kind || kind==='.'){result.push({...n});return}
      let pitch=n.pitch
      if(kind==='p'){
        // Hold the upper tremolo, drop the thumb an octave, or shift
        // the chromatic turn one thumb stroke earlier.
        if(b.m===31)pitch=b.notes[1].pitch
        else if(b.m===44)pitch-=12
        else if(b.m===45)pitch+=i<16?1:-1
        else throw Error('Unexpected pitch change')
      }
      const center=kind==="p" ? Math.max(0,pitch-tuning[n.string-1]) : position(b.m,i,pitch)
      const candidates=tuning.map((open,k)=>({string:k+1,fret:pitch-open}))
        .filter(v=>v.fret>=0 && v.fret<=19 && (kind!=='s'||v.string!==n.string))
        .sort((a,b)=>Math.abs(a.fret-center)-Math.abs(b.fret-center))
      const {string,fret}=candidates[0]
      result.push({...n,string,fret,pitch,finger:string===n.string&&pitch===n.pitch?n.finger:-1,
        loadingProfile:profiles.get(string+'-'+pitch) ?? (pitch===n.pitch?n.loadingProfile:undefined)})
    })
  }
  const next={}
  for(let i=result.length-1;i>=0;i--){
    const n=result[i]
    if(next[n.string]!=null)n.end=Math.min(n.end,next[n.string])
    next[n.string]=n.start
  }
  return result
}
