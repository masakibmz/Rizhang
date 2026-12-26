import {Capacitor} from '@capacitor/core'
import {Filesystem,Directory,Encoding} from '@capacitor/filesystem'
import {Share} from '@capacitor/share'
import {checkBook,emptyBook,blankRecord,localDate,shift,now,compare} from './ledger.js'

const local=window.webkit?.messageHandlers?.ledger
export const bridge=local?params=>local.postMessage(params):null
export const native=!!bridge||Capacitor.isNativePlatform()
export let glass=false
export async function startUI(){
  if(!bridge)return
  try{glass=await bridge({op:'start'})}catch{glass=false}
}
const opts={directory:Directory.LibraryNoCloud,encoding:Encoding.UTF8}
const slot=n=>'ledger-'+(n%2)+'.json'
// 桌面预览与手机文件分开，两个版本交替写入，写入后再读回核对。
async function browserSlot(name,value){
  return new Promise((resolve,reject)=>{
    const db=indexedDB.open('shizhang',1)
    db.onupgradeneeded=()=>db.result.createObjectStore('snapshots')
    db.onerror=()=>reject(db.error)
    db.onsuccess=()=>{
      const tx=db.result.transaction('snapshots',value?'readwrite':'readonly')
      const store=tx.objectStore('snapshots')
      const req=value?store.put(value,name):store.get(name)
      tx.oncomplete=()=>{db.result.close();resolve(req.result)}
      tx.onabort=()=>{db.result.close();reject(tx.error)}
    }
  })
}
async function read(path){
  if(bridge){const str=await bridge({op:'read',path});return str===''?undefined:str}
  return native?(await Filesystem.readFile({...opts,path})).data:browserSlot(path)
}
export async function loadBook(){
  let names=[slot(0),slot(1)]
  if(native&&!bridge){
    await Filesystem.writeFile({...opts,path:'format.txt',data:'shizhang-v1',recursive:true})
    const {files}=await Filesystem.readdir({directory:opts.directory,path:'.'})
    names=names.filter(name=>files.some(f=>f.name===name))
  }
  const valid=[]
  let damaged=false
  for(const name of names){
    try{
      const saved=await read(name)
      if(saved!==undefined)valid.push(checkBook(JSON.parse(saved)))
    }catch{damaged=true}
  }
  if(!valid.length&&damaged) throw Error('本地文件无法读取，已停止写入。请保留 App，检查剩余空间并重试。')
  const book=valid.sort((a,b)=>b.revision-a.revision)[0]||emptyBook()
  book.rows.sort(compare)
  return {book,damaged}
}
export async function saveBook(book){
  const path=slot(book.revision), data=JSON.stringify(book)
  if(bridge)await bridge({op:'write',path,data})
  else if(native) await Filesystem.writeFile({...opts,path,data,recursive:true})
  else await browserSlot(path,data)
  if((await read(path))!==data)throw Error('存储校验失败，未更新账本')
}
export async function sendFile(name,data){
  if(bridge)return bridge({op:'share',path:name,data})
  if(native){
    const file=await Filesystem.writeFile({path:name,directory:Directory.Cache,encoding:Encoding.UTF8,data})
    try{await Share.share({files:[file.uri],title:name})}
    finally{await Filesystem.deleteFile({path:name,directory:Directory.Cache}).catch(()=>{})}
  }else{
    const a=document.createElement('a')
    a.href=URL.createObjectURL(new Blob([data],{type:name.endsWith('json')?'application/json':'text/csv;charset=utf-8'}))
    a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000)
  }
  return true
}
export function example(){
  const today=localDate()
  const book=emptyBook()
  book.budget=420000
  book.rows=[
    [0,'12:32','餐饮','午餐',3250,'微信支付','照烧鸡腿饭'],
    [0,'09:15','咖啡','',1680,'支付宝','冰拿铁'],
    [0,'08:40','交通','地铁',400,'支付宝',''],
    [1,'20:45','购物','日用',12900,'招商银行','生活用品'],
    [1,'18:03','餐饮','晚餐',4650,'微信支付',''],
    [2,'12:30','餐饮','午餐',2800,'支付宝',''],
    [2,'09:20','工资','',920000,'招商银行','本月工资','收入'],
    [3,'12:30','购物','衣服',32800,'支付宝',''],
    [4,'18:42','娱乐','电影',7800,'微信支付',''],
    [5,'11:25','居家','房租',118000,'招商银行',''],
    [6,'14:25','交通','高铁',17200,'支付宝',''],
    [7,'18:12','餐饮','晚餐',8680,'微信支付','']
  ].map(([delta,time,category,sub,amount,from,note,type='支出'])=>({...blankRecord(type),date:shift(today,-delta)+' '+time+':00',category,sub,amount,from,note}))
  // Fictional records for the preview and device review only.
  const samples=[
    ['交通','出行',1360],['居家','水电',6900],['娱乐','电影',4680],['购物','书店',8290],
    ['学习','课程',22000],['餐饮','早餐',1050],['咖啡','',2300],['运动','健身',18900]
  ]
  for(let i=9;i<=26;i+=2){
    const [category,sub,amount]=samples[(i+1)%samples.length]
    book.rows.push({...blankRecord(),date:shift(today,-i)+' 14:25:00',category,sub,amount,from:'支付宝'})
  }
  for(let i=1;i<6;i++){
    const d=new Date(today+'T12:00:00');d.setDate(1);d.setMonth(d.getMonth()-i)
    for(const [type,amount,category] of [['支出',[0,386500,428800,271000,567800,346000][i],'居家'],['收入',[0,760000,810000,681000,920000,860000][i],'工资']]){
      book.rows.push({...blankRecord(type),date:localDate(d)+' 08:30:00',amount,category,from:'招商银行'})
    }
  }
  book.rows.sort(compare)
  return book
}
