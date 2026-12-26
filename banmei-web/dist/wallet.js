const pocketKey='banmei.wallet.order'
function walletOrder(){
 try{
   const order=JSON.parse(localStorage.getItem(pocketKey))
   if(Array.isArray(order)&&order.every(Number.isInteger))return [...new Set([...order, ...books.keys()])].filter(i=>i>=0&&i<books.length)
 }catch{}
 return [0,1,3,2,...Array.from(books.keys()).slice(4)]
}
const radio=`<svg class="contact" viewBox="0 0 28 28" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round">${[0,1,2,3].map(j=>`<path d="M${5+j*4} ${10-j*2.5} q${2.55+j*1.55} ${4+j*2.5} 0 ${8+j*5}"/>`).join('')}</svg>`
// Every pass has an individual engraved pattern drawn in card coordinates.
function passArt(a){
 if(a===4)a=1
 if(a===5)a=0
 const silk=(paths,ink,width,opacity)=>`<g fill="none" stroke="${ink}" stroke-width="${width}" opacity="${opacity}">${paths.map(d=>`<path d="${d}"/>`).join('')}</g>`
 const seq=(n,f)=>Array.from({length:n},(_,i)=>f(i))
 let art=''
 if(a===0){
    art=`<path d="M75 230 Q175 200 242 65 T410 25 L430 270Z" fill="#77f6be" opacity=".25"/><circle cx="340" cy="172" r="98" fill="#64f6b0" opacity=".27"/>`+silk(seq(42,i=>`M${65+i*6} 260 C${223+i*4} ${188-i*2} ${178+i} ${40+i*4} ${310+i*6} -25`),'#c5ffe5',.75,.32)
 }else if(a===1){
    art=`<path d="M90 240L239 -20H328L160 260" fill="#78e8ff" opacity=".18"/><path d="M155 240 L329 -20H435L280 260" fill="#0251ec" opacity=".39"/><path d="M0 197L410 47V99L50 245" fill="#80cfff" opacity=".28"/>`+silk(seq(26,i=>`M${110+i*5} 230 Q${326+i*3} 100 ${241+i*5} -42`),'#b3e9ff',.8,.36)
 }else if(a===3){
    art=`<circle cx="277" cy="105" r="82" fill="#ffed97" opacity=".55"/><path d="M0 158Q110 44 198 130T430 72V245H0Z" fill="#ec402a" opacity=".4"/>`+silk(seq(44,i=>`M${29+i*5} -62 Q${108+i*4} ${170-i} 420 ${40+i*5}`),'#fff4c8',.85,.37)
 }else{
    art=`<defs><linearGradient id="foil" x1="0" x2=".9" y1="0" y2="1"><stop stop-color="#c38732"/><stop offset=".34" stop-color="#fff0a3"/><stop offset=".69" stop-color="#ebbb59"/><stop offset="1" stop-color="#b77e39"/></linearGradient><linearGradient id="banknight" x2=".4" y2="1"><stop stop-color="#384057"/><stop offset="1" stop-color="#11121e"/></linearGradient></defs>
    <circle cx="286" cy="107" r="45" fill="url(#foil)"/><circle cx="286" cy="107" r="41.5" fill="none" stroke="#af7119" stroke-width=".9" opacity=".65"/>
    <g stroke="#373025" stroke-linecap="round" stroke-width="5"><path d="M278 91v9m16-9v9"/></g>
    <path d="M0 166 C115 56 191 167 262 122 S347 88 400 112V250H0" fill="url(#banknight)"/>
    ${silk(seq(30,i=>`M0 ${166+i*2} C115 ${56+i*2} 191 ${167+i} 262 ${122+i*2.6} S347 ${88+i*2} 400 ${112+i*2.1}`),'url(#foil)',.7,.58)}
    <path d="M0 92 C135 176 198 50 320 167 Q360 202 400 151 V250H0" fill="#191d2a"/>
    ${silk(seq(32,i=>`M0 ${92+i*2} C135 ${176+i*2} 198 ${50+i*4} 320 ${167+i*2.3} Q360 ${202+i*2} 400 ${151+i*2}`),'url(#foil)',.65,.61)}
    ${silk(seq(24,i=>`M${88+i*6} 235 C${242+i*3} ${136+i*3} 227 ${286-i*4} 410 ${114+i*2.3}`),'url(#foil)',.87,.86)}
    ${silk(seq(17,i=>`M${154+i*4} -5 Q${194+i*4} ${70-i*2} 384 ${-42+i*4}`),'#ccccdf',.6,.19)}`
 }
 return `<svg class="passArt" viewBox="0 0 376 234" preserveAspectRatio="none" aria-hidden="true">${art}</svg>`
}
const chip=`<svg viewBox="0 0 41 31" class="chip" aria-hidden="true"><defs><linearGradient id="goldChip" x2="1" y2=".55"><stop stop-color="#ffdc80"/><stop offset=".48" stop-color="#ffefba"/><stop offset=".94" stop-color="#cf9a44"/></linearGradient></defs><rect fill="url(#goldChip)" x=".5" y=".5" width="40" height="30" rx="6"/><path d="M12 0v8l-3 3H0m28-11v8l3 3h10M12 31v-8l-3-3H0m28 11v-8l3-3h10M12 8h16M12 23h16M9 11v9m22-9v9" stroke="#69421e" fill="none" opacity=".6" stroke-width=".8"/></svg>`
// Prepare the deck offscreen once. The report and wallet own separate page
// nodes, so switching a tab never tears down the card images or colors.
let walletCache=null
const badgeCache=new Map()
function prepareBadge(card,a,id){
 const logo=card.querySelector('.official img')
 if(!logo)return
 const cached=badgeCache.get(id)
 if(cached?.src===logo.src&&cached.naturalWidth){
    logo.replaceWith(cached)
    colorPass(card,a)
    return
 }
 badgeCache.set(id,logo)
 logo.decoding='sync'
 logo.fetchPriority='high'
 function finish(){
   if(!card.contains(logo))return
   if(!logo.naturalWidth){
     badgeCache.delete(id)
     logo.parentElement.outerHTML='<span class="walletBadge">'+icon(accountTypes[a.type][1])+'</span>'
     return
   }
   colorPass(card,a)
 }
 if(logo.complete&&logo.naturalWidth){finish();return}
 return logo.decode().then(finish,finish)
}
function walletView(visible){
 if(visible)prepareBankMarks()
 const panel=$('#walletPage')
 panel.setAttribute('aria-hidden',String(!visible));panel.inert=!visible
 if(!walletCache||walletCache.books!==books||walletCache.rows!==rows||walletCache.hidden!==hidden){
   walletCache?.dispose()
   const next=walletCache=drawWallet(panel)
   next.ready=!next.waiting.length
   panel.classList.toggle('prepared',next.ready)
   next.loaded=Promise.all(next.waiting).then(()=>{
     next.ready=true
     if(walletCache===next)panel.classList.add('prepared')
   })
 }
 if(visible)walletCache.restore()
 return walletCache
}
function drawWallet(panel){
 const order=walletOrder(),data=accounts.map((name,i)=>({name,rs:accountRows(i),balance:accountBalanceCents(i)}))
 function summary(){
   const groups=[{total:0,count:0,missing:0},{total:0,count:0,missing:0}]
   data.forEach(({balance},i)=>{
     const group=groups[isCredit(books[i].type)?1:0]
     group.count++
     if(pendingBalance(i))group.missing++
     else group.total+=balance
   })
   return groups.map(({total,count,missing},i)=>{
     const known=count>missing
     const value=known?(hidden?'¥ ••••':yuan(total)):count?'未填写':'—'
     const note=count?count+' 个账户'+(known&&missing?' · '+missing+' 个未填写':''):'暂无账户'
     const title=i?'可用信用额度'+(count?btn('repay','还款','link'):''):btn('hide','余额合计'+icon(hidden?'EyeOff':'Eye'),'eyebtn',hidden?'显示余额和额度':'隐藏余额和额度')
     return `<section class="walletStat"><div>${title}</div><strong class="${known?'':'unset'}" style="--digits:${value.length}">${value}</strong><small>${note}</small></section>`
   }).join('')
 }
 panel.innerHTML=`<div class="pocket">
 <div class="worth"><div class="walletTotals">${summary()}</div>
 <div class="walletActions"><h2>我的账户</h2>${btn('newAccount',icon('Plus')+'新建账户','newWallet')}</div></div>
 <div class="passDetails"></div>
 ${order.map(i=>`<button type="button" class="pass pass${books[i].paint}" aria-label="${esc(data[i].name)}，${data[i].rs.length} 笔流水" aria-expanded="false" data-card="${i}">
 ${passBody(books[i],'wallet'+i,data[i].balance,data[i].rs.length)}</button>`).join('')}
 <div class="footNote">长按卡片调整顺序</div></div>`
 const deck=panel.querySelector('.pocket'),worth=deck.querySelector('.worth'),detailArea=deck.querySelector('.passDetails'),foot=deck.querySelector('.footNote')
 const cards=Array.from(deck.querySelectorAll('.pass')).sort((a,b)=>a.dataset.card-b.dataset.card)
 const waiting=cards.map((el,i)=>prepareBadge(el,books[i],i)).filter(Boolean)
 const pos=cards.map(()=>({y:0,tilt:0,s:1}))
 let height,size,step,start,available,selected=-1,dest=0,q=0,v=0,raf=null,stamp=0,held=null,sort=false,timer,drag=false,preventClick=false
 const center=(a)=>start+order.indexOf(a)*step
 const limit=(a,lo,hi)=>Math.max(lo,Math.min(hi,a))
 function measure(){
   height=panel.clientHeight;size=cards[0].offsetHeight
   available=height-$('.bottom').offsetHeight-parseFloat(getComputedStyle($('.bottom')).bottom)-11
   start=worth.offsetHeight
   step=limit((available-size-start-32)/Math.max(1,order.length-1),56,81)
   const tail=(order.length-1)*step
   const extra=Math.max(0,start+tail+size+34-available)
   deck.style.height=(height+extra)+'px'
   deck.style.bottom='auto'
   deck.style.setProperty('--head',Math.min(66,step)+'px')
   detailArea.style.top=(size+23+panel.scrollTop)+'px'
   detailArea.style.bottom=Math.max(0,deck.offsetHeight-height-panel.scrollTop)+'px'
   foot.style.top=(start+tail+size+13)+'px'
   foot.hidden=false
   for(let i=0;i<cards.length;i++)pos[i].y=center(i)
   paintDeck(1)
 }
 function paintDeck(f){
   const open=selected>=0,activeIndex=order.indexOf(selected),r=limit(q,0,1)
   worth.style.opacity=1-limit(q*2,0,1)
   worth.style.transform='translate3d(0,'+(-38*r)+'px,0)'
   foot.style.opacity=1-limit(r*4,0,1)
   detailArea.style.opacity=limit((r-.42)/.58,0,1)
   detailArea.style.transform='translate3d(0,'+((1-q)*64)+'px,0)'
   detailArea.inert=r<.9
   worth.inert=r>.1
   cards.forEach((el,a)=>{
     const k=order.indexOf(a),p=pos[a],chosen=a===selected,behind=k<activeIndex
     let y=sort&&held?.a===a?held.sortY:center(a)
     if(open){
       if(chosen)y+=(panel.scrollTop+12-y)*q
       else if(behind)y+=q*(height*.5+30*(activeIndex-k))
       else y+=(panel.scrollTop+height+22+(k-activeIndex-1)*step-y)*q
     }
     if(!sort&&open)p.y=y
     else p.y+=f*(y-p.y)
     const lifted=held?.a===a
     const scale=sort&&lifted?1.036:lifted&&!drag? .984:chosen?1+.014*Math.sin(r*Math.PI):behind&&open?1-.12*r:1
     p.s+=(scale-p.s)*f
     p.tilt+=((sort&&lifted?-.95:chosen&&held?limit(held.dx*.023,-2,2):0)-p.tilt)*f
     el.style.zIndex=sort&&lifted?String(order.length+4):String(k+2)
     el.style.transform='translate3d(0,'+p.y+'px,0) rotate('+p.tilt+'deg) scale('+p.s+')'
     el.style.opacity=behind&&open?1-limit(q*2.5,0,1):1
     el.inert=open&&!chosen
   })
 }
 function frame(now){
    raf=null
    if(!deck.isConnected)return
    const dt=limit((now-stamp)/1000,.004,.032);stamp=now
    if(!held||!drag){
       for(let i=0;i<4;i++){
          v+=((dest-q)*320-33*v)*dt/4
          q+=v*dt/4
       }
       if(reduce.matches||Math.abs(q-dest)<.0006&&Math.abs(v)<.018){v=0;q=dest}
    }
    paintDeck(reduce.matches?1:1-Math.exp(-dt*27))
    if(!held&&!q&&!dest&&selected>=0){selected=-1;deck.classList.remove('focused');detailArea.innerHTML='';paintDeck(1)}
    if(held||q!==dest||cards.some((_,i)=>Math.abs(pos[i].s-1)>.0007||Math.abs(pos[i].tilt)>.01||(selected===-1&&Math.abs(pos[i].y-center(i))>.1)))run()
 }
 function run(){if(!raf)raf=requestAnimationFrame(frame)}
 function select(a){
    selected=a
    const rs=data[a].rs
    deck.classList.add('focused')
    detailArea.style.top=(size+23+panel.scrollTop)+'px'
    detailArea.style.bottom=Math.max(0,deck.offsetHeight-height-panel.scrollTop)+'px'
    detailArea.innerHTML=`<div class="accountExtras">${isCredit(books[a].type)?btn('repay/'+a,'记还款','link payCard'):`<span>${accountTypes[books[a].type][0]}${books[a].issuer&&!accounts[a].includes(books[a].issuer)?' · '+esc(books[a].issuer):''}</span>`}${btn('editAccount/'+a,icon('Pencil')+'编辑账户','link')}</div>${pendingBalance(a)?btn('editAccount/'+a,isCredit(books[a].type)?'填写可用额度':'填写余额','setupBalance'):''}<div class="section"><h2>最近流水</h2>${rs.length?`<div class="end">${btn('account/'+a,'全部 '+rs.length+' 笔 '+icon('ChevronRight'))}</div>`:''}</div>`+(rs.length?list(rs.slice(0,12)):empty('还没有流水'))
    detailArea.scrollTop=0
 }
 function target(on){
   dest=on?1:0
   cards.forEach((el,i)=>el.setAttribute('aria-expanded',String(!!on&&i===selected)))
   $('#title').innerHTML=on?btn('walletClose',icon('ChevronLeft')+'钱包','title','收起卡片'):'<h1>钱包</h1>'
   if(on)$('#title button').onclick=()=>target(0)
   run()
 }
 function activate(a){
    if(selected===a)target(!dest)
    else if(selected===-1){select(a);target(1)}
 }
 function startPress(e,a){
    if(!e.isPrimary||e.button!==0||held)return
    if(selected!==-1&&a!==selected)return
    const el=cards[a];preventClick=false
    held={a,scroll:panel.scrollTop,x:e.clientX,y:e.clientY,dx:0,start:q,time:e.timeStamp,lastY:e.clientY,velocity:0,open:dest,base:center(a),sortY:center(a)}
    el.setPointerCapture(e.pointerId)
    el.classList.add('pressed')
    drag=sort=false
    if(selected<0)timer=setTimeout(()=>{
       if(!held||drag)return
       sort=true;el.classList.add('lifted');foot.textContent='拖动调整顺序，松手放下'
       run()
    },390)
    run()
 }
 function move(e){
   if(!held)return
   const h=held,a=h.a,el=cards[a]
   h.dx=(e.clientX-h.x)/scale
   const dy=(e.clientY-h.y)/scale
   if(!drag&&Math.hypot(h.dx,dy)<5)return
   drag=true;clearTimeout(timer)
   h.velocity=(e.clientY-h.lastY)/scale/Math.max(9,e.timeStamp-h.time)
   h.lastY=e.clientY;h.time=e.timeStamp
   if(sort){
      if(e.clientY<deck.getBoundingClientRect().top+panel.scrollTop*scale+55*scale)panel.scrollTop-=10
      if(e.clientY>panel.getBoundingClientRect().bottom-138*scale)panel.scrollTop+=10
      h.sortY=limit(h.base+dy+panel.scrollTop-h.scroll,start-22,start+(order.length-1)*step+20)
      const idx=limit(Math.round((h.sortY-start)/step),0,order.length-1)
      if(idx!==order.indexOf(a)){order.splice(order.indexOf(a),1);order.splice(idx,0,a)}
   }else{
      if(h.scrolling||(selected<0&&deck.offsetHeight>height+8&&((dy<0&&panel.scrollTop<deck.offsetHeight-height-1)||(dy>0&&panel.scrollTop>0)))){
         h.scrolling=true; panel.scrollTop=h.scroll-dy;return
      }
      if(selected===-1)select(a)
      v=0
      const amount=h.start-dy/Math.max(126,center(a)-12)
      q=amount<0?amount*.10:amount>1?1+(amount-1)*.07:amount
      el.style.setProperty('--gx',limit(50+h.dx*.42,0,100)+'%')
   }
   run()
 }
 function release(e,cancel=false){
   if(!held)return
   const h=held,a=h.a
   clearTimeout(timer);cards[a].classList.remove('lifted','pressed')
   cards[a].style.removeProperty('--gx')
   preventClick=true;held=null
   if(h.scrolling){drag=false;run();return}
   if(sort){
     try{localStorage.setItem(pocketKey,JSON.stringify(order))}catch{}
     foot.textContent='长按卡片调整顺序'
     sort=false;drag=false;run()
   }else if(drag){
     const speed=e.timeStamp-h.time>80?0:h.velocity
     v=limit(-speed*3,-3,3)
     drag=false;target(cancel?h.open:Math.abs(speed)>.52?speed<0:q>(h.open ? .63 : .34))
   }else if(!cancel)activate(a)
   run()
 }
 cards.forEach((card,a)=>{
   card.onpointerdown=e=>startPress(e,a)
   card.onpointermove=move
   card.onpointerup=e=>release(e)
   card.onpointercancel=e=>release(e,true)
   card.oncontextmenu=e=>e.preventDefault()
   card.onclick=e=>{if(!preventClick||e.detail===0)activate(a);preventClick=false}
 })
 deck.onkeydown=e=>{if(e.key==='Escape')target(0)}
 measure()
 const observer=new ResizeObserver(()=>{if(!deck.isConnected){observer.disconnect();return}measure()})
 observer.observe(deck)
 observer.observe(panel)
 // Keep the live deck, its transforms and scroll position while saving a card.
 function updateAccount(i){
    const info=data[i],account=books[i],card=cards[i]
    info.name=account.name;info.balance=accountBalanceCents(i)
    const oldAmount=card.querySelector('.passAmount b')?.textContent
    const next=document.createElement('div')
    next.className='pass pass'+account.paint
    next.innerHTML=passBody(account,'wallet'+i,info.balance,info.rs.length)
    const commit=()=>{
       if(!card.isConnected||books[i]!==account)return
       card.className=next.className
       card.setAttribute('aria-label',account.name+'，'+info.rs.length+' 笔流水')
       for(const prop of ['--gleam','--accent','--deep'])card.style.setProperty(prop,next.style.getPropertyValue(prop))
       card.replaceChildren(...next.childNodes)
       if(card.querySelector('.passAmount b').textContent!==oldAmount)
         anim(card.querySelector('.passAmount'),[{transform:'translateY(4px)'},{transform:'none'}],240)
    }
    const pending=prepareBadge(next,account,i)
    if(pending)pending.then(commit);else commit()
    worth.querySelector('.walletTotals').innerHTML=summary()
    if(selected===i){
       const scroll=detailArea.scrollTop
       select(i);detailArea.scrollTop=scroll
    }
 }
 return {books,rows,hidden,waiting,updateAccount(i){
    this.books=books;updateAccount(i)
 },openAt(index){
    select(index);q=dest=1;v=0;paintDeck(1);target(true)
    anim(cards[index].querySelector('.passAmount'),[{opacity:.45,transform:'translateY(6px)'},{opacity:1,transform:'none'}],340)
 },restore(){
    if(selected>=0&&dest)target(true)
 },dispose(){
    observer.disconnect();clearTimeout(timer);cancelAnimationFrame(raf)
 }}
}
