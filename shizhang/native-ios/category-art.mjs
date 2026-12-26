// Square artwork. UIKit clips the same continuous corners at every display size.
// Standalone SVGs keep the six reviewed designs at their original resolution.
import {join} from 'node:path'
import {fileURLToPath} from 'node:url'
import sharp from 'sharp'

const reviewed={Utensils:'meal',Delivery:'delivery',Coffee:'coffee',ShoppingBag:'shopping',Gamepad2:'game',Banknote:'salary'}
const source=key=>fileURLToPath(new URL('./category-icons/'+key+'.svg',import.meta.url))
export const categorySources=[fileURLToPath(import.meta.url),...Object.values(reviewed).map(source)]

const white='#fff',paper='url(#paper)',gold='url(#gold)',cream='#fff2c8',yellow='#ffda58',navy='#343668'
const blue='#3060c7',mint='#04ae87',red='#ef3f5f',violet='#7152dc',brown='#9e583b'
const palettes={
  sky:['#69d6ff','#2887f8','#2355da'], indigo:['#939bff','#536bea','#3547c4'],
  violet:['#c795ff','#9956ef','#6634cf'], grape:['#ed96ee','#c657d0','#9639b7'],
  berry:['#ff91b4','#fb577c','#e12d61'], red:['#ff9771','#fb5054','#df263a'],
  orange:['#ffbd64','#fb812d','#ed5322'], coffee:['#e5a677','#b16a44','#92432f'],
  jade:['#54e4bd','#10bb96','#039779'], teal:['#57dce5','#10afc4','#0788b3'],
  leaf:['#a6e668','#5abc54','#27a15e'], slate:['#a0aec7','#687899','#4a5776']
}
const gradient=(id,colors)=>'<linearGradient id="'+id+'" x1=".35" y1="0" x2=".52" y2="1">'+
  colors.map((c,i)=>'<stop offset="'+i/(colors.length-1)+'" stop-color="'+c+'"/>').join('')+'</linearGradient>'
const path=(d,c=paper)=>'<path fill="'+c+'" d="'+d+'"/>'
const line=(d,w=6,c=white)=>'<path fill="none" stroke="'+c+'" stroke-width="'+w+'" d="'+d+'"/>'
const rect=(x,y,w,h,r,c=paper)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'" fill="'+c+'"/>'
const dot=(x,y,r,c=white)=>'<circle cx="'+x+'" cy="'+y+'" r="'+r+'" fill="'+c+'"/>'
const oval=(x,y,w,h,c=white)=>'<ellipse cx="'+x+'" cy="'+y+'" rx="'+w+'" ry="'+h+'" fill="'+c+'"/>'
const turn=(a,body)=>'<g transform="rotate('+a+' 50 50)">'+body+'</g>'
const times=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
const spark=(x,y,r,c=cream)=>'<g transform="translate('+x+' '+y+') scale('+r/10+')">'+
  path('M0-10Q1-1 10 0Q1 1 0 10Q-1 1-10 0Q-1-1 0-10',c)+'</g>'
const heart=path('M50 84C42 77 13 58 13 38C13 16 38 12 50 28C62 12 87 16 87 38C87 58 58 77 50 84Z')
const check=c=>line('M35 49L46 61L67 38',8,c)
const coin=(x,y,r)=>dot(x,y,r,cream)+dot(x,y,r*.8,gold)+
  '<g transform="translate('+x+' '+y+') scale('+r/20+')">'+line('M-7-8L0 0L7-8M0 0V10M-6 1H6M-6 5H6',3.3,'#b86516')+'</g>'
const gift=path('M48 38C9 34 34 0 50 35C66 0 91 34 52 38Z',cream)+rect(20,42,60,40,7)+
  rect(14,34,72,18,5,white)+rect(20,52,60,4,0,'#ffd3ce')+rect(44,34,12,48,1,gold)
const shield=path('M50 12Q67 22 83 24C83 59 76 75 50 87C24 75 17 59 17 24Q33 22 50 12')
const bag=line('M38 32V22Q38 19 42 19H58Q62 19 62 22V32',6,cream)+rect(15,29,70,51,9)+
  path('M15 47Q50 60 85 47V54Q50 67 15 54Z','#b4cdf6')+rect(43,48,14,15,4,gold)
const badge=times(10,i=>turn(36*i,dot(50,24,11,white)))+dot(50,50,31,white)
const keyboard=rect(11,24,78,53,10)+times(2,j=>times(6,i=>rect(18+11*i,32+12*j,8,8,2,i===5&&j===0?red:blue)))+
  rect(27,57,46,9,3,blue)
const windowPane=rect(23,25,54,36,4,navy)+line('M30 54L42 43L49 50L64 35',5,'#76efda')+spark(70,30,9,yellow)
const receipt=path('M22 15L29 20L36 15L43 20L50 15L57 20L64 15L71 20L78 15V85L71 80L64 85L57 80L50 85L43 80L36 85L29 80L22 85Z')+
  line('M33 33H65M33 45H54M33 57H44',5,mint)+coin(67,65,18)
const car=rect(18,60,13,21,5,navy)+rect(69,60,13,21,5,navy)+
  path('M16 49L26 26Q28 20 36 20H64Q72 20 74 26L84 49V65H16Z')+
  path('M25 45L33 28H67L75 45Z',navy)+rect(12,43,76,28,10)+
  dot(26,56,6,gold)+dot(74,56,6,gold)+line('M42 59H58',6,blue)
const tram=line('M35 67L24 84M65 67L76 84M30 77H70',6,cream)+rect(20,14,60,57,12)+
  rect(27,26,46,23,5,navy)+rect(46,25,6,25,1,white)+rect(39,19,22,4,2,blue)+
  dot(33,60,5,gold)+dot(67,60,5,gold)
const drawings={
  CupSoda:['berry',line('M55 34L64 15L76 12',6,cream)+path('M22 34H78L70 81Q69 86 62 86H38Q31 86 30 81Z')+
    rect(17,29,66,10,5,white)+path('M32 48Q41 43 50 48T68 48L63 79H37Z',gold)+
    dot(42,71,3.3,navy)+dot(51,65,3.3,navy)+dot(58,73,3.3,navy)+spark(78,54,9)],
  TramFront:['sky',tram],
  Cookie:['coffee',path('M80 55Q86 57 85 61A37 37 0 1 1 44 14Q47 34 61 31Q59 49 80 55Z',gold)+
    path('M80 49Q86 50 84 55A36 36 0 1 1 45 14Q47 32 62 29Q62 46 80 49Z',cream)+
    [[30,39],[46,50],[62,65],[29,61],[70,17],[82,33]].map(([x,y])=>dot(x,y,5,brown)).join('')],
  Clapperboard:['grape',rect(16,37,68,45,8)+path('M43 48L63 59L43 71Z',violet)+
    '<g transform="rotate(-15 17 37)">'+rect(15,23,70,15,4,white)+times(3,i=>path('M'+(24+i*20)+' 23h9l-8 15h-9Z',navy))+'</g>'],
  Bot:['violet',line('M50 28V18',6)+dot(50,16,6,yellow)+rect(10,40,80,22,9,cream)+rect(17,25,66,52,16)+
    rect(24,34,52,31,12,navy)+line('M39 45V53M61 45V53',6,'#86fff5')+spark(79,22,10)],
  BadgeCheck:['indigo',badge+check(blue)],
  Laptop:['indigo',rect(16,18,68,52,8)+windowPane+path('M16 64H84L91 75Q91 81 85 81H15Q9 81 9 75Z')+rect(40,70,20,5,2,blue)],
  House:['teal',rect(23,38,54,44,6)+path('M9 43L45 14Q50 10 55 14L91 43L83 52L50 26L17 52Z',cream)+
    path('M22 49L50 24L78 49Z')+rect(40,53,20,29,5,gold)+dot(54,68,2,brown)],
  Carrot:['leaf',path('M57 38Q44 10 57 10Q66 10 65 27Q77 3 86 16Q91 23 72 33Q95 27 89 41Q83 48 57 38Z',cream)+
    path('M15 78Q24 34 43 29Q60 25 71 44Q82 65 23 86Q12 89 15 78Z',gold)+line('M32 39L43 50M54 71L46 63M21 66L28 72',5,cream)],
  HeartPulse:['red',heart+line('M21 48H37L44 35L54 61L61 48H79',5.5,red)],
  Gift:['berry',gift], Welfare:['violet',gift+spark(81,24,12,yellow)],
  BookOpen:['sky',path('M12 25Q33 19 50 30Q67 19 88 25V79Q66 72 50 83Q34 72 12 79Z','#c8ddff')+
    path('M15 19Q31 14 47 24V74Q31 64 15 69ZM85 19Q69 14 53 24V74Q69 64 85 69Z')+
    line('M24 34L38 37M24 46L38 49',4,blue)+path('M61 20L74 18V45L67 40L61 45Z',gold)],
  Ellipsis:['slate',rect(12,23,76,54,19)+times(3,i=>dot(32+18*i,50,6,'#596991'))],
  ChartNoAxesCombined:['orange',rect(16,58,15,23,4)+rect(42,48,15,33,4)+rect(68,35,15,46,4)+
    line('M16 44L37 29L49 35L77 16M63 16H78V29',6,cream)],
  Luggage:['teal',line('M40 29V15H60V29M33 78V85M67 78V85',6,navy)+rect(20,24,60,56,10)+
    line('M34 34V69M48 34V69',5,'#6fccda')+turn(15,rect(54,32,21,18,4,gold))+spark(65,48,8)],
  SoapDispenserDroplet:['teal',line('M47 37V17H67L74 23M36 29H58',7,cream)+rect(20,34,55,50,12)+
    path('M47 43Q25 70 47 73Q69 70 47 43Z','#2bbcd5')+dot(76,37,5,cream)+dot(84,51,4,cream)],
  Shirt:['grape',path('M13 30L36 17Q50 36 64 17L87 30L81 49L71 45V82H29V45L19 49Z')+
    line('M36 19Q50 39 64 19',6,cream)+path('M52 45H66V56L59 61L52 56Z','#d575c8')],
  Sparkles:['berry',spark(44,53,38,white)+spark(75,24,17,yellow)+spark(78,73,12,cream)+dot(20,22,4,white)],
  Wifi:['sky',line('M14 37Q50 6 86 37M26 52Q50 31 74 52M38 66Q50 56 62 66',9)+dot(50,79,6,yellow)],
  PawPrint:['coffee',path('M50 44C38 44 12 74 28 81Q35 85 50 79Q65 85 72 81C88 74 62 44 50 44Z')+
    oval(21,44,8,11,cream)+oval(38,28,9,13)+oval(62,28,9,13)+oval(79,44,8,11,cream)],
  Dumbbell:['jade',turn(-33,rect(11,44,78,12,5,cream)+rect(20,25,14,50,6)+rect(66,25,14,50,6)+
    rect(9,34,9,32,4)+rect(82,34,9,32,4))+spark(32,21,11,yellow)],
  CarFront:['sky',car], Keyboard:['indigo',keyboard],
  Palette:['violet',path('M51 13C3 13 1 83 46 86Q59 86 55 72C49 55 87 77 87 48C87 28 71 13 51 13Z')+
    dot(28,56,7,blue)+dot(33,35,7,red)+dot(54,28,7,gold)+dot(72,42,7,mint)+dot(40,70,5,violet)],
  Baby:['orange',dot(18,53,10,cream)+dot(82,53,10,cream)+dot(50,50,34,paper)+line('M49 18Q62 24 51 31Q45 33 43 28',5,brown)+
    dot(36,50,4,brown)+dot(64,50,4,brown)+line('M41 62Q50 72 59 62',4.5,brown)+oval(29,60,5,3,'#ffafa0')+oval(71,60,5,3,'#ffafa0')],
  BriefcaseBusiness:['indigo',bag], Freelance:['jade',bag+coin(72,67,17)],
  CloudCog:['indigo',path('M26 76C6 76 3 42 24 38C29 8 68 9 74 38C98 43 93 76 73 76Z')+
    line('M36 42L26 52L36 62M64 42L74 52L64 62M54 38L46 66',5.5,blue)],
  Landmark:['orange',path('M11 33L50 12L89 33V39H11Z')+dot(50,28,5,gold)+times(4,i=>rect(21+16*i,43,10,28,2))+
    rect(14,73,72,9,3,cream)],
  ShieldCheck:['sky',shield+check(blue)],
  Mail:['red',rect(20,15,60,70,9,cream)+path('M20 29Q50 52 80 29V36Q50 60 20 36Z',red)+coin(50,49,16)],
  Wrench:['teal',path('M79 44Q90 54 72 60L59 57L35 82C24 93 9 76 19 66L43 41C35 22 53 8 69 15L54 30L68 45L83 29Q87 34 79 44Z')+
    dot(28,73,5,mint)],
  MailOpen:['red',path('M14 38L50 13L86 38V79H14Z','#bd2d42')+rect(26,18,48,49,6,cream)+
    coin(50,36,14)+path('M14 37L50 60L86 37V80H14Z',white)+path('M14 80L50 53L86 80Z',cream)],
  Wallet:['teal',turn(-12,rect(23,19,57,40,6,cream))+rect(14,30,72,51,9)+rect(56,43,33,24,7,gold)+dot(66,55,4,brown)],
  Repeat:['sky',line('M20 46Q20 29 36 29H78L65 16M80 54Q80 71 64 71H22L35 84',9)+
    line('M78 29L65 42M22 71L35 58',9,cream)],
  ReceiptText:['jade',receipt],
  Store:['orange',rect(19,37,62,45,5)+rect(28,52,19,30,3,blue)+rect(53,52,19,16,3,gold)+
    times(5,i=>path('M'+(20+i*12)+' 19h12l'+(i-1.5)*4+' 17a8 9 0 0 1-16 0Z',i%2?red:white))],
  BadgePercent:['violet',badge+line('M38 63L62 37',6,violet)+dot(38,38,6,violet)+dot(62,62,6,violet)],
  QrCode:['jade',rect(14,14,72,72,12)+[[23,23],[54,23],[23,54]].map(([x,y])=>rect(x,y,23,23,4,mint)+rect(x+7,y+7,9,9,1,white)).join('')+
    path('M54 54H62V62H54ZM69 54H77V69H69ZM54 69H69V77H54Z',mint)],
  CirclePlus:['jade',dot(50,50,36,paper)+line('M33 50H67M50 33V67',9,mint)],
  // Common individual purchases and account operations.
  Heart:['berry',heart+spark(72,28,13,yellow)],
  ArrowRightLeft:['indigo',line('M17 34H82L66 18M82 66H17L33 82',9)+line('M82 34L66 50M17 66L33 50',9,cream)],
  Refund:['teal',line('M42 18L20 40L42 60M24 40H60C92 40 92 77 61 77H42',10)],
  CreditCard:['indigo',turn(-9,rect(12,22,76,56,9)+rect(12,34,76,10,0,navy)+rect(22,52,19,15,3,gold)+line('M55 62H76',5,blue))],
  Coins:['orange',rect(14,39,52,38,8,cream)+oval(40,39,26,9,white)+line('M16 51Q40 62 63 51M16 63Q40 73 63 63',4,'#eaae40')+coin(62,48,25)],
  Zap:['orange',path('M56 9L17 58H45L40 91L84 39H57L63 9Z')],
  Droplet:['sky',path('M50 10Q19 42 19 58C19 97 81 97 81 58Q81 42 50 10Z')+line('M32 58Q32 68 43 73',6,'#75c8ff')],
  ShoppingCart:['orange',line('M12 21H23L34 65H73',7,cream)+path('M23 32H89L75 60H30Z')+dot(39,78,7)+dot(69,78,7)+spark(69,24,14)],
  Package:['coffee',path('M14 30L50 13L86 30V69L50 87L14 69Z',cream)+path('M14 30L50 13L86 30L50 48Z',white)+
    path('M50 48L86 30V69L50 87Z',gold)+path('M29 23L40 18L75 36V53L63 58V40Z',brown)],
  Bus:['teal',tram], TrainFront:['indigo',tram], CarTaxiFront:['orange',car+rect(40,13,20,8,3,navy)],
  Plane:['sky',turn(40,path('M45 14Q50 6 55 14L57 40L88 56V64L57 57L56 75L67 83V88L50 85L33 88V83L44 75L43 57L12 64V56L43 40Z'))],
  Apple:['red',path('M50 30C9 7 6 66 33 83Q39 87 50 82C81 99 109 9 50 30Z')+path('M50 26Q51 9 72 11Q69 28 50 26Z','#a3ee81')+
    line('M36 37Q28 39 28 50',5,'#ffb8aa')],
  Leaf:['jade',path('M17 62Q12 25 83 14Q85 86 34 78L69 31L27 72L15 85L11 81L22 68Z')],
  CookingPot:['orange',rect(18,44,64,36,11)+line('M13 49H84M19 35H81M44 26H56',8,cream)+spark(73,25,13)],
  Soup:['red',path('M12 44H88Q84 74 64 75V81H36V75Q16 74 12 44Z')+
    line('M12 44H88M29 32Q24 25 30 18M48 32Q43 25 49 18M63 38L85 16',5,cream)],
  Camera:['slate',rect(12,29,76,52,10)+rect(30,19,40,21,5)+dot(50,54,21,navy)+dot(50,54,14,blue)+dot(45,48,5)+dot(77,38,4,gold)],
  Smartphone:['sky',rect(28,11,44,78,9)+rect(33,16,34,63,5,navy)+rect(43,14,14,5,2)+spark(50,47,16,yellow)],
  Clock:['sky',dot(50,50,36,paper)+line('M50 26V50L66 60',7,blue)+dot(50,50,5,gold)],
  Film:['grape',rect(12,22,76,56,6)+times(5,i=>rect(19+i*14,27,7,6,1,violet)+rect(19+i*14,67,7,6,1,violet))+
    path('M42 36L65 50L42 64Z',violet)],
  Calendar:['red',rect(17,22,66,60,9)+line('M17 39H83',5,'#ffafad')+line('M32 16V30M68 16V30',6,navy)+
    times(6,i=>dot(34+16*(i%3),53+15*Math.floor(i/3),5,i===4?red:'#a5a5d0'))]
}

function svgTile(palette,body){
  const defs=gradient('base',palettes[palette])+gradient('paper',[white,'#fffdfb','#ffebdb'])+gradient('gold',['#ffe771','#ff9e17'])
  return Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="180" height="180" viewBox="0 0 100 100" stroke-linecap="round" stroke-linejoin="round">'+
    '<defs>'+defs+'</defs>'+rect(0,0,100,100,0,'url(#base)')+body+'</svg>')
}

// A symbol can have different meanings. In particular, delivery and cycling
// share a catalog mark but must not share the motor scooter illustration.
const overrides={'外卖':'Delivery','外快':'Freelance','福利':'Welfare','退款':'Refund','还款':'CreditCard',
  '银行卡':'CreditCard','储蓄卡':'CreditCard','信用卡':'CreditCard','现金':'Banknote','电子钱包':'Wallet',
  '余额':'Wallet','补贴':'Coins','红包':'MailOpen','报销款':'ReceiptText','存款':'Coins'}
export async function writeCategoryArt(out,m,symbols){
  const files=new Map()
  m.tiles={}
  const paletteByColor=new Map()
  for(const label of [...m['支出'],...m['收入']]){
    const mark=overrides[label]||m.marks[label]
    const base=drawings[mark]?.[0]||({Utensils:'orange',ShoppingBag:'berry',Gamepad2:'violet',Banknote:'jade'})[mark]
    if(base&&!paletteByColor.has(m.colors[label]))paletteByColor.set(m.colors[label],base)
  }
  for(const [label,mark] of Object.entries({...m.marks,...overrides})){
    if(m.logos[label])continue
    const original=reviewed[mark],custom=drawings[mark]
    let key=mark,input
    if(original)input=source(original)
    else if(custom)input=svgTile(...custom)
    else{
      // Keep the fine-grained subject of the catalog symbol. Thicken the
      // foreground and tint its enclosed shapes for 18–24 pt calendar cells.
      const paths=symbols.get(mark)
      if(!paths)throw new Error('Missing category symbol '+mark)
      const base=paletteByColor.get(m.colors[label])||'indigo'
      key=base+'-'+mark
      input=svgTile(base,'<g transform="translate(8 8) scale(3.5)" color="white" stroke="white" stroke-width="2.55" fill="white" fill-opacity=".24">'+paths+'</g>')
    }
    const name='rztile-'+key
    files.set(name,input)
    m.tiles[label]=name
  }
  for(const [name,input] of files)await sharp(input).png().toFile(join(out,name+'.png'))
  return files.size
}
