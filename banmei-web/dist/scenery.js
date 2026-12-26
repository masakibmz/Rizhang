/* Four times of day. Each receipt draws its own layered scene, without a network fetch. */
const palettes=[
 ['#24355a','#df7d65','#ffcf91','#fff4bf','#ba6874','#964865','#613859','#293353','#121c3b','#ffe6a8'],
 ['#1668a6','#73c7de','#fff1ce','#fff7cd','#5d9fc2','#247e9e','#206d73','#115267','#102d4e','#fff4cc'],
 ['#553064','#e45d60','#ffc477','#ffebaa','#b84b63','#7a365e','#582b52','#38264d','#1d1a3b','#ffdd9c'],
 ['#101c4c','#425bba','#f1a58e','#ffebaa','#8669a5','#524f9a','#313c82','#182652','#0c1639','#ffdb86']
]
function lightOf(r){
 const hour=+r.h.slice(0,2)
 return hour>=5&&hour<10?0:hour>=10&&hour<16?1:hour>=16&&hour<19?2:3
}
function scenery(r,uid){
 const season=lightOf(r),[navy,mist,glow,sun,far,mid,green,near,ink,gold]=palettes[season]
 const night=season===3,coast=season===1,late=season===2
 const key='land'+uid
 const disc=night?[279,45,23]:coast?[275,43,24]:late?[280,79,32]:[274,64,26]
 const [x,y,R]=disc
 const each=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
 const noise=i=>{let n=Math.sin(i*2.51+season*12.1)*11472.39;return n-Math.floor(n)}
 const trees=(start,base,n,space,h,color)=>`<g fill="${color}">${each(n,i=>{
   let a=start+i*space,b=base+4*noise(i),s=h*(.35+.85*noise(i+3))
   return `<path transform="translate(${a} ${b}) scale(${s/26})" d="M0-29L4-20H2L6-13H3L8-5H5L9 0H-9L-5-5H-8L-3-13H-6L-2-20H-4Z"/>`
 })}</g>`
 const train=`<g class="lineTrain">
 <g stroke="${near}" fill="none"><path d="M118 115Q192 101 249 106T396 109" stroke-width="4"/>
 <path d="M176 104V157M241 107V178M306 110V170M370 109V164" stroke-width="6"/>
 <path d="M178 149Q178 106 209 106Q240 106 240 148M241 146Q241 106 273 109Q307 112 307 152M307 149Q307 111 338 111Q370 111 370 149" stroke-width="4.4"/>
 <path d="M145 106Q204 99 261 103T393 105M192 104V79m-5 3h10m123 29V81m-6 3h12M388 76Q361 82 320 83Q256 87 192 81L136 77" stroke-width="1.15"/></g>
 <path d="M196 98L199 94Q200 93 204 93L290 97Q295 97 298 104L299 107L197 103Z" fill="${ink}"/>
 <path d="M198 101L298 105" stroke="${late?'#eee7cf':'#f79755'}" stroke-width="1.3"/>
 <g fill="${gold}" transform="rotate(2.45 200 97)">${each(3,j=>each(5,i=>`<rect x="${202+j*32+i*5.4}" y="95" rx=".55" width="${i===4?2.2:4.1}" height="3.2" opacity="${.65+.35*noise(i+j)}"/>`))}</g>
 <g fill="${ink}"><path d="M214 94v-2h12v2m20 2v-3h12v3m22 2v-3h8v3"/></g><circle cx="296" cy="102" r="1" fill="#fff6b4"/>
 </g>`
 const sails=`<g transform="translate(253 102)"><path fill="#ffffed" d="M0 1v32h-21Q-8 17 0 1M3 6v27h12Q13 22 3 6"/><path fill="${near}" d="M-24 35h43l-7 6h-29zM1-4h1v40H1z"/><path stroke="#fff8dd" d="M-27 43h52m-27 3h19" opacity=".8"/></g>`
 const lights=each(44,i=>`M${203+noise(i)*152} ${99+noise(i+9)*10}h${.4+noise(i)*1.3}`)
 return `<svg class="scenery" viewBox="0 0 360 184" preserveAspectRatio="none" aria-hidden="true">
 <defs>
 <linearGradient id="${key}sky" x2="0" y2="1"><stop stop-color="${navy}"/><stop offset=".32" stop-color="${mist}"/><stop offset=".58" stop-color="${glow}"/><stop offset="1" stop-color="${near}"/></linearGradient>
 <linearGradient id="${key}shade"><stop stop-color="${ink}" stop-opacity=".88"/><stop offset=".36" stop-color="${ink}" stop-opacity=".65"/><stop offset=".66" stop-color="${ink}" stop-opacity="0"/></linearGradient>
 <radialGradient id="${key}aura"><stop stop-color="${sun}" stop-opacity=".58"/><stop offset="1" stop-color="${sun}" stop-opacity="0"/></radialGradient>
 <linearGradient id="${key}lake" x2=".06" y2="1"><stop stop-color="${coast?'#66c2d4':mist}"/><stop offset="1" stop-color="${near}"/></linearGradient>
 </defs>
 <rect width="360" height="184" fill="url(#${key}sky)"/>
 <g class="upperView">
 ${night?`<g fill="white">${each(58,i=>`<circle cx="${62+noise(i)*307}" cy="${noise(i+23)*69}" r="${.25+noise(i+8)*.53}" opacity="${.46+noise(i+5)*.54}"/>`)}<path d="M212 23l1.1 3.8 3.6 1-3.6 1-1.1 4-1.1-4-3.6-1 3.6-1zM335 34l.8 2.7 2.6.8-2.6.8-.8 3-.8-3-2.8-.8 2.8-.8z"/></g>`:''}
 <circle cx="${x}" cy="${y}" r="${R*2.1}" fill="url(#${key}aura)"/>
 <circle cx="${x}" cy="${y}" r="${R}" fill="${sun}"/>
 <g fill="${night?'#efc6db':'#fff3d5'}" opacity="${night ? .46 : .78}">
 <path d="M128 62Q134 58 161 58Q168 53 182 56Q200 45 212 55Q226 54 228 59L263 61Z"/>
 <path d="M267 56l37-3q7-7 18-5 11-12 24-1 14-2 29 4v5Z"/>
 <path d="M224 69q6-3 26-3l37 1 9 2Z" opacity=".68"/>
 </g>
 ${night?'':`<path d="M212 39q5-2 8 2 3-6 9-6m-30-5q3-1 6 2 2-4 6-4m-10 22q3-1 5 1 2-3 5-3" stroke="${near}" stroke-linecap="round" fill="none"/>`}
 </g>
 <g class="hills">
 <path d="M-15 91L111 64L149 80L174 73L195 79L232 60L265 80L281 74L304 81L361 54L376 65V125H-15Z" fill="${far}"/>
 <path d="M158 89L185 84L207 73L233 82L250 81L275 91L320 74L337 77L382 52V148H150Z" fill="${mid}"/>
 <path d="M302 93L347 65L367 71V131H173L210 107L237 94L278 98Z" fill="${green}"/>
 <path d="M-13 70Q46 87 103 71Q160 71 198 102L220 107L271 110L320 94L375 89V145H-13Z" fill="${near}"/>
 <path d="${lights}" opacity=".72" stroke="${gold}" stroke-width="1.15" stroke-linecap="round"/>
 <path d="M98 113H372V191H98Z" fill="url(#${key}lake)"/>
 <path d="${each(44,i=>`M${158+noise(i+9)*200} ${113+noise(i*6+10)*54}h${4+noise(i+4)*14}`)}" stroke="${coast?'#c2ffff':'#f5d9e7'}" opacity=".34" stroke-width=".76" stroke-linecap="round"/>
 <path d="${each(25,i=>`M${x+7-noise(i+39)*19} ${115+noise(4*i)*40}h${1+noise(i+13)*11}`)}" opacity=".61" stroke="${gold}" stroke-width=".95"/>
 </g>
 <g class="nearView">
 ${coast||late?sails:train}
 <path d="M-10 94Q70 84 149 132Q173 138 206 133L239 147L180 158L255 167L299 142L315 151L344 135L377 132V200H-10Z" fill="${ink}"/>
 ${trees(132,141,10,9,26,ink)}
 ${trees(279,169,10,10,40,ink)}
 ${trees(332,150,5,10,57,ink)}
 <path d="M-20 133Q90 131 206 171T380 151V205H-20Z" fill="${ink}"/>
 </g>
 <rect width="360" height="184" fill="url(#${key}shade)"/>
 </svg>`
}
