import React,{useState} from 'react'
import {Settings,Search,ChevronLeft,ChevronRight,Landmark,CalendarDays,Palette,ShieldCheck,CreditCard,FileSpreadsheet,Coins,BookOpen,ChevronDown,Check,ChartColumn,MessageCircle,Banknote,CircleDollarSign} from 'lucide-react'
import {appName} from '../capacitor.config.json'
import {localDate,monthShift,shift,fmt,totals,byDay,pad,flow,accountChange,cents,dec} from './ledger'
import {Amount,Modal,Circle,Records,weekdays,Tile,Option,Segment,dayName,shortDate,iconFor,week} from './ui'
import {accountsOf} from './Entry'

const monthLabel=m=>m.slice(0,4)+'年'+Number(m.slice(5,7))+'月'
function Month({day,setDay,show}){
  const ym=day.slice(0,7)
  return <div className="month"><Circle icon={ChevronLeft} label="上个月" onClick={()=>setDay(monthShift(ym,-1)+'-01')}/>
    <button onClick={()=>show('date')}>{monthLabel(ym)}<ChevronDown size={15}/></button>
    <Circle icon={ChevronRight} label="下个月" onClick={()=>setDay(monthShift(ym,1)+'-01')}/></div>
}
function Calendar(ctx){
  const {monthRows,day,setDay,open,hide,show}=ctx
  const month=day.slice(0,7),group=byDay(monthRows)
  const first=(new Date(month+'-01T12:00:00').getDay()+6)%7
  const count=new Date(Number(month.slice(0,4)),Number(month.slice(5)),0).getDate()
  const m=totals(monthRows),chosen=group.get(day)||[],d=totals(chosen)
  return <>
    <div className="calSummary"><div><small>本月支出</small><Amount value={m.expense} hide={hide}/></div>
      <div><small>本月收入</small><Amount value={m.income} hide={hide}/></div></div>
    <div className="cal" key={month}>{'一二三四五六日'.split('').map(c=><b key={c}>{c}</b>)}
      {Array.from({length:first},(_,i)=><i key={'a'+i}/>)}
      {Array.from({length:count},(_,i)=>{
        const date=month+'-'+pad(i+1),list=group.get(date),r=list?.[0]
        return <button key={i} aria-label={date+'，'+(list?.length||0)+' 笔'} aria-pressed={day===date} className={(day===date?'selected ':'')+(date===localDate()?'actual':'')} onClick={()=>setDay(date)}>{r?<><Tile record={r} size={32}/><em>{i+1}</em></>:i+1}</button>
      })}
    </div>
    <div className="headline"><b>{shortDate(day)} <small>{week(day)} · {chosen.length} 笔</small></b>
    {day!==localDate()?<button onClick={()=>setDay(localDate())}>回到今天</button>:<button onClick={()=>show('list')}>所有账单<ChevronRight size={14}/></button>}</div>
    {!!chosen.length&&<div className="dayStats">支出 <Amount value={d.expense} hide={hide}/><span>收入 <Amount value={d.income} hide={hide}/></span></div>}
    <Records rows={chosen} open={open} hide={hide} groups={false} empty="这天还没有记录"/>
  </>
}
function Report(ctx){
  const {day,setDay,monthRows,rows,hide,show}=ctx
  const total=totals(monthRows),groups=new Map(),ym=day.slice(0,7)
  for(const r of monthRows){
    const e=flow(r).expense
    const c=r.category||r.type
    if(e)groups.set(c,(groups.get(c)||0)+e)
  }
  const ranking=[...groups].sort((a,b)=>b[1]-a[1])
  const base=ranking.reduce((n,[,v])=>n+Math.max(0,v),0)
  const trend=Array.from({length:6},(_,i)=>{const m=monthShift(ym,i-5);return {m,...totals(rows.filter(r=>r.date.startsWith(m)))}})
  const previous=trend[4].expense
  const diff=total.expense-previous
  const step=Math.max(100,Math.ceil(Math.max(...trend.flatMap(t=>[Math.abs(t.expense),t.income]))/30000)*10000)
  const pct=base?100/base:0
  const unit=v=>hide?'•••':(v>=1000000?(v/1000000).toFixed(1)+'万':(v/100).toLocaleString('en-US'))
  return <><Month {...ctx}/><div className="box stats totalCard"><small>本月支出</small>
      <div className="reportTotal"><Amount value={total.expense} hide={hide}/>
      {!hide&&previous>0&&<small className={diff>0?'danger':'green'}>{diff===0?'与上月持平':'比上月'+(diff>0?'多':'少')+Math.round(100*Math.abs(diff)/previous)+'%'}</small>}</div>
      <div className="reportGrid">{[['收入',total.income],['结余',total.net],['账单',monthRows.length]].map(([k,v],i)=><div key={k}><small>{k}</small>{i===2?<b>{v} 笔</b>:<Amount value={v} hide={hide}/>}</div>)}</div>
    </div>
    <div className="box stats">
      <div className="chartTitle"><b>收支趋势</b><div className="legend"><i/>支出 <i/>收入</div></div>
      <div className="plot">
        <div className="axis">{[3,2,1,0].map(i=><label key={i}>{unit(step*i)}</label>)}</div>
        <div className="chart">{trend.map(t=><button key={t.m} aria-label={monthLabel(t.m)+'收支'} onClick={()=>setDay(t.m+'-01')} className={ym===t.m?'current':''}><div>
          {[t.expense,t.income].map((v,i)=><i key={i} style={{height:Math.min(100,Math.max(0,100*v/(step*3)))+'%'}}/>)}</div><small>{Number(t.m.slice(5))}月</small></button>)}</div>
      </div>
    </div>
    <div className="headline"><b>支出分类</b><small>{ranking.length} 个分类</small></div>
    <div className="box breakdown">{!ranking.length&&<div className="empty">本月还没有支出</div>}
      {ranking.map(([c,v])=>{
        const width=Math.max(0,v*pct)
        return <button className="row" key={c} onClick={()=>show('group',{title:c,items:monthRows.filter(r=>(r.category||r.type)===c)})}>
          <Tile record={c} size={36}/><div className="rowinfo"><b>{c} <small>{v<0?'净退款':width.toFixed(1)+'%'}</small></b>
          <div className="ranking"><i style={{width:width+'%',background:iconFor(c)[1]}}/></div></div><Amount value={v} hide={hide}/><ChevronRight size={15} className="muted"/></button>
      })}
    </div>
    <p className="hint">占比按各分类正支出合计计算。退款按到账日抵减，转账和还款只计手续费。</p></>
}
function WalletPage({book,rows,show,hide}){
  const names=accountsOf(book)
  const [expanded,expand]=useState('')
  const entries=names.map((a,i)=>{
    const related=rows.filter(r=>r.from===a||r.to===a)
    const delta=related.reduce((s,r)=>s+accountChange(r,a),0)
    const Icon=/微信/.test(a)?MessageCircle:/现金/.test(a)?Banknote:/银行/.test(a)?Landmark:/支付/.test(a)?CircleDollarSign:CreditCard
    return {a,i,related,delta,Icon}
  })
  const current=entries.find(e=>e.a===expanded)||entries.at(-1)
  return <>
    <div className="walletHead"><small>账户净变动</small><Amount value={entries.reduce((s,v)=>s+v.delta,0)} hide={hide}/><span>{names.length} 个账户</span></div>
    <div className="walletCards">{entries.map(({a,i,related,delta,Icon})=>{
      const on=current.a===a
      return <button key={a} aria-expanded={on} onClick={()=>on?show('group',{title:a,items:related}):expand(a)} className={'bank b'+(i%5)+(on?' expanded':'')}>
        <div><Icon size={22}/><b className="ellipsis">{a}</b><span>{related.length} 笔</span></div>
        <div className="bankBody"><small>流水净变动</small><Amount value={delta} hide={hide}/><em>账户明细 <ChevronRight size={15}/></em></div>
      </button>
    })}</div>
    <div className="headline"><b>{current.a}</b><button onClick={()=>show('group',{title:current.a,items:current.related})}>全部记录<ChevronRight size={15}/></button></div>
    <Records rows={current.related.slice(0,4)} open={r=>show('detail',r)} hide={hide} groups={false} empty="暂无账户流水"/>
    <p className="hint">净变动只按本机流水计算，不含期初余额。</p></>
}
export function Page(ctx){
  return <div key={ctx.tab} className={'scroller page page'+ctx.tab}>
    <header className="pageHead">{ctx.tab===1?<Month {...ctx}/>:<h1>{ctx.tab===2?'报告':'钱包'}</h1>}
      <div className="tools"><Circle icon={Search} label="搜索" onClick={()=>ctx.show('search')}/><Circle icon={Settings} label="设置" onClick={()=>ctx.show('settings')}/></div></header>
    {ctx.tab===1?<Calendar {...ctx}/>:ctx.tab===2?<Report {...ctx}/>:<WalletPage {...ctx}/>}
  </div>
}
export function Panel({name,data,close,book,rows,day,setDay,open,show,commit,say,hide,demo}){
  const [query,set]=useState(''),[value,write]=useState(book.budget?dec(book.budget):'')
  const [date,pick]=useState(day)
  const [type,filter]=useState('全部')
  if(name==='settings')return <Modal title="设置" close={close} wide="settingsPanel">
    <div className="settingTitle"><img src="./app-icon.png" alt="" width="48" height="48"/><div><b>{appName}</b><small>本机账本 · {rows.length} 笔记录</small></div></div>
    <div className="box"><Option icon={FileSpreadsheet} color="#23a580" label="账单导入与导出" value="钱迹 / 备份" onClick={()=>show('data')}/>
      <Option icon={Coins} label="月度预算" value={book.budget?'¥'+fmt(book.budget):'未设置'} onClick={()=>show('budget')}/>
      </div><div className="box settingOptions"><label className="field"><span className="optionicon"><CreditCard size={18}/></span>默认账户<select value={book.account} onChange={e=>commit({account:e.target.value},'已更新',()=>{})}><option value="">最近使用</option>{accountsOf(book).map(a=><option key={a} value={a}>{a}</option>)}</select></label>
      <label className="field"><span className="optionicon"><Palette size={18}/></span>外观<select value={book.theme} onChange={e=>commit({theme:e.target.value},'已更新',()=>{})}><option value="auto">跟随系统</option><option value="light">浅色</option><option value="dark">深色</option></select></label>
    </div><p className="hint">{demo?'演示账本 · 数据仅用于预览。':'账单只存在当前设备。卸载或换机前，请导出备份。'}</p>
  </Modal>
  if(name==='budget')return <Modal title="月度预算" close={close}>
    <div className="box"><label className="field">每月上限<input value={value} placeholder="暂不设置" onChange={e=>write(e.target.value)} inputMode="decimal"/></label></div>
    <button className="primary" onClick={()=>{try{commit({budget:cents(value||0)},'预算已更新')}catch(e){say(e.message)}}}>保存</button></Modal>
  if(name==='date')return <Modal title="选择日期" close={close}><div className="box"><label className="field">日期<input type="date" value={date} onChange={e=>pick(e.target.value)}/></label></div><button className="primary" disabled={!date} onClick={()=>{setDay(date);close()}}>查看</button></Modal>
  const items=(data?.items||rows).filter(r=>(type==='全部'||r.type===type)&&[r.category,r.sub,r.from,r.to,r.date,r.tags,r.type,r.note,dec(r.amount)].join(' ').toLowerCase().includes(query.trim().toLowerCase()))
  return <Modal title={data?.title||(name==='search'?'搜索':'全部账单')} close={close} wide="full">
    <div className="quickInput"><Search size={18}/><input placeholder="分类、备注、账户、金额…" value={query} onChange={e=>set(e.target.value)}/></div>
    <Segment value={type} options={['全部','支出','收入','转账']} onChange={filter}/>
    <p className="hint">{items.length} 笔记录</p><Records rows={items} open={open} hide={hide}/>
  </Modal>
}
