import React,{useEffect,useState,useRef} from 'react'
import {Settings2,Search,ChevronRight,ChevronDown,Eye,EyeOff,Settings,Import,ArrowDownToLine, Plus, ReceiptText, Ellipsis, BookOpen} from 'lucide-react'
import {label,Tile,Circle,Amount,dayName,shortDate,week,Records,iconFor,weekdays} from './ui'
import {shift,localDate,totals,fmt,transfer} from './ledger'

function Deck({rows,open,add,hide,day}){
  const [idx,set]=useState(0)
  const [dx,drag]=useState(0)
  const pointer=useRef(null),block=useRef(0)
  const num=rows.length
  const index=idx%Math.max(1,num)
  const r=rows[index]
  const direction=useRef(1)
  const change=i=>{
    if(num<2)return
    direction.current=Math.sign(i)
    set((index+i+num)%num)
  }
  function down(e){
    if(num<2) return
    pointer.current={x:e.clientX,t:performance.now()}
    e.currentTarget.setPointerCapture(e.pointerId)
  }
  function end(e){
    if(pointer.current===null)return
    const off=e.clientX-pointer.current.x,velocity=Math.abs(off)/(performance.now()-pointer.current.t+1)
    if(Math.abs(off)>10)block.current=Date.now()+350
    if(Math.abs(off)>38||(Math.abs(off)>13&&velocity>.5))change(off<0?1:-1)
    drag(0);pointer.current=null
  }
  return <div className={'deck'+(dx?' pulling':'')} style={{'--pull':dx+'px','--tilt':dx/16+'deg','--advance':Math.abs(dx)/125,'--enter':direction.current*26+'px'}} aria-label="账单卡片" onPointerDown={down} onPointerMove={e=>{if(pointer.current!==null)drag(Math.max(-125,Math.min(125,(e.clientX-pointer.current.x)*.9)))}} onPointerUp={end} onPointerCancel={()=>{drag(0);pointer.current=null}}
    onClick={e=>{if(Date.now()<block.current)return
      const rect=e.currentTarget.getBoundingClientRect(),relative=e.clientX-rect.left-rect.width/2
      if(e.detail&&num>1&&Math.abs(relative)>rect.width*.245)change(relative>0?1:-1)
      else r?open(r):add()
    }}>
    {[-2,2,-1,1].map((n,i)=><div key={i} className={'backcard back'+i} style={{'--n':n}}><div className="stitch"/><span/></div>)}
    {dx!==0&&num>1&&<div className="behind"><Tile record={rows[(index+(dx<0?1:num-1))%num]} size={43}/></div>}
    <div key={r?.id||day} className="ticketIntro"><button aria-label={r?'查看'+label(r):'记一笔'} className={'ticket'+((r?.amount||0)>=1000000?' bigTicket':'')} style={{transform:'translateX('+dx+'px) rotate('+dx/14+'deg)',transition:dx?'none':undefined}} onKeyDown={e=>{if(e.key==='ArrowRight'&&num>1)change(1);if(e.key==='ArrowLeft'&&num>1)change(-1)}}>
      <div className="ticketTop">
        {r?<Tile record={r} large size={52}/>:<div className="emptyLogo"><ReceiptText size={33} strokeWidth={2.3}/><span><Plus size={14} strokeWidth={3}/></span></div>}
        <strong>{r?label(r):'记一笔'}</strong>
        <small>{r?[r.from||r.type,r.date.slice(11,16)].join(' · '):shortDate(day)+' · '+week(day)}</small>
      </div>
      <div className="ticketTail">
        <Amount value={r?.amount||0} sign={['收入','退款'].includes(r?.type)?'+':''} hide={hide}/>
        <div className="barcode"/>
      </div>
    </button></div>
    {num>1&&<div className="dots">{Array.from({length:Math.min(7,num)},(_,i)=><i key={i} className={i===Math.min(6,index)?'on':''}/>)}</div>}
  </div>
}

function Ruler({day,setDay}){
  const drag=useRef(null),ignore=useRef(0),belt=useRef(null)
  const [delta,set]=useState(0)
  const step=()=>belt.current.clientWidth/9
  const finish=e=>{
    if(!drag.current)return
    const dx=e.clientX-drag.current.x
    drag.current=null
    if(Math.abs(dx)>6){
      ignore.current=performance.now()+350
      const days=Math.max(-6,Math.min(6,Math.round(-dx/step())))
      if(days)setDay(shift(day,days))
    }
    set(0)
  }
  return <div className="ruler" ref={belt}
    onPointerDown={e=>{drag.current={x:e.clientX};e.target.setPointerCapture(e.pointerId)}}
    onPointerMove={e=>{if(drag.current)set(Math.min(step()*6,Math.max(-step()*6,e.clientX-drag.current.x)))}}
    onPointerCancel={()=>{drag.current=null;set(0)}} onPointerUp={finish}>
    <div className="belt" style={{transform:'translateX('+delta+'px)',transition:delta?'none':undefined}}>
      {Array.from({length:21},(_,i)=>{
        const d=shift(day,i-10)
        return <button onClick={()=>{if(performance.now()>ignore.current)setDay(d)}} key={d}
          tabIndex={Math.abs(i-10)>4?-1:0} className={i===10?'now':''} aria-label={d} aria-pressed={d===day}><span className="ticks"/><span>{d.slice(-2)}</span></button>
      })}
    </div>
  </div>
}

export function Summary({rows,day,hide,toggle,budget,openBudget,openMonth}){
  const {income,expense,net}=totals(rows)
  const spent=totals(rows,true).expense
  const percent=budget?Math.max(0,Math.round(100*spent/budget)):0
  return <>
    <div className="sumTop"><div>
      <div className="sumLabel"><button onClick={openMonth}>{day.slice(0,7)===localDate().slice(0,7)?'本月':Number(day.slice(5,7))+'月'}支出 <ChevronDown size={14}/></button>
        {toggle&&<button onClick={toggle} aria-label="金额显隐">{hide?<EyeOff size={16}/>:<Eye size={16}/>}</button>}</div>
      <Amount value={expense} hide={hide}/>
    </div><div className="sumSide">
      <div>收入 <b className="green"><Amount value={income} hide={hide}/></b></div>
      <div>结余 <b><Amount value={net} hide={hide}/></b></div>
    </div></div>
    <button className="budget" onClick={openBudget}>
      <div><span>月度预算</span><b>{budget?<Amount value={budget} hide={hide}/>:'设置预算'}</b></div>
      <div className="right"><span>{budget?(spent>budget?'已超支':'剩余可用'):'设定每月消费上限'}<ChevronRight size={13}/></span>
        {budget?<b><Amount value={Math.abs(budget-spent)} hide={hide}/></b>:<b>去设置</b>}</div>
      <div className="track"><i style={{width:Math.min(percent,100)+'%'}}/></div>
    </button>
  </>
}
export default function Home({review,rows,book,day,setDay,open,add,show,hide,toggle,monthRows}){
  const today=rows.filter(r=>r.date.startsWith(day))
  const present=day===localDate()
  const top=useRef(),cover=useRef()
  const theme=iconFor(today[0]||'餐饮')[1]
  useEffect(()=>{if(review.endsWith('-scroll'))top.current.scrollTop=380},[review])
  return <div className="home scroller" ref={top} onScroll={e=>{
    const amount=Math.min(1,e.currentTarget.scrollTop/310)
    cover.current.style.setProperty('--collapse',amount)
  }}>
    <div className="hero" ref={cover} style={{'--daycolor':theme}}>
      <div className="light"/>
      <header className="heroHead"><button onClick={()=>show('date')}><h1>{dayName(day)}</h1>
      <span>{week(day)}<i/>{day.slice(0,4)!==localDate().slice(0,4)?day.slice(0,4)+'年':''}{shortDate(day)}</span></button>
      <div>{!present&&<button data-glass="today" className="today" onClick={()=>setDay(localDate())}>今天</button>}<Circle icon={Search} label="搜索" onClick={()=>show('search')}/><Circle icon={Settings} label="设置" onClick={()=>show('settings')}/></div></header>
      <Deck key={day+'-'+today.length} rows={today} day={day} open={open} add={add} hide={hide}/>
      <Ruler day={day} setDay={setDay}/>
    </div>
    <main className="drawer">
      <button aria-label="展开账单" className="handle" onClick={()=>top.current.scrollTo({top:top.current.scrollTop>100?0:top.current.querySelector('.hero').offsetHeight-70,behavior:'smooth'})}><span className="grip"/></button>
      <Summary rows={monthRows} day={day} hide={hide} toggle={toggle} budget={book.budget} openBudget={()=>show('budget')} openMonth={()=>show('date')}/>
      {!rows.length&&<button className="importStart" onClick={()=>show('data')}><span><ArrowDownToLine size={22}/></span><div><b>从钱迹导入</b><small>选择原始 Excel 或 CSV 账单</small></div><ChevronRight size={18}/></button>}
      <div className="headline"><b>{present?'最近记录':shortDate(day)+' 明细'}</b><button onClick={()=>show('list')}>全部账单 <ChevronRight size={15}/></button></div>
      <Records rows={present?rows.slice(0,10):today} open={open} hide={hide} groups={false} empty={rows.length?'这一天还没记账':'点下方 ＋ 开始记账'}/>
    </main>
  </div>
}
