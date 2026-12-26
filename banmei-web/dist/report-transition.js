// Unbend the ring at its twelve o'clock seam. Path length, curvature and the
// center of the ribbon change together until it fits the active month's bar.
function arcProjection(shape,t){
 const bend=2*Math.PI*(1-t)
 const mid=Math.PI*(1+.5*(1-(1-t)**2))
 const length=mix(204*Math.PI,shape.height,t)
 const radius=bend>1e-5?length/bend:0
 const edge=mix(22,shape.width/2,t)
 const point=(u,off)=>{
    if(!radius)return [-off,(.5-u)*length]
    const d=(u-.5)*bend,a=mid+d
    return [radius*(Math.sin(a)-Math.sin(mid))+off*Math.sin(a),
            radius*(Math.cos(mid)-Math.cos(a))-off*Math.cos(a)]
 }
 let xmin=Infinity,xmax=-Infinity,ymin=Infinity,ymax=-Infinity
 for(const off of [-edge,edge]){
   for(let i=0;i<=32;i++){
     const [x,y]=point(i/32,off)
     xmin=Math.min(xmin,x);xmax=Math.max(xmax,x);ymin=Math.min(ymin,y);ymax=Math.max(ymax,y)
   }
 }
 const fit=Math.min(1,(shape.W-20)/(xmax-xmin),260/(ymax-ymin))
 const w=(xmax-xmin)*fit/2,h=(ymax-ymin)*fit/2
 const slide=smoothPhase(t,.14,1)
 const cx=Math.min(shape.W-w-5,Math.max(w+5,mix(shape.W/2,shape.x,slide)))
 const cy=Math.min(275-h,Math.max(h+5,mix(140,shape.y,slide)))
 const at=(u,v)=>{
    const [x,y]=point(u,v)
    return `${cx+fit*(x-(xmin+xmax)/2)} ${cy+fit*(y-(ymin+ymax)/2)}`
 }
 return piece=>{
    const focus=piece.lift*(1-t)
    const outer=edge+focus,inner=-edge-.18*focus
    let u=mix(piece.from,piece.lo,t),v=mix(piece.to,piece.hi,t)
    if(v-u<.000001)return ''
    const gap=Math.min(.016/(2*Math.PI)*(1-t),.15*(v-u))
    u+=gap;v-=gap
    const outRate=length+outer*bend,inRate=length+inner*bend
    const limit=Math.min((v-u)*inRate/2.5,edge)
    const bottom=Math.min(limit,mix(6,piece.lo<.001?4:0,t))
    const top=Math.min(limit,mix(6,piece.hi>.999?9:0,t))
    const curve=(a,b,r,side)=>{
       if(!radius)return 'L'+at(b,r)
       const rad=(radius+r)*fit
       return `A${rad} ${rad} 0 ${+(Math.abs(b-a)*bend>Math.PI)} ${side} ${at(b,r)}`
    }
    return `M${at(u,outer-bottom)}Q${at(u,outer)} ${at(u+bottom/outRate,outer)}
      ${curve(u+bottom/outRate,v-top/outRate,outer,1)}
      Q${at(v,outer)} ${at(v,outer-top)}L${at(v,inner+top)}
      Q${at(v,inner)} ${at(v-top/inRate,inner)}
      ${curve(v-top/inRate,u+bottom/inRate,inner,0)}
      Q${at(u,inner)} ${at(u,inner+bottom)}Z`
 }
}
function smoothPhase(t,begin,end){
 const k=clamp((t-begin)/(end-begin))
 return k*k*(3-2*k)
}
function placeScenes(s){
 s.q('.ringScene').hidden=!!s.mode
 s.q('.trendScene').hidden=!s.mode
 s.q('.chartModes').style.setProperty('--mode',s.mode)
 s.host.querySelectorAll('.chartModes button').forEach((b,i)=>b.setAttribute('aria-pressed',String(i===s.mode)))
}
function makeSwitch(s){
 const graph=s.q('.reportGraph'),ring=s.q('.ringScene'),trendEl=s.q('.trendScene')
 const prior=1-s.mode
 // Set the correct start pose before exposing the hidden scene for measurement.
 // The ring's content fades as one layer; individual button transitions must not run.
 function setRingVisibility(t){
   const visible=1-smoothPhase(t,.015,.255)
   ring.style.setProperty('--ring-visible',visible)
   ring.style.setProperty('--read-scale',.90+.10*visible)
   ring.style.setProperty('--icons-visible',1-smoothPhase(t,.012,.145))
 }
 setRingVisibility(prior)
 trendEl.style.setProperty('--appear',prior)
 graph.classList.add('unfold')
 ring.hidden=trendEl.hidden=false
 const columns=Array.from(trendEl.querySelectorAll('.trendRows button'))
 const active=trendEl.querySelector('.trendRows button.active')
 const stage=graph.getBoundingClientRect(),unit=280/stage.height
 const rect=active.querySelector('.pillar').getBoundingClientRect()
 const W=stage.width*unit
 const shape={W,x:(rect.x+rect.width/2-stage.x)*unit,y:(rect.y+rect.height/2-stage.y)*unit,width:rect.width*unit,height:rect.height*unit}
 const siblings=columns.filter(b=>b!==active).map(b=>{
   const q=b.querySelector('.pillar').getBoundingClientRect()
   return {b,dx:(rect.x-q.x)/scale,order:Math.abs(columns.indexOf(b)-columns.indexOf(active))}
 })
 const ns='http://www.w3.org/2000/svg'
 const svg=document.createElementNS(ns,'svg')
 svg.classList.add('graphFlight');svg.setAttribute('viewBox',`0 0 ${W} 280`);svg.setAttribute('aria-hidden','true')
 const parts=[]
 let offset=0
 const pieces=reportSlices(s.data,s.focus).slice().sort((a,b)=>a.id-b.id)
 for(const g of pieces){
    const p=s.parts.get(g.id),weight=g.value/s.data.total
    const path=document.createElementNS(ns,'path')
    path.setAttribute('fill',g.color)
    path.setAttribute('stroke','#ffffff63')
    svg.append(path)
    const picked=s.focus===null||s.focus===g.id
    parts.push({path,from:p?p.from/(2*Math.PI):offset,to:p?p.to/(2*Math.PI):offset+weight,lo:offset,hi:offset+weight,lift:p?p.expansion*6.8:0,alpha:p?p.alpha:1,end:picked?1:.38})
    offset+=weight
 }
 graph.append(svg)
 let token=0,position=prior
 function paint(t){
   position=t
   const u=smoothPhase(t,.01,.88)
   if(parts.length){
     const outline=arcProjection(shape,u)
     for(const part of parts){
       part.path.setAttribute('d',outline(part))
       part.path.setAttribute('opacity',mix(part.alpha,part.end,u))
       part.path.setAttribute('stroke-width',mix(1.1,.35,u))
     }
   }
   setRingVisibility(t)
   trendEl.style.setProperty('--appear',smoothPhase(t,.42,.96))
   for(const {b,dx,order} of siblings){
      const k=smoothPhase(t,.38+order*.048,.82+order*.036)
      b.style.transform=`translate3d(${dx*(1-k)*.34}px,0,0) scaleY(${.13+.87*k})`
      b.style.opacity=k
   }
 }
 function stop(){
   cancelAnimationFrame(token)
   placeScenes(s)
   svg.remove();graph.classList.remove('unfold')
   for(const name of ['--ring-visible','--read-scale','--icons-visible'])ring.style.removeProperty(name)
   trendEl.style.removeProperty('--appear')
   for(const {b} of siblings){b.style.transform='';b.style.opacity=''}
   s.switching=null
 }
 function drive(to){
    cancelAnimationFrame(token)
    const begin=performance.now(),start=position,duration=Math.max(120,Math.abs(start-to)*635)
    function tick(time){
       if(!graph.isConnected)return stop()
       const k=clamp((time-begin)/duration)
       paint(mix(start,to,k))
       if(k<1)token=requestAnimationFrame(tick)
       else stop()
    }
    tick(begin)
 }
 return {drive,stop}
}
function switchReport(s,mode){
 if(s.mode===mode)return
 s.mode=mode
 const controls=s.q('.chartModes')
 controls.style.setProperty('--mode',mode)
 controls.querySelectorAll('button').forEach((b,i)=>b.setAttribute('aria-pressed',String(mode===i)))
 if(reduce.matches||!s.host.offsetWidth){s.switching?.stop();placeScenes(s);return}
 if(!s.switching){
    trend(s);paintSelectedBars(s)
    s.switching=makeSwitch(s)
 }
 s.switching.drive(mode)
}
