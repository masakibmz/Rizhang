let editorLayer=null
// Keep the account list and the original detail sheet mounted for an exact reverse transition.
function openEditor(markup,title){
 const old=$('.focusRecord')||sheet
 const layer=document.createElement('section')
 layer.id='editLayer';layer.className='editor'
 layer.setAttribute('role','dialog');layer.setAttribute('aria-modal','true');layer.setAttribute('aria-label',title)
 layer.innerHTML=markup
 overlay.append(layer)
 old.inert=true
 const trigger=old.querySelector('[data-act^="edit/"]')
 let frame=0,q=0,dest=1,gesture=null,metrics,targets
 function measure(){
   const delta=(old.getBoundingClientRect().top-layer.getBoundingClientRect().top)/scale
   const source=old.querySelector('.record .obj'),amount=old.querySelector('.record .amt')
   const obj=layer.querySelector('.readout .obj'),digits=layer.querySelector('#digits')
   function match(a,b){
      const ar=a.getBoundingClientRect(),br=b.getBoundingClientRect()
      return {x:(ar.left+ar.width/2-br.left-br.width/2)/scale,y:(ar.top+ar.height/2-br.top-br.height/2)/scale-delta,k:ar.height/br.height}
   }
   targets={source,amount,obj,digits,head:layer.querySelector('.sheetHead h2'),parts:Array.from(layer.querySelectorAll('.seg,.category,.transfer,.entryMeta,#note,.pad'))}
   metrics={delta,object:match(source,obj),price:match(amount,digits)}
   source.style.visibility=amount.style.visibility='hidden'
   old.style.visibility=''
 }
 function paint(p){
   q=clamp(p)
   const t=1-q
   layer.style.transform=`translate3d(0,${metrics.delta*t}px,0)`
   layer.style.setProperty('--surface',clamp(q*2.7))
   const place=(el,r)=>el.style.transform=`translate3d(${r.x*t}px,${r.y*t}px,0) scale(${mix(1,r.k,t)})`
   place(targets.obj,metrics.object);place(targets.digits,metrics.price)
   targets.head.style.opacity=clamp((q-.25)*2)
   old.style.opacity=clamp(1-q*2.6)
   targets.parts.forEach((el,i)=>{
      const local=clamp((q-.15-.063*i)/(.85-.063*i))
      el.style.opacity=clamp(local*1.65)
      el.style.transform=`translate3d(0,${(1-local)**2*(i===targets.parts.length-1?88:30)}px,0)`
   })
 }
 function clear(){
   cancelAnimationFrame(frame)
   old.inert=false;old.style.opacity='';old.style.visibility=''
   targets.source.style.visibility=targets.amount.style.visibility=''
   layer.remove();editorLayer=null;view='detail'
 }
 function finish(){
    cancelAnimationFrame(frame)
    if(!targets)return
    paint(1)
    layer.style.transform=''
    for(const el of [targets.obj,targets.digits,...targets.parts]){el.style.transform='';el.style.opacity=''}
    old.style.visibility='hidden'
 }
 function move(to){
    cancelAnimationFrame(frame)
    if(!targets||q===1){layer.style.transform='';measure()}
    const from=q,began=performance.now()
    dest=to
    const duration=reduce.matches?0:Math.max(120,Math.abs(to-from)*(to?490:400))
    const tick=time=>{
       const x=duration?clamp((time-began)/duration):1
       paint(mix(from,to,1-(1-x)**3*(1+2.45*x)))
       if(x<1)frame=requestAnimationFrame(tick)
       else if(to)finish()
       else {clear();trigger?.focus({preventScroll:true})}
    }
    tick(began)
 }
 layer.onpointerdown=e=>{
    if(e.target.closest('button')||!e.target.closest('.sheetHead,.grip'))return
    gesture={y:e.clientY,from:q}
    if(q===1)measure()
    cancelAnimationFrame(frame);layer.setPointerCapture(e.pointerId)
 }
 layer.onpointermove=e=>{
   if(gesture)paint(gesture.from-(e.clientY-gesture.y)/scale/Math.max(196,metrics.delta))
 }
 layer.onpointerup=layer.onpointercancel=e=>{
   if(!gesture)return
   gesture=null;move(e.type==='pointercancel'||q>.68?1:0)
 }
 editorLayer={layer,open:()=>move(1),back:()=>{if(dest)move(0)},clear,finish}
}
function openSearch(autoFocus=true){
 const field=$('#query'),results=$('#results')
 let matches=[],count=0
 function moreResults(){
    const stop=Math.min(count+32,matches.length)
    if(count>=stop)return
    results.querySelector('.list').insertAdjacentHTML('beforeend',matches.slice(count,stop).map(r=>row(r)).join(''))
    count=stop
 }
 function searchRows(){
    const terms=field.value.trim().toLowerCase().split(/\s+/)
    matches=sorted(rows.filter(r=>{
       const category=r.t===2?[]:[r.sub,cats[r.c],library[r.c]?.aliases,itemFor(r.c,r.sub||r.title)?.hints,itemFor(r.c,r.sub)?.hints]
       const str=[r.title,...category,r.note,types[entryKind(r)],accounts[r.a],r.t===2?accounts[r.b]:'',r.s,dayName(r.s),r.h,(r.n/100).toFixed(2)].join(' ').toLowerCase()
       return terms.every(w=>str.includes(w))
    }))
    count=0;results.scrollTop=0
    results.innerHTML=`<p class="caption">共 ${matches.length} 笔</p>`+(matches.length?'<div class="list"></div>':empty('没有匹配的记录'))
    moreResults()
 }
 field.oninput=searchRows
 results.onscroll=()=>{if(results.scrollTop+results.clientHeight>results.scrollHeight-460)moreResults()}
 searchRows()
 // Mobile Safari requires the tap to still be active to show its keyboard.
 const touch=matchMedia('(pointer:coarse)').matches
 const focus=()=>{if(autoFocus&&field.isConnected&&view==='search')field.focus({preventScroll:true})}
 if(touch)focus()
 anim(overlay,[{backgroundColor:'transparent'},{backgroundColor:'rgba(10,17,35,.25)'}],300)
 const flight=anim(sheet,[{opacity:0,transform:'translate3d(0,104px,0) scale(.986)'},{opacity:1,transform:'translate3d(0,0,0) scale(1)'}],405,'cubic-bezier(.22,.69,.19,1)')
 if(!touch)flight.onfinish=focus
}
