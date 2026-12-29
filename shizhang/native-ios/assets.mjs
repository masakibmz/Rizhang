import {readFileSync,writeFileSync,mkdirSync,existsSync,statSync} from 'node:fs'
import vm from 'node:vm'
import {join,resolve} from 'node:path'
import sharp from 'sharp'
import {artworkSource,bankBadges,writeBankArt} from './bank-art.mjs'
import {categorySources,writeCategoryArt} from './category-art.mjs'
const out=process.argv[2],web=resolve('../banmei-web/dist')
mkdirSync(out,{recursive:true})
const files=['brands','catalogue','accounts','wallet','card-effects','report']
// Stable publisher IDs keep saved choices independent of display order.
const covers=[
 20841,20419,20450,20531,20503,19534,19530,19497,19401,19488,20460,19528,20048,19435,19487,19520,
 28427,21703,24840,24847,24494,28864,28320,25523,26296,24686,24011,24191,26804,27100,28127
].map(n=>({id:'wuwa-'+n,group:'鸣潮',file:'rzcover-wuwa-'+n+'.jpg',thumb:'rzthumb-wuwa-'+n+'.jpg'}))
const coverFile=design=>resolve('native-ios/covers',design.file)
const read=f=>readFileSync(join(web,f),'utf8')
const sources=[...files.map(x=>join(web,x+'.js')),join(web,'categories.svg'),join(web,'grain.svg'),process.argv[1],artworkSource,...categorySources]
const target=join(out,'RZLibrary.json')
const data=vm.runInNewContext(files.map(x=>read(x+'.js')).join('\n')+'\n;({library,dialPalette,spend,income,brandAssets,accountTypes,bankNames,cardPaint,gameLibrary,seededGames,passArt,autoArt,chip,seal:0})',
 {localStorage:{getItem(){return null}}},{timeout:5000})
const logos=Object.fromEntries([...data.brandAssets,...bankBadges]),images=[...new Set(Object.values(logos))]
logos['Apple Developer']=logos['Apple One']
const key=JSON.stringify([...sources,...covers.map(coverFile),...images.map(f=>join(web,f))].map(f=>statSync(f).mtimeMs))
const cached=join(out,'manifest.cache')
if(existsSync(target)&&existsSync(cached)&&readFileSync(cached,'utf8')===key){
 const {tiles,bankCards,logos:badges}=JSON.parse(readFileSync(target,'utf8'))
 if(tiles&&bankCards&&covers.every(c=>existsSync(join(out,c.thumb)))&&
    Object.values(bankCards).flat().every(c=>existsSync(join(out,c.file)))&&
    [...new Set([...Object.values(tiles),...Object.values(badges)])].every(name=>existsSync(join(out,name+'.png'))))process.exit(0)
}
const {library,accountTypes,bankNames,cardPaint,gameLibrary,seededGames}=data
const m={accountTypes,bankNames,paint:cardPaint.map(x=>parseInt(x.slice(1),16)),gameLibrary,seededGames,marks:{},colors:{},logos:{},tints:{},subs:{},keywords:{}}
// Both speech parsers use the same catalogue keys. Do not add homophones
// to general keyword scoring: an OCR merchant or a book title is not a game.
const gameNames={
 '鸣潮':'明朝 明潮 鸣朝 鸣超 鸣巢 wuwa wutheringwaves',
 '绝区零':'绝区 绝区0 绝区灵 绝区玲 zzz zenlesszonezero',
 '燕云十六声':'燕云 燕云16声 烟云 烟云十六声 燕云十六生 wherewindsmeet',
 '无畏契约':'瓦 打瓦 瓦罗兰特 瓦洛兰特 valorant',
 '原神':'原神手游 原神游戏 genshin genshinimpact',
 '星穹铁道':'星铁 崩铁 崩坏星穹铁道 星穹 铁道 hsr honkaistarrail',
 '王者荣耀':'王者 王者农药 农药 honorofkings hok',
 '游戏王':'yugioh ygo', '明日方舟':'方舟 舟游 arknights',
 '崩坏3':'崩三 崩崩崩 崩坏三 崩3 hi3', '无限暖暖':'无暖 暖暖 infinitynikki',
 '光遇':'光遇手游 sky光遇', '火影忍者手游':'火影 火影手游 火影忍者',
 '金铲铲之战':'金铲铲 铲铲 金铲铲之站', '英雄联盟手游':'联盟手游 英雄联盟 lol手游 lolm wildrift',
 '和平精英':'吃鸡 和平暖暖', '三角洲行动':'三角洲 三角州 三角州行动 三角粥 deltaforce',
 '决战平安京':'平安京', '阴阳师':'痒痒鼠 yys', '我的世界':'minecraft mc',
 '忍者必须死3':'忍三 忍3 忍者必须死三', '重返未来1999':'重返未来 重返未来一九九九',
 '尘白禁区':'尘白', '碧蓝航线':'碧蓝 舰B azurlane', '迷你世界':'迷你世界手游',
 '第五人格':'第五 第5人格 idv', '蛋仔派对':'蛋仔 蛋崽派对', '荒野乱斗':'荒野乱斗手游 brawlstars',
 '部落冲突':'部落冲突手游 coc', '穿越火线枪战王者':'穿越火线 穿越火线手游 cf手游 cfm cf',
 '元梦之星':'元梦 圆梦之星', '炉石传说':'炉石 hearthstone', 'FC足球世界':'fc足球 fifa足球世界',
 'QQ飞车':'qq飞车手游 扣扣飞车', '永劫无间手游':'永劫 永劫无间 永劫手游',
 '逆水寒手游':'逆水寒', '梦幻西游':'梦幻手游 梦幻西游手游',
 '恋与深空':'恋深 恋与', '王者万象棋':'万象棋', '星露谷物语':'星露谷 stardewvalley',
}
const titles={}
for(const title of gameLibrary){
 for(const name of [title,...(gameNames[title]||'').split(' ').filter(Boolean)]){
    const word=name.toLowerCase()
    if(titles[word]&&titles[word]!==title)throw new Error('Duplicate game alias: '+word)
    titles[word]=title
 }
}
// Longest first: 王者万象棋 / 王者, 三角洲行动 / 三角洲. Bound Latin
// abbreviations and trailing numerals so "mc" in a brand or "崩30" cannot match.
const pattern=Object.keys(titles).sort((a,b)=>b.length-a.length).map(word=>{
 const start=/^[a-z]/.test(word)?'(?<![a-z])':''
 const end=word==='游戏王'?'(?!者)':/[a-z]$/.test(word)?'(?![a-z])':/\d$/.test(word)?'(?![0-9])':''
 return start+word.replace(/[.*+?^${}()|[\]\\]/g,'\\$&')+end
}).join('|')
m.voiceGames={titles,pattern:'(?i)'+pattern,
 cues:'游戏 充值 冲值 充了 冲了 充钱 冲钱 氪 月卡 通行证 皮肤 战令 抽卡 点券 礼包 首充 续费'.split(' '),
 guarded:'农药 吃鸡 第五 铁道 暖暖 碧蓝'.split(' '),
 standalone:'明朝 烟云 王者 瓦 方舟 火影 三角洲'.split(' '),
 corrections:'明朝 明潮 鸣朝 鸣超 鸣巢 绝区灵 绝区玲 烟云 烟云十六声 燕云十六生 三角州 三角州行动'.split(' ')}
m.dialPalette=data.dialPalette.map(x=>parseInt(x.slice(1),16))
m.dialOrder=Object.fromEntries(library.flatMap((g,id)=>g?[[g.name,id]]:[]))
for(const t of ['spend','income']){
 const a=t==='income'?1:0
 m[a?'收入':'支出']=[...new Set([...data[t].map(i=>library[i].name),...library.filter(g=>g&&(g.type===2||g.type===a)).map(g=>g.name)])]
}
for(const g of library.filter(Boolean)){
 m.marks[g.name]=g.mark;m.colors[g.name]=parseInt(g.color.slice(1),16)
 m.subs[g.name]=g.items.map(x=>x.label)
 for(const {label,icon,hints} of g.items){
    m.marks[label]??=icon;m.colors[label]??=m.colors[g.name]
    if(hints)m.keywords[label]=hints
 }
}
for(const [a,b] of Object.entries({'三餐':'餐饮','饮料':'饮品','住房':'居家','冰美式':'咖啡','拿铁':'咖啡','电影票':'电影','电器数码':'数码','衣服':'衣饰','话费网费':'通讯','付费会员':'会员订阅','其它':'其他','转账':'转出','还款':'转出'})){
 m.marks[a]=m.marks[b]||'ArrowRightLeft';m.colors[a]=m.colors[b]||0x4779cc
}
const svg=(body,w,h)=>Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'" viewBox="0 0 376 234">'+body+'</svg>')
const symbols=new Map()
for(const item of read('categories.svg').matchAll(/<symbol id="([^"]+)"[^>]*>(.*?)<\/symbol>/gs)){
 const [,name,paths]=item
 if(name.startsWith('logo-'))continue
 symbols.set(name,paths)
 await sharp(Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="84" height="84" fill="none" stroke="black" stroke-width="1.84" stroke-linecap="round" stroke-linejoin="round">'+paths+'</svg>')).png().toFile(join(out,'rz-'+name+'.png'))
}
for(const [i,f] of images.entries()){
 const img=sharp(join(web,f),{density:160}),name='bm'+i
 const buffer=await img.resize(108,108,{fit:'contain',background:'#0000'}).ensureAlpha().raw().toBuffer()
 let bins=Array.from({length:36},()=>[0,0,0,0])
 for(let j=0;j<buffer.length;j+=4){
  const r=buffer[j],g=buffer[j+1],b=buffer[j+2],hi=Math.max(r,g,b),lo=Math.min(r,g,b),c=hi-lo
  if(c<38||buffer[j+3]<128)continue
  const h=((hi===r?(g-b)/c:hi===g?2+(b-r)/c:4+(r-g)/c)*60+360)%360
  const x=(j/4%108)/108-.5,y=Math.floor(j/432)/108-.5,w=Math.pow(c/255,1.5)*Math.exp(-6*(x*x+y*y))
  const p=bins[Math.round(h/10)%36];p[0]+=w;p[1]+=r*w;p[2]+=g*w;p[3]+=b*w
 }
 const p=bins.sort((a,b)=>b[0]-a[0])[0]
 let [r,g,b]=p[0]>2?p.slice(1).map(v=>Math.round(v/p[0])):[65,71,92]
 if((r*2+g*5+b)>1020){r=Math.round(r*.83);g=Math.round(g*.83);b=Math.round(b*.83)}
 const tint=r*65536+g*256+b
 for(const [label,file] of Object.entries(logos))if(f===file){m.logos[label]=name;m.tints[label]=tint}
 await sharp(buffer,{raw:{width:108,height:108,channels:4}}).png().toFile(join(out,name+'.png'))
}
for(let i=0;i<8;i++){
 const art=i<6?data.passArt(i):data.autoArt(i===6?1:2)
 const inner=art.slice(art.indexOf('>')+1,art.lastIndexOf('</svg>'))
 await sharp(svg(inner,1128,702)).png().toFile(join(out,'card-'+i+'.png'))
}
await sharp(Buffer.from(data.chip.replace('<svg ','<svg xmlns="http://www.w3.org/2000/svg" width="144" height="108" '))).png().toFile(join(out,'chip.png'))
await sharp(Buffer.from(read('grain.svg'))).resize(660,265,{fit:'fill'}).png().toFile(join(out,'grain.png'))
for(const f of ['lucide-license.txt','lobe-icons-license.txt'])writeFileSync(join(out,f),read(f))
await writeBankArt(out,m)
m.cardDesigns=covers
for(const design of covers){
 await sharp(coverFile(design)).resize(384).jpeg({quality:85}).toFile(join(out,design.thumb))
}
const tiles=await writeCategoryArt(out,m,symbols)
writeFileSync(target,JSON.stringify(m));writeFileSync(cached,key)
console.log('Bundled',Object.keys(m.subs).length,'categories,',tiles,'illustrations,',images.length,'offline brand images and 8 wallet designs')
