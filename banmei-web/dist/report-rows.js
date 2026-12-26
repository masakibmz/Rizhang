function focusedCategory(s){
 if(s.focus==null)return null
 return s.data.slices.find(g=>g.id===s.focus)||s.data.ranking.find(g=>g.id===s.focus)||null
}
function focusRecords(s,g){
 return g?s.data.records.filter(r=>g.other?g.other.includes(r.c):r.c===g.id):s.data.records
}
// If a category from the list is grouped under “其余”, give it a wedge of its own.
function reportSlices(data,key){
 if(key==null||data.slices.some(g=>g.id===key))return data.slices
 const entry=data.ranking.find(g=>g.id===key)
 if(!entry)return data.slices
 return data.slices.flatMap(g=>g.id===-1?
   [{...g,value:g.value-entry.value,count:g.count-entry.count,other:g.other.filter(id=>id!==key)},entry]:[g])
}
function showReportRows(s,initial=false){
 const g=focusedCategory(s)
 const entries=focusRecords(s,g)
 const section=s.q('.reportHeading'),heading=section.querySelector('h2')
 const title=g?g.title+'明细':s.kind?'收入分类':'支出分类'
 const identity=[s.data.month,s.kind,g?.id??'all'].join('/')
 const previous=s.listKey,changed=identity!==previous
 const swap=!initial&&changed&&(g||s.detailList)&&!reduce.matches
 s.listKey=identity
 heading.textContent=title
 section.querySelector('small').textContent=entries.length+' 笔'
 section.querySelector('.backRank').hidden=!g
 section.querySelector('.monthRows').hidden=!!g
 section.style.setProperty('--tone',g?.color||'transparent')
 section.classList.toggle('isDetail',!!g)
 if(swap)anim(heading,[{opacity:.4,transform:'translateY(5px)'},{opacity:1,transform:'none'}],245)
 if(!changed&&s.listRows===rows&&s.listHidden===hidden)return
 s.listRows=rows;s.listHidden=hidden
 const container=s.q('.reportLists'),old=s.detailList||s.ranking
 const next=g?document.createElement('div'):s.ranking
 if(g){
   const panel=s.host.parentElement
   const target=Math.max(0,s.host.offsetTop+section.offsetTop-s.q('.rTools').offsetHeight-6)
   if(panel.scrollTop>target)panel.scrollTo({top:target,behavior:reduce.matches?'auto':'smooth'})
   next.className='recordRows list'
   next.innerHTML=entries.map(r=>row(r)).join('')
   next.setAttribute('role','group')
   next.setAttribute('aria-label',title)
   container.append(next)
 }
 s.detailList=g?next:null
 if(old===next)return
 // Keep a single outgoing layer. Gestures may cross several sectors per frame.
 if(s.leaving){
    const out=s.leaving
    s.leaving=null
    out.getAnimations().forEach(a=>a.cancel())
    if(out!==s.ranking&&out!==next)out.remove()
    out.classList.remove('listOut')
    if(out!==next)out.hidden=true
 }
 next.hidden=false;next.inert=false
 old.inert=true
 for(const el of [old,next])el.getAnimations({subtree:true}).forEach(a=>a.cancel())
 const leave=()=>{
    old.classList.remove('listOut')
    if(old===s.ranking)old.hidden=true
    else old.remove()
    s.leaving=null
 }
 if(!swap){leave();return}
 s.leaving=old
 old.classList.add('listOut')
 const direction=g?1:-1
 const exit=anim(old,[{opacity:1,transform:'none'},{opacity:0,transform:`translate3d(0,${-11*direction}px,0) scale(.987)`}],145)
 exit.onfinish=()=>{if(s.leaving===old)leave()}
 const sample=Array.from(next.children).slice(0,9)
 for(const [j,el] of sample.entries()){
   el.animate([{opacity:0,transform:`translate3d(0,${direction*19}px,0)`},{opacity:1,transform:'none'}],{
      duration:310,delay:65+Math.min(j,5)*20,fill:'backwards',easing:'cubic-bezier(.18,.8,.2,1)'})
 }
}
function paintSelectedBars(s){
 const g=focusedCategory(s)
 for(const block of s.host.querySelectorAll('.barColors i')){
    const selected=g&&Number(block.dataset.sector)===g.id
    block.classList.toggle('secondaryBar',!!g&&!selected)
    block.classList.toggle('pickedBar',!!selected)
 }
 const text=s.q('.chartTop small')
 text.textContent=statsView.slice(0,4)+'年 · '+(g?g.title+' '+shortCash(g.value):s.kind?'收入':'支出')
}
