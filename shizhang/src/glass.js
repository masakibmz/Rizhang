import {bridge,glass} from './data'

// 真机以 UIGlassEffect 为准。DOM 保留焦点、触摸和辅助功能，UIKit 负责浮层外观。
// Only the frontmost layer contributes controls. A complete frame replaces the last one.
export function installGlass(app){
  if(!bridge||!glass)return
  document.body.classList.add('native-body')
  const vp=window.visualViewport
  let raf=0,until=0,last='',down=null,closed=false
  const reduce=matchMedia('(prefers-reduced-motion: reduce)')
  const top=()=>[...app.querySelectorAll('.mask,.entry')].at(-1)||app
  const px=v=>Math.round(v*2)/2
  const bounds=(el,base)=>{
    const b=el.getBoundingClientRect()
    return {x:px(b.left-(base?.left??vp?.offsetLeft??0)),y:px(b.top-(base?.top??vp?.offsetTop??0)),w:px(b.width),h:px(b.height)}
  }
  function measure(){
    raf=0
    if(closed)return
    if(preparing)return
    const front=top(),sheet=front.classList.contains('mask')
    const dark=app.classList.contains('dark')
    const realHeight=vp?.height||innerHeight
    const width=vp?.width||innerWidth
    const items=[]
    const isHome=front===app&&!!app.querySelector('.home')
    const covered=app.querySelector('.drawer')?.getBoundingClientRect().top??Infinity
    const panel=sheet?front.querySelector('.modalbody'):null
    const body=panel?{...bounds(panel),r:26}:undefined
    const anchors=[...front.querySelectorAll('[data-glass]')]
    if(front!==app)anchors.push(...app.querySelectorAll(':scope > .toast,:scope > .working'))
    for(const el of anchors){
      const kind=el.dataset.glass
      const b=el.getBoundingClientRect(),frame=bounds(el)
      if(!b.width||!b.height||frame.y+b.height<=0||frame.y>=realHeight||frame.x>=width||frame.x+b.width<=0)continue
      if(el.closest('.heroHead')&&b.bottom>covered)continue
      if(el.closest('.modalbody')&&(frame.y<body.y||frame.y+frame.h>body.y+body.h))continue
      const nav=kind==='nav', multi=nav||kind==='segment'
      const parts=multi?[...el.querySelectorAll(':scope > button')]:[el]
      const selected=multi?parts.findIndex(p=>p.matches('.selected,.active')):-1
      const pressed=down?parts.findIndex(p=>p.contains(down)):-1
      const white=!!el.closest('.heroHead,.entryTop')||kind==='add'
      const group=el.closest('.navWrap')?0:el.closest('.modalbody')?2:kind==='toast'?3:1
      items.push({...frame,r:Math.min(b.width/2,b.height/2,parseFloat(getComputedStyle(el).borderTopLeftRadius)||99),
        group,selected,pressed,white,nav,orange:kind==='add',reduce:reduce.matches,
        items:parts.map((p,i)=>({...bounds(p,b),
          label:p.textContent.trim()||p.getAttribute('aria-label')||'',
          symbol:nav?['list.bullet.rectangle','calendar','chart.bar','wallet.bifold'][i]:(p.dataset.symbol||''),
          size:nav?19:kind==='add'?27:Number(p.dataset.size)||parseFloat(getComputedStyle(p).fontSize)||15,
          title:kind==='title'}))})
    }
    const next={op:'view',controls:items,width,dark,panel:body,light:dark||!!app.querySelector('.page1')||front.classList.contains('entry')||(isHome&&covered>90)||sheet}
    const key=JSON.stringify(next)
    if(key!==last){
      last=key
      bridge(next).catch(()=>{if(!closed)last=''})
    }
    if(performance.now()<until)schedule()
  }
  function schedule(){
    if(!raf&&!closed)raf=requestAnimationFrame(measure)
  }
  function follow(ms=360){until=Math.max(until,performance.now()+ms);schedule()}
  const viewport=()=>{
    const bottom=Math.max(0,innerHeight-(vp?.height??innerHeight)-(vp?.offsetTop??0))
    const value=px(bottom)+'px'
    if(app.style.getPropertyValue('--keyboard')!==value)app.style.setProperty('--keyboard',value)
    follow(300)
  }
  const seen=new Set()
  const resize=new ResizeObserver(schedule)
  let front,preparing=false,hasPanel=false
  const reconcile=()=>{
    const active=top()
    if(active!==front){
      if(front&&front!==app)front.classList.remove('front')
      front=active
      if(front!==app)front.classList.add('front')
      if(front.classList.contains('mask')&&!hasPanel&&!preparing){
        preparing=true
        bridge({op:'prepareSheet'}).catch(()=>{}).finally(()=>{
          if(closed)return
          preparing=false
          hasPanel=top().classList.contains('mask')
          app.classList.toggle('sheet-open',hasPanel)
          follow()
        })
      }else if(!front.classList.contains('mask'))hasPanel=false
      follow()
    }
    app.classList.toggle('sheet-open',hasPanel)
    const targets=new Set(app.querySelectorAll('[data-glass],.modalbody,.modal,.app,.entry,.drawer'))
    for(const node of seen)if(!targets.has(node)){resize.unobserve(node);seen.delete(node)}
    for(const node of targets)if(!seen.has(node)){resize.observe(node);seen.add(node)}
    schedule()
  }
  const observer=new MutationObserver(reconcile)
  observer.observe(app,{childList:true,attributes:true,attributeFilter:['class','hidden','data-glass','data-symbol'],subtree:true,characterData:true})
  const eventHandlers=[]
  function listen(el,events,handler){
    if(!el)return
    for(const e of events.split(' ')){
      el.addEventListener(e,handler,{passive:true,capture:true})
      eventHandlers.push(()=>el.removeEventListener(e,handler,true))
    }
  }
  listen(document,'pointerdown',e=>{down=e.target; schedule()})
  listen(document,'pointerup pointercancel lostpointercapture',()=>{down=null;schedule()})
  listen(document,'scroll',schedule)
  listen(document,'focusin focusout animationstart transitionrun',()=>follow(410))
  listen(window,'pageshow resize orientationchange',viewport)
  listen(vp,'resize scroll',viewport)
  listen(document,'visibilitychange',()=>{down=null;last='';viewport()})
  window.refreshGlass=()=>{last='';viewport()}
  reconcile();viewport();measure()
  return ()=>{closed=true;observer.disconnect();resize.disconnect();cancelAnimationFrame(raf);eventHandlers.forEach(f=>f());delete window.refreshGlass}
}
