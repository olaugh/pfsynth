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

// Read only the exact six-page Sibelius export. Never execute PDF contents.
export async function readTab(bytes) {
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256',bytes))
  if (Array.from(digest,b=>b.toString(16).padStart(2,'0')).join('') !==
    'b649f6300b33456aa01df271b82ffd094b079cfb99bd336facaeead417873c03')
    throw Error('Choose the original December 2012 PDF from the link.')
  const rows = [[573.58,456.07,335.62,213.78,103.09],[669.07,548.93,428.01,312.83,195.02,88.52],
    [672.79,559.47,446.93,335.47,209.28,88.52],[675.89,545.83,423.67,308.49,196.26,88.52],
    [673.41,548.93,432.04,319.34,196.88,88.52],[682.71,561.49,440.26,320.43,207.88,88.52]]
  const decode = a => new TextDecoder('latin1').decode(a)
  const file=decode(bytes), result=[null]
  let page=0
  for(const m of file.matchAll(/\bstream\r?\n/g)){
    const start=m.index+m[0].length
    const data=bytes.slice(start,file.indexOf('endstream',start)-1)
    if(new Uint8Array(data)[0]!==120) continue
    const stream=new Blob([data]).stream().pipeThrough(new DecompressionStream('deflate'))
    const content=decode(await new Response(stream).arrayBuffer()).replace(/\s+/g,' ')
    if(!content.includes('52 0 0 52 0 0 Tm')) continue
    const glyphs=[...content.matchAll(/([\d.]+) ([\d.]+) cm BT (?:[-.\d]+ Tc )?52 0 0 52 0 0 Tm \/F\d.0 1 Tf \((\d+)\) Tj/g)]
    for(const y of rows[page++]){
      const line=glyphs.filter(g=>Math.abs(y-18.6-g[2])<20).sort((a,b)=>a[1]-b[1])
        .map(g=>({string:1+Math.round((y-g[2])/7.441),fret:+g[3]}))
      const n=line.length===49?25:24
      result.push(line.slice(0,n),line.slice(n))
    }
    if(page===6) break
  }
  return result
}
export function applyTab(bars,tab,tuning) {
  const profiles=new Map(bars.flatMap(b=>b.notes.map(n=>[n.string+'-'+n.pitch,n.loadingProfile])))
  const result=[]
  for(const b of bars){
    const a=tab[b.pdf]
    if(b.pdf && a?.length!==b.notes.length) throw Error('Bar length mismatch at '+b.pdf)
    b.notes.forEach((n,i)=>{
      if(!b.pdf){result.push({...n});return}
      const {string,fret}=a[i], pitch=tuning[string-1]+fret
      const kind=pitch!==n.pitch?'p':string!==n.string?'s':'.'
      if(kind!==(changes[b.m]?.[i]??'.')) throw Error('Comparison mismatch at bar '+b.m+' attack '+(i+1))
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
