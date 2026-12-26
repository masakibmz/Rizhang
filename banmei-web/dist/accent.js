const tints=[
 ['海蓝','#1c50ef','#86a9ff'],['紫罗兰','#7447d6','#bc9dff'],['玫瑰','#ba3675','#ff91bd'],
 ['朱红','#c8373d','#ff8a88'],['琥珀','#b95307','#ffb568'],['松绿','#12784c','#63ddb1'],
 ['湖青','#057887','#62d8df'],['石墨','#434755','#c2c8d4']
]
let accent=0,hue=212
try{
 const prefs=JSON.parse(localStorage.getItem('banmei.accent'))
 if(prefs&&Number.isInteger(prefs.index)&&prefs.index>=0&&prefs.index<=tints.length&&Number.isFinite(prefs.hue)){
   accent=prefs.index;hue=prefs.hue
 }
}catch{}
function tintTheme(){
 const d=document.documentElement,dark=d.classList.contains('dark')
 const cut=Math.cos((hue-112)*Math.PI/180)
 const base=tints[accent]||['自定义',`hsl(${hue} 72% ${40-9*cut}%)`,`hsl(${hue} 80% 75%)`]
 d.style.setProperty('--blue',dark?base[2]:base[1])
 d.style.setProperty('--solid',base[1])
 d.style.setProperty('--chip',`color-mix(in srgb,${dark?base[2]:base[1]} ${dark?20:10}%,var(--bg))`)
 d.style.setProperty('--tint',`color-mix(in srgb,${base[1]} ${dark?31:12}%,var(--bg))`)
 d.style.accentColor=dark?base[2]:base[1]
 document.querySelector('meta[name="theme-color"]').content=getComputedStyle(d).getPropertyValue('--bg').trim()
}
function tintSettings(){
 const colors=tints.map(([name,c],i)=>`<button aria-label="${name}" data-act="tint/${i}" style="--swatch:${c}" aria-pressed="${accent===i}"><span>${icon('Check')}</span></button>`).join('')
 return `<h3>主题色<small id="tintName">${tints[accent]?.[0]||'自定义'}</small></h3>
 <div class="tintSettings"><div class="tintRow">${colors}<button class="customTint" aria-label="自定义颜色" data-act="tint/${tints.length}" aria-pressed="${accent===tints.length}"><span>${icon('Check')}</span></button></div>
 <div class="colorTrack"${accent===tints.length?'':' hidden'}><input type="range" aria-label="主题色相" min="0" max="359" step="1" value="${hue}"></div></div>`
}
function chooseTint(i){
 accent=i;tintTheme()
 try{localStorage.setItem('banmei.accent',JSON.stringify({index:accent,hue}))}catch{}
 const custom=accent===tints.length
 const track=sheet.querySelector('.colorTrack')
 if(!track)return
 sheet.querySelector('#tintName').textContent=tints[i]?.[0]||'自定义'
 sheet.querySelectorAll('.tintRow button').forEach((b,j)=>b.setAttribute('aria-pressed',String(i===j)))
 if(track.hidden===custom)foldPanel(track,custom)
}
