const hero=document.querySelector('#summary')
let journal=[],cursor=0,featured='',scope='',wheel=null
function recap(a){
 const [out,inc]=totals(a),stampKey=tab===1?monthView:active
 const filtered=tab===0&&filter>=0
 const effective=filtered?a.filter(r=>entryKind(r)===filter):a
 const latest=effective.find(r=>r.t!==2)||effective[0]
 const key=stampKey+'-'+(latest?.id||'')
 if(scope!==key||!effective.some(r=>r.id===featured))featured=latest?.id||''
 scope=key
 const subtitle=tab===1?'本月':active===today()?'今日':'当日'
 const summary=`<div class="recap ${money(out).length+money(inc).length>12?'stacked':''}"><span>${subtitle}支出 <b class="expense">${yuan(out)}</b></span><i></i><span>收入 <b class="income">${yuan(inc)}</b></span>${btn('hide',icon(hidden?'EyeOff':'Eye'),'peek',hidden?'显示金额':'隐藏金额')}</div>`
 const same=wheel&&wheel.mask===hidden&&wheel.books===books&&wheel.tab===tab&&journal.length===effective.length&&journal.every((r,i)=>r===effective[i])
 if(same){selectInWheel(featured,false);return}
 wheel?.stop();wheel=null
 journal=effective
 if(!journal.length){
    const message=filtered?'没有符合条件的账单':tab===1?'本月暂无账单':'当天暂无账单'
    const action=filtered?btn('filter/-1','清除筛选','startEntry'):btn('add',icon('Plus')+'记一笔','startEntry')
    hero.innerHTML=`<div class="emptyReel">${icon('ReceiptText')}<b>${message}</b>${action}</div>`+summary
    return
 }
 cursor=Math.max(0,journal.findIndex(r=>r.id===featured))
 hero.innerHTML=`<div id="reel" role="group" aria-label="上下滑动切换账单">
    <div class="reelItems"></div></div>${summary}`
 wheel=makeReel($('#reel'),journal,cursor)
}
function selectInWheel(id,animate=true){
 if(!wheel||tab>1)return
 const i=journal.findIndex(r=>r.id===id)
 if(i!==-1)wheel.select(i,animate)
}
function linkRow(keepVisible=false){
 if(tab!==0)return
 let activeRow
 for(const b of dayEl.querySelectorAll('.timeline .row')){
    const current=b.dataset.act==='detail/'+featured
    b.classList.toggle('linked',current)
    if(current){activeRow=b;b.setAttribute('aria-current','true')}
    else b.removeAttribute('aria-current')
 }
 if(!keepVisible||!activeRow)return
 const row=activeRow.getBoundingClientRect(),bounds=dayEl.getBoundingClientRect()
 const bottom=$('.bottom').getBoundingClientRect().top-10
 let delta=0
 if(row.top<bounds.top)delta=(row.top-bounds.top)/scale-44
 if(row.bottom>bottom)delta=(row.bottom-bottom)/scale+3
 if(delta)dayEl.scrollBy({top:delta,behavior:reduce.matches?'instant':'smooth'})
}
const seal=`<svg viewBox="0 0 46 23" fill="none" stroke="currentColor" stroke-width="1.3" stroke-linecap="round" aria-hidden="true">
 <path d="M2 18.5H44 M9 21.5H37 M14 18a9 9 0 0118 0Z" fill="currentColor"/>
 ${Array.from({length:13},(_,k)=>`<path transform="rotate(${k*15-90} 23 18)" d="M23 6V${k%2?3.2:1}"/>`).join('')}</svg>`
function printRow(r,number,total){
 const node=document.createElement('button')
 node.className='reelRow '+cashClass(r.t);node.type='button'
 const title=itemTitle(r),name=r.t===2?accounts[r.a]+' → '+accounts[r.b]:accounts[r.a]
 const price=money(r.n)
 const [whole,frac]=price.split('.')
 const time=r.h
 node.setAttribute('aria-label',`${title}，${types[entryKind(r)]} ${yuan(r.n)}，${name}，${time}`)
 const no=String(number+1).padStart(2,'0'),length=String(total).padStart(2,'0')
 const shortDate=tab===1?dayName(r.s)+' · '+time:time
 node.style.setProperty('--priceRatio',price.length>10?'.61':price.length>8?'.73':price.length>6?'.87':'1')
 node.innerHTML=`<span class="checkLeaf" aria-hidden="true"><span class="linen">
   <span class="receiptTop"><span class="imprint">${seal}<b>半枚</b></span><span class="checkNo">${no} <i>/</i> ${length}</span></span>
   <span class="receiptBase"><span class="paidWith">${r.t===2?'':logoFor(issuerLogo(books[r.a]))}<span>${esc(name)}</span></span><time>${shortDate}</time></span>
   </span></span>
   <span class="reelName">${recordIcon(r)}<b>${esc(title)}</b></span>
 <span class="price ${price.length>10?'extra':price.length>8?'long':price.length>6?'medium':''}">${hidden?'':`<i>${sign(r)}¥</i>`}${whole}${frac?`<small>.${frac}</small>`:''}</span>`
 return node
}
function makeReel(root,items,initial){
 const chamber=root.querySelector('.reelItems'),n=items.length,nodes=new Map(),loop=n>=3
 let position=initial,destination=initial,raf=0,gesture=null,blockUntil=0,stopAt=0,delta=0
 const wrap=i=>((i%n)+n)%n
 const bound=v=>loop?v:Math.max(0,Math.min(n-1,v))
 const nearest=(i,p)=>loop?i+Math.round((p-i)/n)*n:i
 const motion=()=>root.clientHeight*.408
 function paint(pos){
    position=pos
    const k=Math.round(pos),index=wrap(bound(k)),step=motion()
    if(featured!==items[index].id){
       cursor=index;featured=items[index].id
       linkRow()
    }
    for(const [key,el] of nodes)if(Math.abs(pos-key)>1.48){
       nodes.delete(key);el.remove()
    }
    for(let slot=k-1;slot<=k+1;slot++){
       if(!loop&&(slot<0||slot>=n))continue
       const dist=slot-pos,abs=Math.abs(dist)
       if(abs>1.46)continue
       let el=nodes.get(slot)
       if(!el){
          el=printRow(items[wrap(slot)],wrap(slot),n);nodes.set(slot,el)
          el.dataset.index=slot;chamber.append(el)
       }
       const q=clamp(abs),curve=q*q*(3-2*q),selected=slot===k
       el.classList.toggle('feature',selected)
       el.tabIndex=selected?0:-1
       el.setAttribute('aria-current',String(selected))
       el.style.transform=`translate3d(0,${Math.round(step*dist*2)/2}px,0)`
       el.style.opacity=(1-curve*.36)*clamp((1.26-abs)/.26)
       el.style.zIndex=selected?'2':'1'
       el.style.setProperty('--progress',curve)
       el.style.setProperty('--paper',clamp(1-(abs-.12)*1.85))
       el.style.setProperty('--tilt',(dist*(1-curve)*-38)+'deg')
    }
 }
 function stop(){cancelAnimationFrame(raf);raf=0;gesture=null}
 function settle(value,fast=false,ensureVisible=true){
   const from=position,goal=bound(Math.round(value))
   cancelAnimationFrame(raf);destination=goal
   const time=performance.now(),d=Math.abs(goal-from)
   const duration=reduce.matches||fast||d<.001?0:Math.min(580,250+d*90)
   const keepFocus=root.contains(document.activeElement)
   function tick(now){
      if(!root.isConnected)return
      const t=duration?clamp((now-time)/duration):1
      const eased=1-(1-t)**3*(1+.8*t)
      paint(from+(goal-from)*eased)
      if(t<1)raf=requestAnimationFrame(tick)
      else{
        raf=0
        if(keepFocus&&root.contains(document.activeElement))root.querySelector('.feature')?.focus({preventScroll:true})
        if(ensureVisible)linkRow(true)
      }
   }
   tick(time)
 }
 root.onpointerdown=e=>{
   if(e.button||!e.isPrimary||morph||n<2)return
   stop()
   gesture={id:e.pointerId,at:position,y:e.clientY,x:e.clientX,last:e.clientY,time:e.timeStamp,v:0,moved:false}
 }
 root.onpointermove=e=>{
   const g=gesture
   if(!g||g.id!==e.pointerId)return
   const dy=(g.y-e.clientY)/scale
   if(!g.moved&&Math.abs(dy)<5)return
   if(!g.moved)root.setPointerCapture(e.pointerId)
   g.moved=true
   const velocity=(g.last-e.clientY)/scale/Math.max(8,e.timeStamp-g.time)
   g.v=g.v*.58+velocity*.42;g.time=e.timeStamp;g.last=e.clientY
   const raw=g.at+dy/motion(),end=bound(raw)
   paint(end+Math.tanh(raw-end)*.18)
 }
 root.onpointerup=root.onpointercancel=e=>{
   const g=gesture
   if(!g||g.id!==e.pointerId)return
   gesture=null
   if(g.moved||e.type==='pointercancel'){
     blockUntil=performance.now()+180
     const speed=e.timeStamp-g.time<90?g.v:0
     settle(e.type==='pointercancel'?g.at:position+Math.max(-2.6,Math.min(2.6,speed*91/motion())))
   }
 }
 root.addEventListener('wheel',e=>{
   if(e.ctrlKey||n<2||!e.deltaY||morph)return
   e.preventDefault()
   const now=performance.now()
   if(now<stopAt)return
   delta+=e.deltaY*(e.deltaMode?16:1)
   if(Math.abs(delta)<12)return
   stopAt=now+175;settle(destination+Math.sign(delta));delta=0
 },{passive:false})
 root.onclick=e=>{
    if(morph||performance.now()<blockUntil)return
    const b=e.target.closest('.reelRow')
    if(!b)return
    const target=+b.dataset.index
    if(target===Math.round(position)){settle(target,false,false);detail(items[wrap(target)].id)}
    else settle(target)
 }
 root.onkeydown=e=>{
   if(!['ArrowUp','ArrowDown','Home','End'].includes(e.key))return
   e.stopPropagation();e.preventDefault()
   settle(e.key==='Home'?nearest(0,position):e.key==='End'?nearest(n-1,position):destination+(e.key==='ArrowUp'?-1:1))
 }
 const observer=new ResizeObserver(()=>{if(root.isConnected&&root.clientHeight)paint(position)})
 observer.observe(root)
 paint(position)
 return {mask:hidden,books,tab,stop(){stop();observer.disconnect()},select(id,animate){
    const target=nearest(id,position)
    if(Math.abs(target-position)>6)position=target-Math.sign(target-position)*3
    settle(target,!animate,false)
 }}
}
