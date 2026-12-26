import React,{useState,useEffect,useLayoutEffect,useRef} from 'react'
import {createRoot} from 'react-dom/client'
import {ReceiptText,CalendarDays,ChartNoAxesCombined,ChartColumn,Wallet,Plus, List,Settings} from 'lucide-react'
import {bridge,glass,startUI,native,loadBook,saveBook,example} from './data'
import {localDate,compare,emptyBook,now} from './ledger'
import {Modal,Records} from './ui'
import {Entry,Detail} from './Entry'
import {Page,Panel} from './Pages'
import Transfer from './Transfer'
import './pages.css'
import Home from './Home'
import './style.css'
import './sheets.css'
import './finish.css'
import {exercise} from '../tests/review'
import {installGlass} from './glass'

let review='',demo=!native&&new URLSearchParams(location.search).has('demo')
const tabs=[['账单',ReceiptText],['日历',CalendarDays],['报告',ChartColumn],['钱包',Wallet]]
function App({initial,damaged}){
  const [book,setBook]=useState(initial)
  const [day,setDay]=useState(localDate)
  const view=review.split('-')[1]
  const [tab,change]=useState(({calendar:1,report:2,wallet:3})[view]||0)
  const [hide,toggle]=useState(false)
  const [stack,layers]=useState([])
  useEffect(()=>{
    if(!review)return
    if(view==='test'){exercise();return}
    if(['entry','settings','search','data','detail'].includes(view)){
      const id=setTimeout(()=>layers([{name:view==='entry'?'edit':view,data:view==='detail'?initial.rows[0]:undefined}]),550)
      return ()=>clearTimeout(id)
    }
  },[])
  const [toast,say]=useState(damaged?'已读取上一个有效版本，请先备份。':'')
  const [busy,setBusy]=useState(false)
  const [saved,flash]=useState(false)
  const lock=useRef(false)
  const [night,setNight]=useState(()=>matchMedia('(prefers-color-scheme:dark)').matches)
  const dark=book.theme==='auto'?night:book.theme==='dark'
  useEffect(()=>{const media=matchMedia('(prefers-color-scheme:dark)');const f=()=>setNight(media.matches);media.addEventListener('change',f);return ()=>media.removeEventListener('change',f)},[])
  useEffect(()=>{if(toast){const timer=setTimeout(()=>say(''),3300);return ()=>clearTimeout(timer)}},[toast])
  const show=(name,data)=>layers(old=>[...old,{name,data}])
  const close=()=>!lock.current&&layers(a=>a.slice(0,-1))
  const done=()=>layers([])
  const open=r=>show('detail',r)
  const add=()=>show('edit')
  const rows=book.rows
  const monthRows=rows.filter(r=>r.date.startsWith(day.slice(0,7)))
  async function commit(patch,msg,after=done){
    if(lock.current)return
    lock.current=true;setBusy(true)
    try{
      const next={...book,...patch,revision:book.revision+1}
      if(!demo)await saveBook(next)
      setBook(next);after()
      if(msg==='已记一笔'||msg==='账单已更新'){
        flash(true);setTimeout(()=>flash(false),440)
      }
      if(msg)say(msg)
    }catch(e){say('未保存 · '+e.message)}
    finally{setBusy(false);lock.current=false}
  }
  const shell=useRef(null)
  useLayoutEffect(()=>installGlass(shell.current),[])
  useEffect(()=>{
    window.ledgerTap=n=>{if(stack.length)return;if(n<4)change(n);else if(n===4)add();else show(n===5?'search':'settings')}
    return ()=>{delete window.ledgerTap}
  },[stack])
  const ctx={review,book,rows,monthRows,day,setDay,open,add,show,hide,toggle:()=>toggle(x=>!x),commit,say,close,done,demo,change,tab,dark}
  return <div ref={shell} className={'app'+(saved?' saved':'')+(glass?' ios-glass':'')+(dark?' dark':'')}>
    {tab===0?<Home {...ctx}/>:<Page {...ctx}/>}
    <div className="navWrap"><nav data-glass="nav">{tabs.map(([title,Icon],i)=><button key={title} onClick={()=>change(i)} className={tab===i?'active':''}><Icon size={22} strokeWidth={tab===i?2.4:2}/><span>{title}</span></button>)}</nav><button aria-label="记一笔" data-glass="add" data-symbol="plus" className="fab" onClick={add}><Plus size={33} strokeWidth={2.2}/></button></div>
    {stack.map(({name,data},i)=>name==='edit'?<Entry key={i} {...ctx} data={data}/>:name==='detail'?<Detail key={i} {...ctx} data={data}/>:name==='data'?<Transfer key={i} {...ctx}/>:<Panel key={i} name={name} data={data} {...ctx}/>)}
    {busy&&<div className="working" data-glass="toast">正在保存…</div>}
    {toast&&<div data-glass="toast" className="toast" role="status">{toast}</div>}
  </div>
}
const root=createRoot(document.getElementById('root'))
async function start(){
  try{
    await startUI()
    const requested=bridge?await bridge({op:'review'}).catch(()=>''):new URLSearchParams(location.search).get('review')
    if(typeof requested==='string'&&/^(light|dark)-(home|entry|calendar|report|wallet|settings|detail|search|data|scroll|test)$/.test(requested)){
      review=requested;demo=true
    }
    const {book,damaged}=demo?{book:example()}:await loadBook()
    if(review)book.theme=review.split('-')[0]
    root.render(<App initial={book} damaged={damaged}/>)
  }catch(e){root.render(<div className="error">{String(e.message||e)}<button onClick={()=>location.reload()}>重新读取</button></div>)}
}
start()
