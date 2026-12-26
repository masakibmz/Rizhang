let pickerPanel=null
function dismissPicker(){
 if(!pickerPanel)return
 const {layer,under,prior}=pickerPanel;pickerPanel=null
 under.inert=false
 layer.style.pointerEvents='none'
 leaveSurface(layer,layer.firstElementChild,()=>layer.remove())
 if(prior?.isConnected&&prior.tagName==='BUTTON')prior.focus({preventScroll:true})
}
function panelPicker(title,draw,ok='',back=null){
 const prev=pickerPanel
 let handle
 if(!prev){
   const layer=document.createElement('div'),under=overlay.hidden?$('#app'):overlay
   layer.className='controlShade'
   pickerPanel={layer,under,prior:document.activeElement}
   screenEl.append(layer);under.inert=true
 }
 const {layer}=pickerPanel
 const from=panelHeight(layer.firstElementChild)
 layer.innerHTML=`<section class="controlPanel" role="dialog" aria-modal="true" aria-label="${title}"><div class="grip"></div><div class="controlHead">${btn('cancel',icon(back?'ChevronLeft':'X'),'round',back?'返回':'取消')}<h2>${title}</h2>${ok?btn('ok',ok,'link'):''}</div><div class="controlBody"></div></section>`
 const card=layer.firstElementChild,body=card.lastElementChild
 body.renderAgain=(animate=true)=>{
    const h=animate?panelHeight(card):0
    handle=draw(body)
    settleHeight(card,h)
    return body
 }
 body.renderAgain(false)
 layer.onclick=e=>{
   e.stopPropagation()
   const act=e.target.closest('button')?.dataset.act
   if(e.target===layer)return dismissPicker()
   if(act==='cancel')return back?back():dismissPicker()
   if(act)handle?.(act)
 }
 let start
 card.onpointerdown=e=>{
   if(e.target.closest('button')||!e.target.closest('.controlHead,.grip'))return
   card.setPointerCapture(e.pointerId);start=e.clientY
 }
 card.onpointermove=e=>{if(start!=null)card.style.transform=`translateY(${Math.max(0,e.clientY-start)/scale}px)`}
 card.onpointerup=card.onpointercancel=e=>{
    if(start==null)return
    const d=(e.clientY-start)/scale
    start=null
    card.style.transform=''
   if(d>82){card.style.transform=`translateY(${d}px)`;dismissPicker()}
    else anim(card,[{transform:`translateY(${Math.max(0,d)}px)`},{transform:'none'}],200)
 }
 openSurface(layer,card,from,!!prev&&!back)
 card.querySelector('button').focus({preventScroll:true})
}
function chooseDate(){
 let value=draft.s,month=ym(value)+'-01',overview=false
 panelPicker('选择日期',box=>{
   const n=date(month),y=n.getFullYear(),first=(n.getDay()+6)%7,last=date(shift(prevMonth(month,1),-1)).getDate()
   const head=`<div class="dateNav">${btn('overview',y+'年'+(overview?'':monthName(month))+icon(overview?'ChevronDown':'ChevronRight'))}<span>${btn('prev',icon('ChevronLeft'),'','上'+(overview?'一年':'个月'))}${btn('next',icon('ChevronRight'),'','下'+(overview?'一年':'个月'))}</span></div>`
   let grid=''
   if(overview)grid='<div class="pick">'+Array.from({length:12},(_,i)=>btn('month/'+pad(i+1),i+1+' 月',n.getMonth()===i?'primary':'')).join('')+'</div>'
   else{
     const count=7*Math.ceil((last+first)/7)
     grid='<div class="week">'+[...week.slice(1),week[0]].map(w=>`<span>${w}</span>`).join('')+'</div><div class="dateGrid">'+Array.from({length:count},(_,i)=>{
         const d=shift(month,i-first)
         return btn('day/'+d,Number(d.slice(-2)),(d===value?'active ':d===today()?'now ':'')+(ym(d)!==ym(month)?'dim':''),full(d))
     }).join('')+'</div>'
   }
   box.innerHTML=`<div class="calendarPlate">${head}${grid}</div><div class="shortcutRow">${['今天','昨天','前天'].map((label,i)=>btn('day/'+shift(today(),-i),label,shift(today(),-i)===value?'on':'')).join('')}</div>`
   return action=>{
      const [op,arg]=action.split('/')
      if(op==='ok'){draft.s=value;dismissPicker();drawEditor(true);return}
      if(op==='overview')overview=!overview
      if(op==='month'){month=y+'-'+arg+'-01';overview=false}
      if(op==='prev'||op==='next'){
        const next=prevMonth(month,(op==='prev'?-1:1)*(overview?12:1))
        if(+next.slice(0,4)>=1900&&+next.slice(0,4)<=2099)month=next
      }
      if(op==='day'){value=arg;month=ym(value)+'-01';overview=false}
      box.renderAgain()
      if(op!=='day')revealPane(box.querySelector('.dateGrid,.pick'),op==='prev'?-14:14)
      else anim(box.querySelector('.dateGrid .active'),[{transform:'scale(.8)'},{transform:'none'}],210)
   }
 },'完成')
}
function chooseTime(){
 let value=draft.h
 panelPicker('选择时间',box=>{
    const stride=44
    const wheel=(side,n)=>`<div class="timeWheel" role="spinbutton" tabindex="0" aria-label="${side?'分钟':'小时'}" aria-valuemin="0" aria-valuemax="${n-1}">${Array.from({length:n},(_,i)=>`<div>${pad(i)}</div>`).join('')}</div>`
    box.innerHTML=`<div class="roller">${wheel(0,24)}<b>:</b>${wheel(1,60)}</div><div class="shortcutRow">${btn('now',icon('Clock')+'现在')}</div>`
    const wheels=Array.from(box.querySelectorAll('.timeWheel'))
    const read=w=>Math.min(w.children.length-1,Math.max(0,Math.round(w.scrollTop/stride)))
    const scroll=(w,num)=>w.scrollTo({top:num*stride,behavior:reduce.matches?'auto':'smooth'})
    wheels.forEach((w,i)=>{
       w.scrollTop=+value.split(':')[i]*stride
       let old,held=null
       function highlight(){
          const ix=read(w)
          if(old!==ix){w.children[old]?.classList.remove('selected');w.children[ix].classList.add('selected');old=ix;w.setAttribute('aria-valuenow',ix)}
       }
       highlight();w.onscroll=highlight
       w.onkeydown=e=>{if(['ArrowUp','ArrowDown'].includes(e.key)){e.preventDefault();scroll(w,read(w)+(e.key==='ArrowUp'?-1:1))}}
       w.onpointerdown=e=>{
          if(e.pointerType==='touch')return
          held={y:e.clientY,top:w.scrollTop};w.style.scrollSnapType='none';w.setPointerCapture(e.pointerId)
       }
       w.onpointermove=e=>{if(held)w.scrollTop=held.top+(held.y-e.clientY)/scale}
       const atPos=e=>Math.round((w.scrollTop+(e.clientY-w.getBoundingClientRect().top)/scale-110)/stride)
       w.onpointerup=w.onpointercancel=e=>{
          if(!held)return
          const target=Math.abs(e.clientY-held.y)<5?atPos(e):read(w)
          held=null;w.style.scrollSnapType='';scroll(w,target)
       }
       w.onclick=e=>{if(e.pointerType==='touch'||!e.pointerType)scroll(w,atPos(e))}
    })
    return op=>{
       if(op==='now'){value=currentTime();box.renderAgain()}
       if(op==='ok'){draft.h=wheels.map(w=>pad(read(w))).join(':');dismissPicker();drawEditor(true)}
    }
 },'完成')
}
