// The old account, category or search results remain mounted and keep their scroll offset.
// Only three matched elements fly. No list reconstruction during opening or closing.
let sharedDetail=null
function presentRecord(source,title,html,right){
 const origin=view,root=document.createElement('section')
 const base=overlay.getBoundingClientRect(),h=sheet.offsetHeight
 const maxH=overlay.clientHeight-parseFloat(getComputedStyle(overlay).paddingTop)
 const newH=Math.min(maxH,Math.max(h,593))
 const shiftTop=newH-h
 root.className='focusRecord'
 root.setAttribute('role','dialog')
 root.setAttribute('aria-label',title)
 root.setAttribute('aria-modal','true')
 root.style.height=newH+'px'
 if(newH>=719)root.classList.add('tall')
 root.innerHTML=`<div class="grip"></div><div class="sheetHead">${btn('close',icon('ChevronLeft'),'round','返回流水')}<h2>${title}</h2><div>${right}</div></div><div class="body">${html}</div>`
 overlay.append(root)
 const flight=document.createElement('div')
 flight.className='recordFlight';flight.setAttribute('aria-hidden','true')
 overlay.append(flight)
 let progress=0,request=0,goal=1,gesture=null
 const meta=root.querySelector('.options'),trash=root.querySelector('.danger'),header=root.querySelector('.sheetHead')
 const sourceBody=sheet.querySelector('.body'),sourceHead=sheet.querySelector('.sheetHead')
 const rect=(el,label=false)=>{
    let r=el.getBoundingClientRect()
    // A flex label stretches across the row. Its visible ink starts at the left edge.
    if(label&&el.firstChild){
      const text=document.createRange()
      text.selectNodeContents(el)
      const width=Math.min(r.width,text.getBoundingClientRect().width)
      r={left:r.left,top:r.top,width,height:r.height}
    }
    return {x:(r.left-base.left+r.width/2)/scale,y:(r.top-base.top+r.height/2)/scale,w:r.width/scale,h:r.height/scale}
 }
 const parts=[['.obj','.record .obj'],['.rtext b','.record h2'],['.amt','.record .amt']].map(([a,b],i)=>{
    const start=source.querySelector(a),end=root.querySelector(b)
    const tile=end.cloneNode(true)
    tile.classList.add('matched')
    const style=getComputedStyle(end)
    Object.assign(tile.style,{fontSize:style.fontSize,fontWeight:style.fontWeight,lineHeight:style.lineHeight,letterSpacing:style.letterSpacing,color:style.color})
    flight.append(tile)
    return {start,end,tile,i}
 })
 function measure(){
   for(const o of parts){
     o.a=rect(o.start,o.i===1);o.b=rect(o.end)
     o.tile.style.width=o.b.w+'px';o.tile.style.height=o.b.h+'px'
     o.ratio=o.i===1?parseFloat(getComputedStyle(o.start).fontSize)/parseFloat(getComputedStyle(o.end).fontSize):o.a.w/o.b.w
     o.start.style.visibility='hidden';o.end.style.visibility='hidden'
   }
   flight.hidden=false
 }
 function position(p){
    progress=clamp(p)
    const t=progress,u=1-t
    root.style.opacity=clamp(t*1.82)
    root.style.transform=`translate3d(0,${shiftTop*u}px,0)`
    sourceBody.style.opacity=clamp(1-t*1.65)
    sourceHead.style.opacity=clamp(1-t*3.7)
    header.style.opacity=clamp((t-.27)*3.1)
    header.style.transform=`translateX(${12*u}px)`
    const f=clamp((t-.23)/.77)
    for(const item of [meta,trash]){
       item.style.opacity=f
       item.style.transform=`translate3d(0,${(1-f)**1.5*(item===meta?31:47)}px,0)`
    }
    for(const {a,b,tile,ratio,i} of parts){
       const s=mix(ratio,1,t)
       const arc=Math.sin(t*Math.PI)
       const x=mix(a.x,b.x,t)-b.w/2+arc*(i===0?-19:i===2?10:0)
       const y=mix(a.y,b.y,t)-b.h/2-arc*(i===0?23:i===1?5:0)
       tile.style.transform=`translate3d(${x}px,${y}px,0) scale(${s})`
    }
 }
 function clean(){
    cancelAnimationFrame(request)
    parts.forEach(o=>o.start.style.removeProperty('visibility'))
    sourceHead.style.opacity='';sourceBody.style.opacity=''
    sheet.inert=false;root.remove();flight.remove()
    view=origin;sharedDetail=null
 }
 function run(to){
    cancelAnimationFrame(request)
    if(flight.hidden)measure()
    const prev=progress,began=performance.now()
    goal=to
    const duration=reduce.matches?0:Math.max(155,Math.abs(to-prev)*(to?500:420))
    function tick(now){
       const k=duration?clamp((now-began)/duration):1
       position(mix(prev,to,1-(1-k)**3*(1+2.15*k)))
       if(k<1)request=requestAnimationFrame(tick)
       else if(!to){clean();source.focus({preventScroll:true})}
       else{
          flight.hidden=true
          parts.forEach(o=>o.end.style.removeProperty('visibility'))
          root.style.transform=''
          root.querySelector('button').focus({preventScroll:true})
       }
    }
    request=requestAnimationFrame(tick)
 }
 function back(){if(goal)run(0)}
 root.onpointerdown=e=>{
    if(e.target.closest('button')||!e.isPrimary||e.button!==0)return
    gesture={x:e.clientX,y:e.clientY,id:e.pointerId,down:!!e.target.closest('.sheetHead,.grip'),dragging:false}
 }
 root.onpointermove=e=>{
    if(!gesture||gesture.id!==e.pointerId)return
    const x=(e.clientX-gesture.x)/scale,y=(e.clientY-gesture.y)/scale
    const val=gesture.down?y:x
    if(!gesture.dragging){
       if(val<=6||!gesture.down&&Math.abs(y)>x)return
       gesture.dragging=true;gesture.from=progress
       cancelAnimationFrame(request);root.setPointerCapture(e.pointerId)
       if(flight.hidden)measure()
    }
    position(gesture.from-val/(gesture.down?236:249))
 }
 root.onpointerup=root.onpointercancel=e=>{
    if(gesture?.dragging){
       swallow=performance.now()+145;run(e.type==='pointercancel'||progress>.68?1:0)
    }
    gesture=null
 }
 view='detail';sheet.inert=true
 sharedDetail={back,clean}
 measure();position(0);run(1)
}
