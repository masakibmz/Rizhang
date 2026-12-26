// Unbend the ring at its twelve o'clock seam. Path length, curvature and the
// center of the ribbon change together until it fits the active month's bar.
function arcProjection(shape,t){
 if(t>=1-1e-6)t=1
 const bend=2*Math.PI*(1-t)
 const mid=Math.PI*(1+.5*(1-(1-t)**2))
 const length=mix(204*Math.PI,shape.height,t+.46*t*(1-t))
 const radius=bend>1e-5?length/bend:0
 const edge=mix(22,shape.width/2,t)
 const point=(u,off)=>{
    if(!radius)return [-off,(.5-u)*length]
    const d=(u-.5)*bend,a=mid+d
    return [radius*(Math.sin(a)-Math.sin(mid))+off*Math.sin(a),
            radius*(Math.cos(mid)-Math.cos(a))-off*Math.cos(a)]
 }
 let xmin=Infinity,xmax=-Infinity,ymin=Infinity,ymax=-Infinity
 // Exact extrema of the two arcs and their end caps.
 for(let i=-1;i<=5;i++){
    const u=i<0?0:i===5?1:bend ? .5+(i*Math.PI/2-mid)/bend : -1
    if(u<0||u>1)continue
    for(const off of [-edge,edge]){
      const [x,y]=point(u,off)
      xmin=Math.min(xmin,x);xmax=Math.max(xmax,x);ymin=Math.min(ymin,y);ymax=Math.max(ymax,y)
    }
 }
 const fit=Math.min(1,(shape.W-20)/(xmax-xmin),260/(ymax-ymin))
 const w=(xmax-xmin)*fit/2,h=(ymax-ymin)*fit/2
 const pad=4+6*(1-t)
 const room=shape.W/2-w-pad
 const cx=Math.min(140+room,Math.max(140-room,mix(140,shape.x,t)))
 const cy=Math.min(280-h-pad,Math.max(h+pad,mix(140,shape.y,t)))
 function at(u,v){
    const [x,y]=point(u,v)
    return [cx+fit*(x-(xmin+xmax)/2),cy+fit*(y-(ymin+ymax)/2)]
 }
 function outline(u,v,lift){
    const focus=lift*(1-t)
    const outer=edge+focus,inner=-edge-.18*focus
    const first=u<.000001,last=v>.999999
    if(v-u<.000001)return ''
    const gap=Math.min(.016/(2*Math.PI)*(1-t),.15*(v-u))
    u+=gap;v-=gap
    const outRate=length+outer*bend,inRate=length+inner*bend
    const limit=Math.min((v-u)*inRate/2.5,edge)
    const bottom=Math.min(limit,mix(6,first?4:0,t))
    const top=Math.min(limit,mix(6,last?9:0,t))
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
 return {outline,at,left:cx-w,right:cx+w,t}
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
// Same bounded acceleration as the native RZChartMotion. The visible path
// and the velocity survive a reversal, even between two animation frames.
function advanceChart(m,target,dt){
 if(m.position===target){m.velocity=0;return}
 if(dt<=0)return
 const speed=target?1.9:-1.9
 const ramp=Math.min(dt,Math.abs(speed-m.velocity)/76)
 const v=m.velocity+Math.max(-76*dt,Math.min(76*dt,speed-m.velocity))
 m.position=clamp(m.position+(m.velocity+v)*.5*ramp+v*(dt-ramp))
 m.velocity=m.position===0||m.position===1?0:v
}
function makeSwitch(s){
 const graph=s.q('.reportGraph'),ring=s.q('.ringScene'),trendEl=s.q('.trendScene')
 const columns=Array.from(trendEl.querySelectorAll('.trendRows button'))
 const motion={position:1-s.mode,velocity:0}
 let shape,token=0,last=0,active
 // The live dial paths stay mounted. Target measurements are only needed
 // when data or the viewport changes, never inside the animation loop.
 graph.classList.add('unfold')
 ring.hidden=trendEl.hidden=false
 ring.inert=trendEl.inert=true
 function measure(){
   if(!s.host.offsetWidth)return stop()
   for(const b of columns)b.style.removeProperty('--rise')
   active=columns.findIndex(b=>b.classList.contains('active'))
   const stage=graph.getBoundingClientRect(),unit=280/stage.height
   const rects=columns.map(b=>b.querySelector('.pillar').getBoundingClientRect())
   const centers=rects.map(r=>140+(r.x+r.width/2-stage.x-stage.width/2)*unit)
   const rect=rects[active]
   shape={W:stage.width*unit,x:centers[active],centers,y:(rect.y+rect.height/2-stage.y)*unit,
          width:rect.width*unit,height:rect.height*unit}
   paint()
 }
 function paint(){
   const t=motion.position,empty=!s.data.total
   const u=smoothPhase(t,.015,.79)
   const band=s.switching.band=arcProjection(shape,u)
   const dial=1-smoothPhase(t,0,empty ? .52 : .255)
   const handoff=smoothPhase(t,.79,.90)
   ring.style.setProperty('--ring-visible',dial)
   ring.style.setProperty('--read-scale',.9+.1*dial)
   band.icons=1-smoothPhase(t,0,.145)
   ring.style.setProperty('--icons-visible',band.icons)
   ring.style.setProperty('--band-visible',1-handoff)
   ring.style.setProperty('--bend',1-u)
   trendEl.style.setProperty('--guides',smoothPhase(t,empty ? .22 : .45,empty ? .62 : .82))
   trendEl.style.setProperty('--title',smoothPhase(t,empty ? .45 : .68,.92))
   const labels=smoothPhase(t,empty ? .72 : .79,1)
   columns.forEach((b,i)=>{
      const d=Math.abs(i-active),x=shape.centers[i]
      const space=Math.max(band.left-x,x-band.right)-shape.width/2
      let rise=1
      if(empty)rise=smoothPhase(t,.24+.022*d,.79+.02*d)
      else if(d)rise=smoothPhase(space,shape.width*.035,shape.width*.32)*smoothPhase(t,.65-.041*(d-1),.94-.018*(d-1))
      b.style.setProperty('--rise',rise)
      b.style.setProperty('--bar-ink',!d&&!empty?handoff:rise)
      b.style.setProperty('--label',labels*smoothPhase(rise,.55,1))
   })
   paintDial(s)
 }
 function stop(){
   cancelAnimationFrame(token)
   window.removeEventListener('resize',measure)
   s.switching=null
   placeScenes(s)
   graph.classList.remove('unfold')
   ring.inert=trendEl.inert=false
   for(const name of ['--ring-visible','--read-scale','--icons-visible','--band-visible','--bend'])ring.style.removeProperty(name)
   for(const name of ['--guides','--title'])trendEl.style.removeProperty(name)
   for(const b of columns)for(const name of ['--rise','--bar-ink','--label'])b.style.removeProperty(name)
   paintDial(s)
 }
 function tick(now){
    if(!graph.isConnected||reduce.matches)return stop()
    advanceChart(motion,s.mode,(now-last)/1000)
    last=Math.max(last,now)
    if(motion.position===s.mode)return stop()
    paint()
    token=requestAnimationFrame(tick)
 }
 function drive(){
    cancelAnimationFrame(token)
    last=performance.now()
    if(motion.position===s.mode)return stop()
    if(!shape)measure()
    token=requestAnimationFrame(tick)
 }
 window.addEventListener('resize',measure)
 return {drive,stop,measure}
}
function switchReport(s,mode){
 if(s.mode===mode)return
 s.mode=mode
 const controls=s.q('.chartModes')
 controls.style.setProperty('--mode',mode)
 controls.querySelectorAll('button').forEach((b,i)=>b.setAttribute('aria-pressed',String(mode===i)))
 if(reduce.matches||!s.host.offsetWidth){s.switching?.stop();placeScenes(s);return}
 if(!s.switching)s.switching=makeSwitch(s)
 s.switching.drive()
}
