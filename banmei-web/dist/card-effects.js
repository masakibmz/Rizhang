const iconTones=new Map()
function issuerLogo(a){
 return a.issuer||a.name.trim()
}
// Count hues, not pixels on the white tile around a bank's mark.
// Weigh saturated colors near the center above edge banners and antialiasing.
function iconTone(img){
 if(iconTones.has(img.src))return iconTones.get(img.src)
 const surface=document.createElement('canvas')
 const size=44
 surface.width=surface.height=size
 const ctx=surface.getContext('2d',{willReadFrequently:true})
 ctx.drawImage(img,0,0,size,size)
 const pixels=ctx.getImageData(0,0,size,size).data
 const bins=Array.from({length:36},()=>[0,0,0,0])
 for(let j=0;j<pixels.length;j+=4){
   const r=pixels[j]/255,g=pixels[j+1]/255,b=pixels[j+2]/255,alpha=pixels[j+3]/255
   const max=Math.max(r,g,b),min=Math.min(r,g,b),chroma=max-min
   if(alpha<.45||chroma<.105||max<.15)continue
   const h=((max===r?(g-b)/chroma:max===g?2+(b-r)/chroma:4+(r-g)/chroma)*60+360)%360
   const x=(j/4%size+.5)/size-.5,y=(Math.floor(j/4/size)+.5)/size-.5
   const weight=alpha*chroma**1.45*Math.exp(-5.2*(x*x+y*y))
   const light=(max+min)/2,sat=chroma/(1-Math.abs(2*light-1))
   const slot=bins[Math.round(h/10)%36]
   slot[0]+=weight
   slot[1]+=weight*(h>=355?h-360:h)
   slot[2]+=weight*sat;slot[3]+=weight*light
 }
 let best=0,score=0
 bins.forEach((slot,i)=>{
   const value=slot[0]+.55*(bins[(i+35)%36][0]+bins[(i+1)%36][0])
   if(value>score){score=value;best=i}
 })
 let tone=['#545b70','#303547','#171a2a']
 if(score>2){
   const [w,h,s,l]=bins[best],hue=Math.round(h/w),sat=Math.min(97,Math.max(52,Math.round(100*s/w)))
   const warm=(hue+360)%360,green=warm>45&&warm<189
   const level=Math.min(green?36:47,Math.max(29,Math.round(l/w*100)))
   const turn=warm>205&&warm<292?12:green?11:-8
   tone=[`hsl(${hue-turn} ${sat}% ${level+10}%)`,`hsl(${hue} ${sat}% ${level}%)`,`hsl(${hue+turn} ${Math.max(50,sat-4)}% ${level-15}%)`]
 }
 iconTones.set(img.src,tone)
 return tone
}
function colorPass(pass,a){
 const img=pass.querySelector('.official img')
 if(!img||a.auto===false)return
 const update=()=>{
   if(!pass.contains(img)||(!img.naturalWidth&&!iconTones.has(img.src)))return
   let tone
   try{tone=iconTone(img)}catch{return}
   ;['--gleam','--accent','--deep'].forEach((name,i)=>pass.style.setProperty(name,tone[i]))
   pass.classList.add('follows')
 }
 if(img.complete||iconTones.has(img.src))update()
 else img.addEventListener('load',update,{once:true})
}
function autoArt(type){
 const wave=type===2||type===5
 const curves=Array.from({length:46},(_,i)=>wave?
 `M${96+i*4} 265 C${180+i*5} ${81+i*2} ${399-i*3} ${276-i*5} ${392+i} ${-12+i}`:
 `M${105+i*4} -24 C${343+i*3} ${52+i*3} ${174+i*3} ${193-i*3} ${379+i*2} ${251-i*2}`).join(' ')
 return `<svg class="passArt" viewBox="0 0 376 234" preserveAspectRatio="none" aria-hidden="true"><circle cx="${wave?326:353}" cy="${wave?180:49}" r="139" fill="white" opacity=".065"/><circle cx="${wave?316:363}" cy="${wave?214:71}" r="107" fill="white" opacity=".07"/><path d="${curves}" fill="none" stroke="white" stroke-width=".8" opacity=".32"/></svg>`
}
function passBody(a,uid,balance=0,count=0,mini=false){
 const brand=a.auto!==false&&brandAssets.has(issuerLogo(a))
 const art=brand?autoArt(a.type):passArt(a.paint).replaceAll('foil','foil'+uid).replaceAll('banknight','banknight'+uid)
 const heading=mini?'':`<b>${esc(a.name)}</b><span class="cardKind">${accountTypes[a.type][0]===a.name?'':accountTypes[a.type][0]}</span>`
 const amount=mini?'':`<span class="passAmount"><small>${balancePrompt(a.type)}</small><b class="${balance>=100000000?'largeNumber':''}">${hidden?'••••':a.needsBalance&&balance===0?'未填写':yuan(balance)}</b></span><span class="passCount">${count} 笔</span>`
 return `${art}<span class="shine"></span><span class="passHeader">${badgeFor(a)}${heading}${radio}</span>${[1,2].includes(a.type)?chip.replaceAll('goldChip','goldChip'+uid):''}${amount}`
}
function previewPass(node,a){
 node.className='pass miniPass pass'+a.paint
 node.removeAttribute('style')
 node.innerHTML=passBody(a,'preview',0,0,true)
 colorPass(node,a)
}
let endFlight=null
function revealAccount(i,field,startRect){
 endFlight?.()
 const source=books[i],wallet=!field,pass=wallet?document.querySelector(`.pass[data-card="${i}"]`):null
 const endpoint=pass||document.querySelector(`.accountSelect[data-act="pickAccount/${field}"] > :first-child`)
 if(!endpoint||reduce.matches||!endpoint.animate){toast('已添加 '+source.name);return}
 const host=screenEl.getBoundingClientRect(),ratio=host.width/screenEl.clientWidth
 const box=r=>({x:(r.left+r.width/2-host.left)/ratio,y:(r.top+r.height/2-host.top)/ratio,w:r.width/ratio,h:r.height/ratio})
 const start=box(startRect),target=box(endpoint.getBoundingClientRect())
 const w=wallet?target.w:Math.min(301,screenEl.clientWidth-52),h=wallet?target.h:w/1.605
 const midX=screenEl.clientWidth/2,midY=screenEl.clientHeight*(wallet ? .44:.41)
 const layer=document.createElement('div')
 layer.className='cardArrival';layer.setAttribute('aria-hidden','true')
 layer.style.setProperty('--w',w+'px');layer.style.setProperty('--h',h+'px')
 const style=pass?getComputedStyle(pass):null
 layer.innerHTML=`<div class="arrivalPath"><div class="cardSpin"><div class="backFace"><i></i><b>半枚</b><span></span></div><div class="pass newFace pass${source.paint}">${passBody(source,'arrival',accountBalanceCents(i))}<i class="lightSweep"></i></div></div></div>`
 const path=layer.firstElementChild,rotor=path.firstElementChild,front=rotor.lastElementChild
 if(style)front.style.setProperty('--head',style.getPropertyValue('--head'))
 colorPass(front,source)
 screenEl.append(layer)
 const duration=wallet?1050:870
 const point=(x,y,s)=>`translate3d(${x-w/2}px,${y-h/2}px,0) scale(${s})`
 const turn=(ry,rx,rz)=>`perspective(1050px) rotateZ(${rz}deg) rotateX(${rx}deg) rotateY(${ry}deg)`
 const timeline={duration,fill:'both'}
 const soft='cubic-bezier(.22,.64,.30,1)'
 const easing='cubic-bezier(.36,.06,.18,1)'
 const movement=path.animate([
   {transform:point(start.x,start.y,start.w/w),offset:0,easing:soft},
   {transform:point(midX,midY-12,.93),offset:.45,easing:soft},
   {transform:point(midX,midY,.965),offset:.66,easing},
   {transform:point(target.x,target.y+(wallet?4:0),target.w/w),offset:.94,easing:soft},
   {transform:point(target.x,target.y,target.w/w),offset:1}
 ],timeline)
 rotor.animate([
   {transform:turn(0,0,0),offset:0,easing:'cubic-bezier(.45,0,.58,1)'},
   {transform:turn(-185,6,-5),offset:.32,easing:'cubic-bezier(.36,.08,.26,1)'},
   {transform:turn(-363,-3,2),offset:.68,easing:soft},
   {transform:turn(-360,0,0)}
 ],timeline)
 front.querySelector('.lightSweep').animate([{transform:'translateX(-140%)',offset:.43},{transform:'translateX(140%)',offset:.82},{transform:'translateX(140%)'}],timeline)
 layer.animate([{backgroundColor:'transparent'},{backgroundColor:'rgba(8,15,38,.2)',offset:.37},{backgroundColor:'rgba(8,15,38,.14)',offset:.67},{backgroundColor:'transparent'}],timeline)
 if(!wallet)path.animate([{opacity:1,offset:.84},{opacity:0}],timeline)
 const reveal=endpoint.animate([{opacity:0},{opacity:0,offset:wallet ? .95:.82},{opacity:1}],timeline)
 function cleanup(){
   if(!layer.isConnected)return
   layer.remove();reveal.cancel()
   if(endFlight===cleanup)endFlight=null
   window.removeEventListener('resize',cleanup)
   screenEl.removeEventListener('pointerdown',cleanup,true)
   screenEl.removeEventListener('wheel',cleanup,true)
 }
 endFlight=cleanup
 window.addEventListener('resize',cleanup)
 screenEl.addEventListener('pointerdown',cleanup,true)
 screenEl.addEventListener('wheel',cleanup,true)
 movement.onfinish=movement.oncancel=cleanup
}
