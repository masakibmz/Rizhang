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
// Issuers are independent of account kinds. Keep the original 13 in their
// existing order and append new artwork without renumbering existing badges.
// Search-only terms (pinyin and initials) never participate in bill matching.
const originalTerms={
  cmb:['zhaoshang zsyh','招行'],ccb:['jianshe jsyh','中国建设银行 建行'],
  boc:['zhongguo zgyh','中行'],icbc:['gongshang gsyh','中国工商银行 工行'],
  abc:['nongye nyyh','中国农业银行 农行'],bocom:['jiaotong jtyh','交行'],
  psbc:['youchu ycyh youzheng','中国邮政储蓄银行 邮政储蓄银行 邮储'],
  pab:['pingan payh','平安'],citic:['zhongxin zxyh','中信'],
  cmbc:['minsheng msyh','中国民生银行 民生'],cib:['xingye xyyh','兴业'],
  ceb:['guangda gdyh','中国光大银行 光大'],spdb:['pufa pfyh','上海浦东发展银行 浦发']
}
// Name, stable asset key, engraving, debit and credit palettes, search,
// additional issuer names, and optional dark ink for pale credit artwork.
const additions=[
  ['达州银行','dzccb','ridge','483023 946447 ffcf8b','102638 295769 e6c085','dazhou dzyh','达州市商业银行 达州商业银行 达州商行 达州城商行'],
  ['四川银行','scbank','river','073770 0079b9 9feeff','191d3b 364984 8bdaff','sichuan scyh','川行'],
  ['成都银行','cdcb','blossom','871a21 c94721 ffcd78','ecd5ae fff5dc ac6429','chengdu cdyh','成都市商业银行 成都商行',true],
  ['达州农商银行','dzrcb','grain','07483c 367448 dbeb83','213931 445e4a e2c980','dazhounongshang dzns dznsyh','达州农村商业银行 达州农商行 达州农商 达州农信'],
  ['四川农商银行','scrcu','bamboo','185634 328156 e7e094','17394c 306467 8ad9cb','sichuannongshang scns scnsyh sichuannongxin scnx','四川农信 四川农村信用社 四川省农村信用社 四川农商联合银行 四川农商行 四川农商 蜀信e'],
  ['成都农商银行','cdrcb','leaf','005746 008468 d7f1a3','c5e2d8 f7fbf3 3e8065','chengdunongshang cdns cdnsyh','成都农村商业银行 成都农商行 成都农商',true],
  ['四川天府银行','sctf','bamboo','1a3239 526565 ccebd6','302643 624b80 f0d1f9','sichuantianfu sctfyh tianfu tfyh','天府银行 南充市商业银行 南充商行'],
  ['绵阳市商业银行','myccb','orbit','044872 008ab0 a0ebff','18273d 39577d cce4ee','mianyang myyh myssyyh mysh','绵阳商业银行 绵阳商行 绵阳银行'],
  ['乐山市商业银行','lsccb','ridge','84221c c5422a ffe9ac','32203b 594967 e8b88d','leshan lsyh lssh','乐山商业银行 乐山商行 乐山银行'],
  ['宜宾市商业银行','ybccb','river','142360 373e9b ffdf65','b9cbdc f4f9ff 36549a','yibin ybyh ybsh','宜宾商业银行 宜宾商行 宜宾银行',true],
  ['泸州银行','lzb','river','771321 b52a36 ffbbaa','251c2a 49303c fbe2ab','luzhou lzyh','泸州市商业银行 泸州商行'],
  ['自贡银行','zgccb','knot','862b10 c35609 ffdf78','352231 664042 f1c098','zigong zgyh','自贡市商业银行 自贡商行'],
  ['遂宁银行','snccb','sail','083b76 187fa1 adecec','192f49 216273 e6c183','suining snyh','遂宁市商业银行 遂宁商行'],
  ['长城华西银行','gwhx','wall','092e5b 2269a0 ffcb64','353030 5a4f3e e6c588','changchenghuaxi cchxyh hxyh','德阳银行 德阳市商业银行 长城华西'],
  ['重庆银行','cqbank','bridge','152c57 235784 f6ca83','251839 563577 c7b6ff','chongqing cqyh','重庆市商业银行 重庆商行'],
  ['重庆农商银行','crcb','ridge','81142a c12b40 ffd69e','2f333e 4b5367 ebdebb','chongqingnongshang cqns cqnsyh','重庆农村商业银行 重庆农商行 重庆农商 渝农商行'],
  ['重庆三峡银行','cqtg','ridge','053d71 1d77ac b5edff','16333d 286563 8cdac2','chongqingsanxia cqsxyh sanxia sxyh','三峡银行'],
  ['贵阳银行','gycb','blossom','821d29 ba3542 fbd799','242a46 3d5775 f7cdaa','guiyang gyyh','贵阳市商业银行 贵阳商行'],
  ['贵州银行','gzbank','ridge','841632 c73347 ffc1a6','241b25 533746 e6b984','guizhou gzyh',''],
  ['富滇银行','fdb','blossom','772328 ae3945 ffc68c','decfd0 fff1e9 b36770','fudian fdyh','昆明市商业银行',true],
  ['广发银行','cgb','ray','8b2122 c54a2b ffd692','2c2727 504349 ebc69a','guangfa gfyh gdb','广东发展银行 广发'],
  ['华夏银行','hxb','dragon','731d21 aa3833 f6d487','36353b 5c5760 c6c9d0','huaxia hxyh','华夏'],
  ['浙商银行','czbank','knot','841431 bd2341 ffaf86','251f26 58434c fbd38e','zheshang zsyh','浙商'],
  ['渤海银行','bohai','sail','0a3768 096493 a9df93','c9d6e7 effaff 346797','bohai bhyh cbhb','渤海',true],
  ['恒丰银行','hfb','grain','102c50 165c8d dcc286','292d35 4d5259 e5c483','hengfeng hfyh egbank','恒丰'],
  ['北京银行','bob','wall','8a1528 c62530 ffd68a','1d273a 3b4256 f1bd76','beijing bjyh','北京市商业银行 北京商行 北银'],
  ['上海银行','bos','bund','112e76 2062a7 efb06d','252538 443c5d d2c6f8','shanghai shyh','上海城市合作银行 上银'],
  ['江苏银行','jsbank','bridge','004171 1c6ca0 ffd270','d0d9db f2f9f8 36618b','jiangsu jsyh','',true],
  ['南京银行','njcb','blossom','961939 c83754 ffdaad','2d2631 5f354a f7c7c8','nanjing njyh','南京市商业银行 南京商行 南银'],
  ['宁波银行','nbbank','sun','914012 bc630b ffe798','2e2831 67473a ffd071','ningbo nbyh','宁波市商业银行 宁波商行'],
  ['杭州银行','hzbank','bridge','133772 3471aa a2cfff','143033 286160 a0e3c2','hangzhou hzyh','杭州市商业银行 杭州商行 杭银'],
  ['长沙银行','cscb','blossom','94162e d13342 f9a482','e4ccc3 fbf6eb b98b69','changsha csyh','长沙市商业银行 长沙商行',true],
  ['广州银行','gcb','city','831a32 c43854 ffb784','36262a 6a3a44 f1cda4','guangzhou gzyh','广州市商业银行 广州商行 广银'],
  ['西安银行','xab','wall','153977 206aba a3d3ff','33261f 684738 ffd691','xian xayh','西安市商业银行 西安商行'],
  ['徽商银行','hsbank','knot','87112b b63438 f6cb98','292839 49394e cccddf','huishang hsyh','徽商'],
  ['湖北银行','hbc','river','87062b c02248 f7b29c','302b38 584353 ffc68b','hubei hbyh',''],
  ['汉口银行','hkb','bridge','04436e 047b9c 88f3e5','142c48 365979 e7d09f','hankou hkyh','武汉市商业银行 武汉商行'],
  ['微众银行','webank','orbit','1c2734 334b64 e8c796','c5d5e7 f5f9ff 3e617d','weizhong wzyh','深圳前海微众银行 微众',true],
  ['网商银行','mybank','leaf','003c84 007dba 96f0fd','172d4b 354c79 94dce7','wangshang wsyh','浙江网商银行 网商'],
]
// The Dazhou rural commercial bank uses the Sichuan Rural Credit app.
export const bankBadges=additions.map(([name,id])=>[name,'logos/bank-'+(id==='dzrcb'?'scrcu':id)+'.jpg'])
const repeat=(n,f)=>Array.from({length:n},(_,i)=>f(i)).join('')
const line=(d,a=.5,w=1,c='url(#foil)')=>`<path fill="none" d="${d}" stroke="${c}" opacity="${a}" stroke-width="${w}" stroke-linecap="round"/>`
const solid=(d,a=.5,c='url(#foil)')=>`<path d="${d}" fill="${c}" opacity="${a}"/>`
const oval=(x,y,rx,ry,a=.5,w=1,c='url(#foil)')=>`<ellipse cx="${x}" cy="${y}" rx="${rx}" ry="${ry}" fill="none" stroke="${c}" opacity="${a}" stroke-width="${w}"/>`
const spin=(n,f)=>repeat(n,i=>`<g transform="rotate(${i*360/n})">${f(i)}</g>`)
function motif(kind,accent,light,credit){
 const wire=light?'#575d6b':'#ffffff'
 switch(kind){
 case 'ridge':{
    // Layered mountain silhouettes and a winding river in the foreground.
    const hills=['M-320 15l90 -80 45 22 86 -73 62 28 76 -74 70 73 55 -13 72 79 85 32',
      'M-320 45l90 -48 44 21 90 -81 25 30 87 -55 85 81 44 -17 62 42 100 -18',
      'M-320 72l64 -25 35 5 86 -44 79 28 82 -55 65 35 58 -14 88 56 88 -33']
    return oval(104,-94,66,66,.48,2)+
      '<circle cx="104" cy="-94" r="56" fill="url(#foil)" opacity=".65"/>'+
      hills.map((d,k)=>solid(d+'V100H-320Z',.10+k*.05)+repeat(7,i=>'<g transform="translate(0 '+(i*3.8)+')">'+line(d,i?.22:.72,i?1:2)+'</g>')).join('')+
      repeat(17,i=>line('M-156 '+(196+i*4)+' C-210 153 '+(180+i*4)+' 120 39 87 S13 45 107 33',.63,1.5))+
      repeat(8,i=>line('M-311 '+(100+i*9)+'h'+(243-i*17)+' M171 '+(87+i*8)+'h143',.40,1.1))
 }
 case 'river':
    return repeat(45,i=>line('M-302 '+(64+i*4)+' C-112 '+(-60+i*7)+' 38 '+(214-i*4)+' 281 '+(-96+i*5),.55,1.6))+
      repeat(17,i=>line('M-301 '+(95+i*3)+' Q-120 '+(202+i*4)+' 52 '+(82+i*6)+' T326 '+(70+i*3),.62,1.2,accent))+
      repeat(12,i=>oval(47,-60,59+i*6,59+i*6,.38,1.4))+
      solid('M-175 -72 Q-117 -123 -80 -82 Q-39 -140 10 -144 Q-35 -119 -72 -65 Q-118 -109 -175 -72Z',.83)
 case 'bridge':{
    const arc='M-295 44 Q-196 31 -129 -133 Q0 149 129 -133 Q196 31 295 44'
    return line(arc,.85,5)+line('M-300 60H300 M-300 72H300 M-129 -165V94 M129 -165V94',.9,5)+
      repeat(23,i=>line('M'+(i*11-121)+' 58V'+(8-141*((i*11-121)/129)**2),.65,1.6))+
      repeat(2,i=>line('M'+(i?-129:129)+' -129L'+(i?-233:233)+' 61',.8,2))+
      repeat(26,i=>line('M-287 '+(96+4*i)+'q85 -18 148 0t148 0t148 0t148 0',.54,1.15))
 }
 case 'blossom':
    return repeat(3,j=>'<g transform="scale('+(1-j*.22)+') rotate('+(j*34)+')">'+spin(5,()=>
      solid('M0 0C-172 -95 -117 -219 -26 -194L0 -168L26 -194C117 -219 172 -95 0 0Z',.19)+
      repeat(19,i=>line('M0 -21 Q'+(i*15-135)+' -128 '+(i*6-54)+' '+(-170-29*Math.abs(i-9)/9),.62,1.25)))+'</g>')+
      spin(21,()=>line('M0 0L6 -57',.74,1.8,accent)+'<circle cy="-55" r="4" fill="url(#foil)"/>')+oval(0,0,31,31,.85,3)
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
 default:throw Error('Unknown bank engraving: '+kind)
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
 const more=additions.map(([name,id,kind,debit,credit,terms,aliases,light=false])=>
   [name,id,kind,debit,credit,false,light,terms,aliases])
 library.bankNames=[...library.bankNames,...additions.map(row=>row[0])]
 library.bankAliases={}
 library.bankSearch={}
 const ids=new Set()
 for(const [bank,id,kind,debit,credit,lightDebit,lightCredit,terms,aliases] of [...banks,...more]){
    if(definitions[bank]||ids.has(id)||!library.logos[bank])throw Error('Invalid bank or missing badge: '+bank)
    ids.add(id)
    const [keywords,other]=originalTerms[id]||[terms,aliases]
    library.bankAliases[bank]=other.split(' ').filter(Boolean)
    library.bankSearch[bank]=[bank,other,id,keywords,keywords.split(' ')[0]+'yinhang'].join(' ')
    const variants=[]
    for(let i=0;i<2;i++){
        const light=i?lightCredit:lightDebit
        const file=`rzbank-${id}-${i?'credit':'debit'}.jpg`
        const svg=render(kind,i?credit:debit,light,!!i)
        await sharp(svg).jpeg({quality:originalTerms[id]?92:86,chromaSubsampling:'4:4:4',mozjpeg:false}).toFile(join(out,file))
        variants.push({file,light})
    }
    definitions[bank]=variants
 }
 if(new Set(library.bankNames).size!==ids.size||library.bankNames.some(name=>!definitions[name]))throw Error('Missing bank art')
 library.bankCards=definitions
}
