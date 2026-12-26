const usageKey='banmei.frequency.v1'
let usage={enabled:true,clock:0,counts:{}},recordedPick='',editorOrder=null
const oldService=s=>s==='其他 API'?'其他 AI 服务':(s||'').replace(/\s+API$/i,'')
function mapLegacy(row){
   if(row.t===2)return
   if(row.c===19){
      const label=oldService(row.sub||row.title)
      row.c=16
      row.sub=label==='API 用量'?'':label
      row.title=row.sub||'AI 订阅'
   }else if(row.c===16&&row.title==='AI 会员')row.title='AI 订阅'
}
function readFrequency(records){
  records.forEach(mapLegacy)
  let stored
  try{stored=JSON.parse(localStorage.getItem(usageKey))}catch{}
  if(stored?.counts){usage=stored;return}
  for(const r of records.filter(r=>r.t!==2&&!/^d\d+$/.test(r.id)).sort((a,b)=>(a.s+a.h).localeCompare(b.s+b.h)))countPick(r)
  saveUsage()
}
function saveUsage(){try{localStorage.setItem(usageKey,JSON.stringify(usage))}catch{}}
const idFor=(t,c,sub='')=>JSON.stringify([t,c,sub])
function countPick({t,c,sub}){
 if(t===2)return
 const now=++usage.clock
 for(const k of (sub?[idFor(t,c),idFor(t,c,sub)]:[idFor(t,c)])){
   usage.counts[k]=[(usage.counts[k]?.[0]||0)+1,now]
 }
}
function notePick(d,save=false){
 if(!usage.enabled||d.t===2)return
 const key=idFor(d.t,d.c,d.sub)
 if(save&&(key===recordedPick||d.id&&!d.changed))return
 countPick(d);recordedPick=key;saveUsage()
}
function comparePicks(a,b){
 if(!usage.enabled)return 0
 const A=usage.counts[a]||[0,0],B=usage.counts[b]||[0,0]
 return B[0]-A[0]||B[1]-A[1]
}
function parentOrder(t,quick=false){
 const ids=library.map((g,i)=>i).filter(i=>library[i].type===t||library[i].type===2)
 const fallback=t?income:spend
 const order=quick?[...fallback,...ids.filter(i=>!fallback.includes(i))]:ids
 return order.sort((a,b)=>comparePicks(idFor(t,a),idFor(t,b)))
}
function childOrder(c,t){
 const items=library[c].items
 return items.map((_,k)=>k).sort((a,b)=>comparePicks(idFor(t,c,items[a].label),idFor(t,c,items[b].label)))
}
function usageSwitch(small=false){
 return `<button class="usageToggle ${small?'mini':'option'}" type="button" role="switch" aria-checked="${usage.enabled}" aria-label="常用分类优先" data-act="usage"><span>${small?'常用优先':'常用分类优先'}</span><span class="toggleSlider"></span></button>`
}
function switchUsage(){
  usage.enabled=!usage.enabled;saveUsage()
  all('.usageToggle').forEach(b=>b.setAttribute('aria-checked',String(usage.enabled)))
  editorOrder=null
  if(choosing)$( '.editor .category').innerHTML=categorySlots(draft)
}
