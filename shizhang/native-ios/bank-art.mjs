// Offline artwork for wallet cards. The central square is cropped along
// its short axis for either physical orientation. Logos, text and metal
// contacts remain separate UIKit elements, including on personal photos.
import sharp from 'sharp'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'
export const artworkSource=fileURLToPath(import.meta.url)

const banks=[
  ['招商银行','cmb','sun','092563 156ac6 77d9f5','c0c6d2 f6f7f8 818ca1',false,true],
  ['建设银行','ccb','dragon','f2ddaa fdf3d7 b27828','0a2344 166094 ecc88a',true,false],
  ['中国银行','boc','wall','8e1824 c44137 ffce81','16191f 45434a f0ce8e',false,false],
  ['工商银行','icbc','peony','153668 2185ad f7d9c5','74102e ca3446 ffd9c3',false,false],
  ['农业银行','abc','grain','045840 0a927b fee4a0','d3decf f6f4de 17715e',false,true],
  ['交通银行','bocom','sail','072a69 287ec2 c0edff','20253d 414b6b bbdfff',false,false],
  ['邮储银行','psbc','leaf','0e5335 208654 f7dc71','192c26 3b5845 f1db98',false,false],
  ['平安银行','pab','city','a43711 e26b24 ffe2a9','ded8cf f2eee4 d66319',false,true],
  ['中信银行','citic','knot','7f0925 ce2638 ffb976','271d29 503447 f0bd90',false,false],
  ['民生银行','cmbc','bamboo','075248 319271 cef3a5','cedeeb f6f7f5 316e79',false,true],
  ['兴业银行','cib','orbit','07276d 294fbe 89efff','1c203b 41377b e6ce9d',false,false],
  ['光大银行','ceb','ray','472777 8141a1 fbc55d','312440 513561 ffe3a3',false,false],
  ['浦发银行','spdb','bund','062764 077ca6 88ebfa','252d39 47576a e2b971',false,false],
]
const repeat=(n,f)=>Array.from({length:n},(_,i)=>f(i)).join('')
const line=(d,a=.5,w=1,c='url(#foil)')=>`<path fill="none" d="${d}" stroke="${c}" opacity="${a}" stroke-width="${w}" stroke-linecap="round"/>`
const solid=(d,a=.5,c='url(#foil)')=>`<path d="${d}" fill="${c}" opacity="${a}"/>`
const oval=(x,y,rx,ry,a=.5,w=1,c='url(#foil)')=>`<ellipse cx="${x}" cy="${y}" rx="${rx}" ry="${ry}" fill="none" stroke="${c}" opacity="${a}" stroke-width="${w}"/>`
const spin=(n,f)=>repeat(n,i=>`<g transform="rotate(${i*360/n})">${f(i)}</g>`)
function motif(kind,accent,light,credit){
 const wire=light?'#575d6b':'#ffffff'
 switch(kind){
 case 'sun':
    return spin(24,i=>`<g transform="rotate(${i%2?3:0})">${solid('M-7 -77 Q-49 -139 3 -219 Q51 -123 9 -77Z',i%2?.32:.56)}
    ${repeat(7,j=>line(`M0 -82 Q${j*8-24} -136 3 -214`,.29,.92,j%2?wire:accent))}</g>`)+
      spin(24,()=>line('M0 -95 Q-19 -145 13 -193 Q22 -130 0 -95',.73,1.5))+
      oval(0,0,94,94,.65,3)+oval(0,0,83,83,.88,2)+
      repeat(7,i=>oval(0,0,7+i*12,83,.84,1.3))+repeat(6,i=>oval(0,0,83,6+i*15,.73,1.2))+
      `<circle r="87" fill="url(#pearl)" opacity=".32"/>`
 case 'dragon':{
    const body='M-157 154 C-272 86 -227 1 -135 44 S55 217 131 128 C221 18 6 -35 39 -139 C59 -199 142 -162 173 -121'
    const head='M59 -109 Q93 -91 108 -61 L67 -75 L46 -49 L14 -64 L-32 -38 L-69 -53 L-43 -67 L-77 -87 L-51 -93 L-24 -91 L-6 -116 L26 -116 L76 -176 L59 -130 L119 -147 Z'
    return line(body,.17,76,accent)+line(body,.8,64)+line(body,.8,51,light?'#dab46c':'#19467a')+
       repeat(16,i=>`<g transform="translate(0 ${i*3-22})">${line(body,.63,1.1)}</g>`)+
       repeat(6,i=>line(`M62 -125 Q${70+i*11} -198 ${160+i*4} -166 L206 ${-212+i*9}`,.65,2))+
       `<g transform="translate(-5 -34)">${solid(head,.97)}${line(head,1,2,accent)}
       ${line('M0 -105 Q64 -144 5 -193 M23 -104 Q84 -131 62 -202 M-54 -78 Q-152 -144 -186 -63 T-258 -88 M-40 -66 Q-86 -4 -148 -29 T-198 -6',.84,4,accent)}
       ${solid('M-13 -95 L15 -102 L-2 -86 Z',.92,light?'#836021':'#15375d')}</g>`+
       repeat(9,i=>line(`M-274 ${-155+i*6} q40 28 67 0 t58 0 t58 0`,.48,1.8))
 }
 case 'wall':{
    const hills=repeat(5,i=>solid(`M-730 ${-37+i*44} l240 -46 95 32 127 -59 125 49 92 -48 65 19 78 -62 99 36 88 -18 120 16 v164 H-730Z`,.09+i*.025,i%2?accent:wire))
    const tower=(x,y,k)=>`<g transform="translate(${x} ${y}) scale(${k})">${solid('M-42 4L-35 -52H-42V-69H-30V-61H-16V-69H-6V-61H8V-69H20V-61H32V-69H43V-50H36L44 4Z',1,accent)}${line('M-42 -51H42M-39 -41H39',.76,3,wire)}${repeat(3,i=>solid(`M${-23+19*i} -18v-10a5 5 0 0 1 10 0v10Z`,.7,'#745037'))}</g>`
    const road='M-421 211 C-286 109 -265 161 -190 94 S-85 93 -20 15 C47 -66 61 26 118 -70 Q147 -116 245 -114'
    return hills+line(road,.6,31,accent)+line(road,.77,17,'#ac754a')+line(road,.9,9,accent)+
      tower(-190,91,1.08)+tower(-17,14,.78)+tower(118,-67,.53)+tower(209,-111,.34)
 }
 case 'peony':
    return repeat(6,j=>`<g transform="rotate(${j*19}) scale(${1-j*.14})">${spin(8,i=>solid('M0 -40 C-96 -70 -98 -153 -65 -165 Q-52 -206 -13 -183 Q61 -212 75 -149 Q83 -70 0 -40Z',.2+(i%2)*.14)+repeat(6,k=>line(`M0 -40Q${k*28-70} -110 ${k*25-61} -171`,.47,.9)))}</g>`)+spin(34,()=>line('M0 0L0 -30',.82,2,accent))
 case 'grain':
    return repeat(3,i=>`<g transform="translate(${i*58-96} ${35+i*22}) rotate(${-28+i*27})">
      ${line('M0 228 Q-10 40 0 -173',.8,5)}
      ${repeat(10,k=>`<g transform="translate(0 ${-157+k*25})">${solid('M0 0 Q-36 -25 -20 -60 Q5 -24 0 0 M4 12 Q9 -27 36 -39 Q40 -14 4 12',.87)}${line('M-19 -50L-37 -109 M32 -32L65 -92',.6,1.25)}</g>`)}
    </g>`)+repeat(14,i=>line(`M-283 157Q${-63+i*8} 87 223 -9`,.65,.95))
 case 'sail':
    return repeat(23,i=>line(`M-224 ${128+i*4} q82 -36 173 0 t173 0 t173 0`,.61,1.2))+
      solid('M-143 75L-6 -183L-21 50L-143 75 M8 -165 Q90 -94 118 55L1 46Z',.8)+
      repeat(16,i=>line(`M-6 -183Q${14+i*7} -66 ${i*7} 48`,.45,1,wire))+
      solid('M-183 87 Q-13 98 155 75 L104 115 L-108 122Z',.85)+oval(6,-12,199,199,.7,2)
 case 'leaf':
    return repeat(68,i=>line(`M-132 174Q${-197+i*7} ${-210+i*6} 160 -176`,.88,2))+
      repeat(23,i=>line(`M-166 192 Q-55 ${25+i*3} ${184+i*4} ${4+i*6}`,.6,1.8))+
      line('M-198 248 Q-31 8 164 -173',1,6)
 case 'city':case 'bund':{
    const skyline=repeat(19,i=>{
        const x=-270+i*31,y=105-47-((i*63)%91)
        return solid(`M${x} 117V${y}h29V117Z`,.32+i%3*.16)+repeat(4,j=>line(`M${x+5+j*6} ${y+5}V110`,.32,1,wire))
    })
    return skyline+(kind==='bund'?
       line('M-90 105L-66 -121L-45 105 M-66 104V-221',.92,6)+
       `<circle cx="-66" cy="-102" r="17" fill="url(#foil)"/><circle cx="-66" cy="9" r="31" fill="url(#foil)"/>`+
       solid('M3 104L15 -141H46L68 104H42L39 -99H25L24 104Z M87 104Q129 -48 107 -186Q174 -94 150 103Z',.81):
       solid('M-118 105L-79 -239L-39 105Z M-30 105L-5 -196L34 105Z M65 105V-107L99 -138V105Z',.76))+
       repeat(17,i=>line(`M-332 ${120+i*5}h${550-13*i}`,.56,1.6))
 }
 case 'knot':
    return `<g transform="rotate(45)">${repeat(4,k=>`<g transform="rotate(${90*k})">${repeat(24,i=>line(`M${-165+i*2.7} 135V-98Q${-165+i*2.7} ${-180+i*2} -85 ${-180+i*2} L-36 ${-180+i*2}V98`,.9,1.3))}</g>`)}</g>`
 case 'bamboo':
    return repeat(4,j=>`<g transform="translate(${j*94-178},${j*21}) rotate(${10-j*8})">${repeat(7,i=>`<g transform="translate(0 ${i*77-250})">${solid('M-6 -2Q-3 -35 -8 -76H9Q4 -36 6 -2Z',.78)}${i%2?solid('M2 0 Q41 -63 92 -53 Q63 -24 2 0 M0 0 Q-30 -67 -65 -76 Q-55 -29 0 0',.62):''}</g>`)}</g>`)
 case 'orbit':
    return repeat(46,i=>`<g transform="rotate(${4*i})">${oval(0,-4,214,72+i*.94,.74,1.3)}</g>`)+
        repeat(16,i=>oval(0,0,9+i*6,98,.7,1))+oval(0,0,99,99,1,2)+
        spin(12,i=>`<circle cx="0" cy="${i%3?143:212}" r="${2+i%4}" fill="${accent}"/>`)
 case 'ray':
    return spin(36,()=>solid('M-4 -84 L0 -224 L5 -84Z',.8)+line('M7 -85 L17 -192',.85,1.5))+
           repeat(19,i=>oval(0,0,5+i*4,5+i*4,.81,1.6))
 }
}

function render(kind,palette,light,credit){
 const [base,glow,accent]=palette.split(' ').map(c=>'#'+c)
 const wire=light?'#3c4458':'#ffffff'
 const gold=kind==='sun'&&!credit?'#72f0c8':accent
 const foil=light?['#ffffff',accent,'#ffffff','#a18e6c',accent]:
   [gold,'#ffffff',kind==='sun'?'#cdb6ff':accent,'#ffffff',gold]
 const c=credit
 const silk=repeat(c?55:37,i=>line(c?
    `M-30 ${444+i*2} C440 ${138+i*4} 492 ${848-i*6} 1100 ${433+i*5}`:
    `M-20 ${634-i*5} Q${306+i*7} ${910-i*11} 720 487 T1160 ${465-i*4}`,.19,.95,wire))
 const fine=c?repeat(52,i=>oval(698,501,245+i*4,227+i*3.7,.095,1,wire)):
    repeat(43,i=>line(`M-22 ${346+i*3} C270 ${398-i*6} 650 ${68+i*14} 1030 ${470+i*2}`,.12,1,wire))
 const stops=foil.map((v,i)=>`<stop offset="${i*.25}" stop-color="${v}"/>`).join('')
 return Buffer.from(`<svg width="1000" height="1000" viewBox="0 0 1000 1000" xmlns="http://www.w3.org/2000/svg">
  <defs>
   <linearGradient id="base" x1=".08" y1=".07" x2=".93" y2=".93">
     <stop stop-color="${base}"/><stop offset=".29" stop-color="${base}"/><stop offset=".54" stop-color="${glow}"/><stop offset=".84" stop-color="${base}"/><stop offset="1" stop-color="${glow}"/>
   </linearGradient>
   <linearGradient id="foil" x1=".08" y1=".8" x2=".88" y2=".05">${stops}</linearGradient>
   <radialGradient id="pearl" cx=".34" cy=".29"><stop stop-color="white"/><stop offset="1" stop-color="${accent}" stop-opacity=".09"/></radialGradient>
   <linearGradient id="metal" x1="0" y1=".12" x2="1" y2=".58">
     <stop stop-color="white" stop-opacity="0"/><stop offset=".4" stop-color="white" stop-opacity="0"/>
     <stop offset=".66" stop-color="white" stop-opacity="${c?.21:.115}"/><stop offset=".9" stop-color="white" stop-opacity="0"/>
   </linearGradient>
  </defs>
  <rect width="1000" height="1000" fill="url(#base)"/>${fine}${silk}
  <g transform="translate(${c?702:682},498) scale(${c?.88:1})" opacity="${c?.76:.91}">${motif(kind,accent,light,c)}</g>
  <rect width="1000" height="1000" fill="url(#metal)"/>
  </svg>`)
}
export async function writeBankArt(out,library){
 const definitions={}
 for(const [bank,id,kind,debit,credit,lightDebit,lightCredit] of banks){
    const variants=[]
    for(let i=0;i<2;i++){
        const light=i?lightCredit:lightDebit
        const file=`rzbank-${id}-${i?'credit':'debit'}.jpg`
        const svg=render(kind,i?credit:debit,light,!!i)
        await sharp(svg).jpeg({quality:92,chromaSubsampling:'4:4:4',mozjpeg:false}).toFile(join(out,file))
        variants.push({file,light})
    }
    definitions[bank]=variants
 }
 if(library.bankNames.some(name=>!definitions[name]))throw Error('Missing bank art')
 library.bankCards=definitions
}
