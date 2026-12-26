const dialPalette=['#4269f5','#fb9854','#20b39c','#9966ed','#ec9b29','#efb136','#17a683','#f1697c','#437af0','#8a68e1','#d86fb4','#159e9e','#ed6474','#8092ad','#4ea2c4','#18afbf','#7458e9','#388ed4','#e3557c']
let report=null
function reportData(month,kind){
 const entries=forMonth(month),[expense,income]=totals(entries)
 const records=entries.filter(r=>r.t===kind),groups=new Map()
 const total=kind?income:expense
 for(const r of records){
   if(!groups.has(r.c))groups.set(r.c,{id:r.c,title:cats[r.c],count:0,value:0,color:dialPalette[r.c%dialPalette.length]})
   const g=groups.get(r.c);g.count++;g.value+=r.n
 }
 const ranking=Array.from(groups.values()).filter(g=>g.value).sort((a,b)=>b.value-a.value||a.id-b.id)
 const slices=ranking.slice()
 if(slices.length>7){
    const rest=slices.splice(6)
    slices.push({id:-1,title:'其余分类',color:'#94a4bd',count:rest.reduce((n,a)=>n+a.count,0),value:rest.reduce((n,a)=>n+a.value,0),other:rest.map(a=>a.id)})
 }
 return {month,kind,total,expense,income,records,ranking,slices}
}
function reportMonth(target){
 const s=report
 if(tab!==2||!s||!s.host.isConnected||target===statsView||target<'1900-01'||target>'2099-12')return
 const direction=target<statsView?-1:1
 statsView=target
 if(!s.months.includes(target)||s.mode===0)s.months=reportPeriod(target)
 s.focus=null;syncReport(s,direction)
}
function reportPeriod(m){return Array.from({length:6},(_,i)=>ym(prevMonth(m+'-01',i-5)))}
function reportPicker(){
 let year=+statsView.slice(0,4)
 panelPicker('选择月份',box=>{
   box.innerHTML=`<div class="monthnav">${btn('before',icon('ChevronLeft'),'','上一年')}<strong>${year} 年</strong>${btn('after',icon('ChevronRight'),'','下一年')}</div><div class="pick">${Array.from({length:12},(_,i)=>btn('select/'+pad(i+1),(i+1)+' 月',statsView===year+'-'+pad(i+1)?'primary':'')).join('')}</div><div class="shortcutRow">${btn('now','回到本月')}</div>`
   return act=>{
     if(act==='before'||act==='after'){year=Math.min(2099,Math.max(1900,year+(act==='before'?-1:1)));box.renderAgain();return}
     const next=act==='now'?ym(today()):year+'-'+act.slice(7)
     dismissPicker();reportMonth(next)
   }
 })
}
function mountReport(panel){
 if(report?.host.isConnected){
    if(report.data.month!==statsView){report.focus=null;report.months=reportPeriod(statsView)}
    syncReport(report);return
 }
 const host=document.createElement('div')
 host.className='reportPage'
 panel.replaceChildren(host)
 host.innerHTML=`<div class="rTools">
   <div class="rMonth">${btn('month/-1',icon('ChevronLeft'),'','上个月')}${btn('reportMonth','<b></b>'+icon('ChevronDown'),'','选择月份')}${btn('month/1',icon('ChevronRight'),'','下个月')}</div>
   <div class="chartModes glass">${btn('chart/0',icon('ChartPie'),'','分类圆环')}${btn('chart/1',icon('ChartNoAxesColumn'),'','近六个月趋势')}</div>
 </div>
 <div class="reportGraph">
    <div class="ringScene">
      <div class="dial" role="group" aria-label="分类占比"><svg viewBox="0 0 280 280" class="wheelSVG" aria-hidden="true">
       <g class="dialBackdrop"><circle cx="140" cy="140" r="131" pathLength="96" stroke="currentColor" stroke-width="3" stroke-dasharray=".19 .81" fill="none" opacity=".25"/>
       <circle class="track" cx="140" cy="140" r="102" fill="none" stroke-width="44"/></g>
       <g class="arcGroup"></g>
      </svg><div class="dialIcons"></div>
      <button class="dialRead" data-act="focusDetails"><span class="dialLabel"></span><b class="dialAmount"></b><small></small></button></div>
      <button class="dialClear" data-act="clearFocus" hidden aria-label="清除选择">${icon('X')}</button>
    </div>
    <div class="trendScene" hidden>
     <div class="chartTop"><span>近六个月</span><small></small></div>
     <div class="trendRows">${Array.from({length:6},(_,i)=>btn('column/'+i,'<em></em><span class="pillar"></span><b></b>')).join('')}</div>
    </div>
 </div>
 <div class="reportTotals">${['支出','收入','结余'].map((name,i)=>btn('reportKind/'+i,`<span>${name}</span><strong></strong>`)).join('')}</div>
 <div class="section reportHeading"><h2 aria-live="polite"></h2><small></small><div class="end">${btn('monthRows','本月明细 ›','monthRows')}${btn('clearFocus','全部分类','backRank','返回全部分类')}${btn('hide','','reportEye','切换金额显示')}</div></div>
 <div class="reportLists"><div class="ranking"></div></div>`
 const s=report={host,kind:0,mode:0,focus:null,months:reportPeriod(statsView),parts:new Map(),meters:new Map(),frame:0,reading:null}
 s.q=sel=>host.querySelector(sel)
 s.ring=s.q('.dial')
 s.arcGroup=s.q('.arcGroup')
 s.display=s.q('.dialRead')
 s.label=s.q('.dialLabel')
 s.number=s.q('.dialAmount')
 s.count=s.display.querySelector('small')
 s.ranking=s.q('.ranking')
 setupDial(s)
 syncReport(s,0,true)
}
function polar(r,a){return [140+r*Math.sin(a),140-r*Math.cos(a)]}
function sector(a,b,r,R){
 const len=b-a
 if(len<.001)return ''
 const pad=Math.min(.016,len*.15)
 a+=pad;b-=pad
 const k=Math.min(6,(b-a)*r/2.5)
 const out1=polar(R,a+k/R),out2=polar(R,b-k/R),end=polar(R-k,b),inn1=polar(r,b-k/r),inn2=polar(r,a+k/r)
 return `M${polar(R-k,a)} Q${polar(R,a)} ${out1} A${R} ${R} 0 ${+(b-a-2*k/R>Math.PI)} 1 ${out2} Q${polar(R,b)} ${end} L${polar(r+k,b)} Q${polar(r,b)} ${inn1} A${r} ${r} 0 ${+(b-a-2*k/r>Math.PI)} 0 ${inn2} Q${polar(r,a)} ${polar(r+k,a)}Z`
}
function newSlice(s,g){
 const ns='http://www.w3.org/2000/svg'
 const group=document.createElementNS(ns,'g'),key='ink'+(g.id+1)
 group.innerHTML=`<defs><linearGradient id="${key}" gradientTransform="rotate(70 .5 .5)"><stop stop-color="${g.color}"/><stop offset="1" stop-color="${g.color}" stop-opacity=".83"/></linearGradient></defs><path class="dialDepth" fill="${g.color}" transform="translate(0 2.4)"/><path class="dialFace" fill="url(#${key})" stroke="#ffffff4f" stroke-width="1.15"/>`
 s.arcGroup.append(group)
 const mark=document.createElement('span');mark.className='pieceLabel'
 mark.innerHTML=icon(g.id===-1?'Ellipsis':library[g.id].mark).replace('symbols.svg','categories.svg')
 s.q('.dialIcons').append(mark)
 return {id:g.id,group,paths:group.querySelectorAll('path'),mark,weight:0,expansion:0,alpha:1}
}
function paintDial(s){
 const band=s.switching?.band
 let sum=0
 for(const p of s.parts.values())sum+=Math.max(0,p.weight)
 let angle=0
 for(const p of [...s.parts.values()].sort((a,b)=>a.id-b.id)){
   const arc=sum?Math.max(0,p.weight)*2*Math.PI/sum:0
   const mid=angle+arc/2,lift=p.expansion*6.8
   const path=band?band.outline(angle/(2*Math.PI),(angle+arc)/(2*Math.PI),lift):sector(angle,angle+arc,80-lift*.18,124+lift)
   p.from=angle;p.to=angle+arc
   p.group.style.opacity=p.alpha
   p.paths.forEach(el=>el.setAttribute('d',path))
   p.paths[1].setAttribute('stroke-width',band?mix(1.15,.35,band.t):1.15)
   if(!band||band.icons){
      const [x,y]=band?band.at(mid/(2*Math.PI),lift*.5*(1-band.t)):polar(102+lift*.5,mid)
      p.mark.style.left=x/2.8+'%';p.mark.style.top=y/2.8+'%'
      p.mark.style.opacity=clamp((arc-.25)/.125)*p.alpha
      p.mark.style.transform=`translate(-50%,-50%) scale(${1+p.expansion*.11})`
   }
   angle+=arc
 }
}
function shortCash(n){return hidden?'•••':(n<0?'−':'')+yuan(Math.abs(n))}
function centerTarget(s){
 const data=s.data,cat=focusedCategory(s)
 const name=cat?cat.title:data.kind?'本月收入':'本月支出'
 const caption=cat?`${(cat.value*100/data.total).toFixed(1)}% · ${cat.count} 笔`:data.records.length?'共 '+data.records.length+' 笔':'暂无记录'
 s.label.textContent=name;s.count.textContent=caption
 s.label.style.color=cat?'color-mix(in srgb,'+cat.color+' 67%, var(--ink))':''
 s.q('.dialClear').hidden=!cat
 s.display.setAttribute('aria-label',name+'，'+caption+'，查看明细')
 s.display.disabled=!data.records.length
 const price=cat?cat.value:data.total
 s.number.className='dialAmount'+(money(price).length>10?' tiny':money(price).length>8?' long':'')
 return price
}
function writeCash(node,n){
 const str=shortCash(Math.round(n))
 if(node.textContent!==str)node.textContent=str
}
function tweenReport(s,initial=false,justFocus=false){
 cancelAnimationFrame(s.frame)
 const {total,expense,income}=s.data,slices=reportSlices(s.data,s.focus),target=centerTarget(s)
 const start=performance.now(),duration=reduce.matches?0:justFocus?235:initial?420:515
 for(const g of slices)if(!s.parts.has(g.id))s.parts.set(g.id,newSlice(s,g))
 const arcs=Array.from(s.parts.values(),p=>{
    const g=slices.find(a=>a.id===p.id),to=g?g.value/total:0
    return {p,to,w:initial?to:p.weight,k:p.expansion,o:p.alpha,e:+(s.focus===p.id),a:g?s.focus===null||s.focus===p.id?1:.38:0}
 })
 const to=[target,expense,income,income-expense],from=s.reading||to
 const nodes=[s.number,...s.host.querySelectorAll('.reportTotals strong')]
 function tick(now){
   if(!s.host.isConnected)return
   const k=duration?clamp((now-start)/duration):1,t=1-(1-k)**3*(1+1.95*k)
   for(const {p,w,k:prev,o,e,a,to} of arcs){
     p.weight=mix(w,to,t);p.expansion=mix(prev,e,t);p.alpha=mix(o,a,t)
   }
   s.reading=to.map((n,i)=>mix(from[i],n,t))
   nodes.forEach((el,i)=>writeCash(el,s.reading[i]))
   paintDial(s)
   if(k<1)s.frame=requestAnimationFrame(tick)
   else for(const {p,to} of arcs)if(!to){p.group.remove();p.mark.remove();s.parts.delete(p.id)}
 }
 tick(start)
}
function updateRows(s){
 const desired=new Set(s.data.ranking.map(g=>g.id))
 const before=new Map()
 for(const [key,node] of s.meters){
   before.set(key,node.getBoundingClientRect().top)
   node.getAnimations().forEach(a=>a.cancel())
   if(!desired.has(key)){node.remove();s.meters.delete(key)}
 }
 s.ranking.querySelector('.empty')?.remove()
 if(!desired.size){s.ranking.innerHTML=empty(s.kind?'这个月还没有收入':'这个月还没有支出',statsView===ym(today())?btn('add','记一笔','link'):btn('stats/'+ym(today()),'回到本月','link'));return}
 for(const [rank,g] of s.data.ranking.entries()){
    let row=s.meters.get(g.id)
    if(!row){
       row=document.createElement('button');row.className='row rankRow';row.dataset.act='focusCategory/'+g.id
       row.innerHTML=`${obj(g.id)}<span class="rtext"><b>${esc(g.title)} <small></small></b><span class="meter"><span></span></span></span><span class="amt"></span>`
       s.meters.set(g.id,row);s.ranking.append(row)
    }
    const ratio=100*g.value/s.data.total
    row.style.setProperty('--tone',g.color);row.style.order=rank
    row.querySelector('small').textContent=ratio.toFixed(1)+'%'
    row.querySelector('.amt').textContent=shortCash(g.value)
    row.querySelector('.meter span').style.transform=`scaleX(${ratio/100})`
 }
 const moves=[]
 for(const [key,node] of s.meters)if(before.has(key))moves.push([node,(before.get(key)-node.getBoundingClientRect().top)/scale])
 for(const [node,d] of moves)if(Math.abs(d)>1)anim(node,[{transform:`translateY(${d}px)`},{transform:'none'}],380)
}
function trend(s){
 const data=s.trendData
 const totalsByMonth=data.map(d=>d.total),max=Math.max(...totalsByMonth,1)
 s.q('.chartTop small').textContent=statsView.slice(0,4)+'年 · '+(s.kind?'收入':'支出')
 s.host.querySelectorAll('.trendRows button').forEach((el,i)=>{
   const n=totalsByMonth[i]
   el.classList.toggle('active',s.months[i]===statsView)
   const b=el.querySelector('b');b.textContent=monthName(s.months[i]+'-01')
   const bar=el.querySelector('.pillar')
   // The value and month labels occupy the same 56px on every screen.
   bar.style.height=n?`max(6px, calc((100% - 56px) * ${n/max}))`:'3px'
   const parts=reportSlices(data[i],s.focus).slice().sort((a,b)=>a.id-b.id)
   const key=parts.map(g=>g.id+'.'+g.value).join(',')
   if(bar.dataset.parts!==key){
     bar.dataset.parts=key
     bar.querySelector('.barColors')?.remove()
     if(parts.length)bar.insertAdjacentHTML('beforeend','<span class="barColors">'+parts.map(g=>'<i data-act="sectorBar/'+i+'/'+g.id+'" data-sector="'+g.id+'" style="flex:'+g.value+';background:'+g.color+'"></i>').join('')+'</span>')
   }
   el.querySelector('em').textContent=hidden?'••':n===0?'—':n>=1000000?(n/1000000).toFixed(1)+'万':money(n,true)
   el.setAttribute('aria-label',s.months[i]+' '+shortCash(n))
 })
}
function syncReport(s,dir=0,initial=false){
 s.trendData=s.months.map(m=>reportData(m,s.kind))
 s.data=s.trendData[s.months.indexOf(statsView)]
 if(!focusedCategory(s))s.focus=null
 const {income,expense}=s.data
 s.host.dataset.kind=s.kind
 const month=s.q('.rMonth b')
 month.textContent=statsView.slice(0,4)+'年'+monthName(statsView+'-01')
 if(dir)anim(month,[{transform:`translateX(${dir*9}px)`},{transform:'none'}],275)
 s.q('.reportEye').innerHTML=icon(hidden?'EyeOff':'Eye')
 s.q('.reportTotals').style.setProperty('--choice',s.kind)
 s.host.querySelectorAll('.reportTotals button').forEach((b,i)=>{
   b.setAttribute('aria-pressed',String(s.kind===i))
   b.classList.toggle('large',money(Math.abs([expense,income,income-expense][i])).length>=9)
 })
 if(!s.switching)placeScenes(s)
 s.q('.track').style.opacity=s.data.total?'.18':'1'
 if(s.focus==null)updateRows(s)
 showReportRows(s,initial);trend(s);paintSelectedBars(s);s.switching?.measure();tweenReport(s,initial)
}
function setReportFocus(s,key){
 if(s.focus===key)return
 s.focus=key
 if(key===null)updateRows(s)
 showReportRows(s)
 trend(s);paintSelectedBars(s);s.switching?.measure()
 tweenReport(s,false,true)
}
function reportAction(op,i,segment){
 const s=report
 if(!s||tab!==2)return
 if(op==='chart')return switchReport(s,i)
 if(op==='focusCategory')return setReportFocus(s,i)
 if(op==='sectorBar'){
    if(Number.isFinite(segment)&&s.mode){
      if(s.months[i]!==statsView)reportMonth(s.months[i])
      setReportFocus(s,s.focus===segment?null:segment)
    }
    return
 }
 if(op==='column')reportMonth(s.months[i])
 if(op==='clearFocus')setReportFocus(s,null)
 if(op==='reportKind'){
    if(i===2){
       const a=forMonth(statsView).filter(r=>r.t!==2)
       show('results',monthName(statsView+'-01')+'收支明细',a.length?list(a):empty('这个月还没有收支'));return
    }
    s.kind=i;s.focus=null;syncReport(s)
 }
 if(op==='focusDetails'){
    const g=focusedCategory(s)
    if(g&&!g.other)breakdown(g.id,s.kind)
    else show('results',g?'其余分类':s.label.textContent,list(g?s.data.records.filter(r=>g.other.includes(r.c)):s.data.records))
 }
}
function setupDial(s){
 const trendRow=s.q('.trendRows')
 let moving=null
 trendRow.onpointerdown=e=>{
   if(e.button||!e.isPrimary)return
   moving={id:e.pointerId,x:e.clientX,moved:false}
 }
 trendRow.onpointermove=e=>{
   if(!moving||e.pointerId!==moving.id)return
   if(!moving.moved&&Math.abs(e.clientX-moving.x)<6)return
   moving.moved=true
   trendRow.setPointerCapture(e.pointerId)
   const r=trendRow.getBoundingClientRect()
   reportMonth(s.months[Math.min(5,Math.floor(6*clamp((e.clientX-r.left)/r.width)))])
 }
 trendRow.onpointerup=trendRow.onpointercancel=()=>{
   if(moving?.moved)swallow=performance.now()+140
   moving=null
 }
 let touch=null
 function sectorAt(e){
   const box=s.ring.getBoundingClientRect()
   const x=(e.clientX-box.x)/box.width*280-140,y=(e.clientY-box.y)/box.height*280-140
   const angle=(Math.atan2(x,-y)+2*Math.PI)%(2*Math.PI)
   const part=[...s.parts.values()].find(p=>p.from<=angle&&angle<p.to&&reportSlices(s.data,s.focus).some(a=>a.id===p.id))
   return {radius:Math.hypot(x,y),id:part?.id}
 }
 s.host.addEventListener('pointerdown',e=>{
   if(!e.isPrimary||e.button||e.target.closest('button,.trendRows'))return
   const {radius,id}=sectorAt(e)
   if(s.switching)return
   const dial=!s.mode&&radius>=70&&radius<=140&&id!=null
   touch={x:e.clientX,y:e.clientY,dial,original:s.focus,moved:false}
   if(dial){s.host.setPointerCapture(e.pointerId);setReportFocus(s,id)}
 })
 s.host.addEventListener('pointermove',e=>{
    if(!touch)return
    const dx=e.clientX-touch.x,dy=e.clientY-touch.y
    if(!touch.moved&&Math.max(Math.abs(dx),Math.abs(dy))<6)return
    if(touch.dial){
       const a=sectorAt(e);if(a.radius>48&&a.id!=null)setReportFocus(s,a.id)
    }else if(!touch.moved&&Math.abs(dx)>1.3*Math.abs(dy))s.host.setPointerCapture(e.pointerId)
    touch.moved=true
 })
 s.host.addEventListener('pointercancel',()=>{if(touch?.dial)setReportFocus(s,touch.original);touch=null})
 s.host.addEventListener('pointerup',e=>{
    if(!touch)return
    const dx=e.clientX-touch.x,dy=e.clientY-touch.y
    if(touch.dial){
       if(!touch.moved&&s.focus===touch.original)setReportFocus(s,null)
    }else if(Math.abs(dx)/scale>45&&Math.abs(dx)>Math.abs(dy)*1.4)change(dx>0?-1:1)
    touch=null
 })
}
