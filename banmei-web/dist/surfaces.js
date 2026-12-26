const resizing=new WeakMap(),departures=new WeakMap()
function panelHeight(panel){
 if(!panel||panel.hidden||!panel.isConnected)return 0
 const h=panel.getBoundingClientRect().height/scale
 resizing.get(panel)?.cancel()
 return h
}
// Start from the current interpolated height, including when a tap interrupts a resize.
function settleHeight(panel,from){
 if(!from||!panel?.isConnected||reduce.matches)return
 const to=panel.offsetHeight
 if(!to||Math.abs(to-from)<1.4)return
 const duration=Math.min(415,255+Math.abs(to-from)*.34)
 // A slow first paint (e.g. decoding bank marks) must not skip half the move.
 const original=panel.style.height
 let request=0,elapsed=0,previous=0
 const controller={cancel(){
   cancelAnimationFrame(request)
   if(resizing.get(panel)!==controller)return
   panel.style.height=original
   resizing.delete(panel)
 }}
 function step(time){
   if(!panel.isConnected||reduce.matches)return controller.cancel()
   if(previous)elapsed+=Math.max(0,Math.min(20,time-previous))
   previous=time
   const t=clamp(elapsed/duration)
   if(t>=1)return controller.cancel()
   panel.style.height=mix(from,to,1-(1-t)**3*(1+2.75*t))+'px'
   request=requestAnimationFrame(step)
 }
 resizing.set(panel,controller)
 panel.style.height=from+'px'
 request=requestAnimationFrame(step)
}
function revealPane(node,dx=0){
 if(!node||reduce.matches)return
 anim(node,[{opacity:.12,transform:`translate3d(${dx}px,${dx?0:10}px,0)`},
            {opacity:1,transform:'none'}],260)
}
function openSurface(layer,card,from=0,reverse=false){
 if(from){
   settleHeight(card,from)
   revealPane(card.querySelector('.controlBody,.body,.optionsScroll'),reverse?-19:19)
   revealPane(card.querySelector('h2'),reverse?-9:9)
   return
 }
 anim(layer,[{opacity:0},{opacity:1}],220)
 anim(card,[{transform:'translateY(101%)'},{transform:'none'}],350)
}
function cancelExit(layer){
 const state=departures.get(layer)
 if(!state)return
 departures.delete(layer)
 state.forEach(a=>a.cancel());layer.inert=false
}
// Both animations hold their last frame until the sheet is detached or hidden.
// Never let a finished backdrop animation return to its original opacity.
function leaveSurface(layer,card,complete,alert=false){
 if(departures.has(layer))return
 const opacity=getComputedStyle(layer).opacity
 const pose=getComputedStyle(card).transform
 const duration=reduce.matches?1:alert?175:250
 const opts={duration,fill:'both',easing:'cubic-bezier(.34,.03,.25,1)'}
 const slide=card.animate([{transform:pose},{transform:alert?'scale(.94)':'translateY(104%)'}],opts)
 const fade=layer.animate([{opacity},{opacity:0}],{...opts,easing:'cubic-bezier(.28,.1,.25,1)'})
 const pair=[slide,fade]
 departures.set(layer,pair);layer.inert=true
 fade.onfinish=()=>{
   if(departures.get(layer)!==pair)return
   complete()
   cancelExit(layer)
 }
}
const folds=new WeakMap()
function foldPanel(el,open){
 const previous=folds.get(el)
 if(!previous&&open===!el.hidden)return
 const rect=el.getBoundingClientRect()
 const from=el.hidden?0:rect.height/scale
 const opacity=el.hidden?0:+getComputedStyle(el).opacity
 previous?.cancel()
 el.hidden=false
 const to=el.offsetHeight
 if(reduce.matches){el.hidden=!open;folds.delete(el);return}
 const a=el.animate([{height:from+'px',opacity,overflow:'clip'},
   {height:(open?to:0)+'px',opacity:open?1:0,overflow:'clip'}],{
   duration:open?310:225,fill:'both',easing:'cubic-bezier(.2,.75,.25,1)'})
 folds.set(el,a)
 a.onfinish=()=>{if(folds.get(el)===a){el.hidden=!open;folds.delete(el);a.cancel()}}
}
