import {readFileSync,writeFileSync,mkdirSync,existsSync,statSync} from 'node:fs'
import vm from 'node:vm'
import {join,resolve} from 'node:path'
import sharp from 'sharp'
import {artworkSource,writeBankArt} from './bank-art.mjs'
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
const logos=Object.fromEntries(data.brandAssets),images=[...new Set(Object.values(logos))]
logos['Apple Developer']=logos['Apple One']
const key=JSON.stringify([...sources,...covers.map(coverFile),...images.map(f=>join(web,f))].map(f=>statSync(f).mtimeMs))
const cached=join(out,'manifest.cache')
if(existsSync(target)&&existsSync(cached)&&readFileSync(cached,'utf8')===key){
 const {tiles}=JSON.parse(readFileSync(target,'utf8'))
 if(tiles&&covers.every(c=>existsSync(join(out,c.thumb)))&&[...new Set(Object.values(tiles))].every(name=>existsSync(join(out,name+'.png'))))process.exit(0)
}
const {library,accountTypes,bankNames,cardPaint,gameLibrary,seededGames}=data
const m={accountTypes,bankNames,paint:cardPaint.map(x=>parseInt(x.slice(1),16)),gameLibrary,seededGames,marks:{},colors:{},logos:{},tints:{},subs:{},keywords:{}}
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
