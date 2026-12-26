import React,{useState} from 'react'
import {appName} from '../capacitor.config.json'
import {Plus,Minus,X,Delete,Check,ChevronRight, CalendarDays, PenLine,Wallet, AlignLeft, Trash2, Pencil, ChevronDown, CircleEllipsis,ReceiptText} from 'lucide-react'
import {cents,dec,fmt,blankRecord,validate,transfer,now,localDate,dateTime,compare,flags} from './ledger'
import {Tile,Segment,Circle,Amount,dayName,shortDate,label,Modal,moneySign,Option,iconFor} from './ui'

export const defaults=['微信支付','支付宝','招商银行','现金']
export const accountsOf=book=>[...new Set([book.account,...book.rows.flatMap(r=>[r.from,r.to]),...Object.keys(book.balances),...defaults].filter(Boolean))]
const expense=['餐饮','交通','购物','咖啡','居家','娱乐','医疗','人情','旅行','学习','运动','其他']
const income=['工资','奖金','兼职','红包','理财','其他']
const groups=['支出','收入','转账']
const keys=['1','2','3','删除','4','5','6','+','7','8','9','−','.','0','清空','完成']
export function Entry({review,data,close,commit,book,rows,say,setDay,day,done,change}){
  const isEdit=!!data?.id
  const accounts=accountsOf(book)
  const [entry,setEntry]=useState(()=>data||{...blankRecord(),category:expense[0],from:book.account||accounts[0],date:day+now().slice(10)})
  const [value,setValue]=useState(isEdit?dec(data.amount):review.endsWith('-entry')?'26.80':'')
  const [calc,setCalc]=useState(null)
  const [more,expand]=useState(false)
  const [mode,choose]=useState('')
  const [custom,write]=useState('')
  const [coupon,setCoupon]=useState(entry.coupon?dec(entry.coupon):'')
  const [fee,setFee]=useState(entry.fee?dec(entry.fee):'')
  const up=patch=>setEntry(prev=>({...prev,...patch}))
  const type=entry.type, move=transfer(entry)
  const options=type==='收入'?income:expense
  const customCats=[...new Set(rows.filter(r=>r.type===type).map(r=>r.category).filter(k=>k&&!options.includes(k)))]
  const cats=[...options.slice(0,9),...customCats,...options.slice(9)]
  const subs=[...new Set(rows.filter(r=>r.category===entry.category&&r.type===type).map(r=>r.sub).filter(Boolean))]
  function switchType(next){
    const moving=transfer({type:next})
    up({type:next,category:moving?'':next==='收入'?'工资':'餐饮',sub:'',to:moving?accounts.find(a=>a!==entry.from):'',ref:'',coupon:0,fee:0})
    setCoupon('');setFee('')
  }
  function calculate(){
    const n=cents((value||'0').replace(/\.$/,''))
    return calc?calc.value+n*(calc.op==='+'?1:-1):n
  }
  function key(k){
    if(k==='完成')return save()
    if(k==='清空'){setValue('');setCalc(null);return}
    if(k==='删除'){
      if(!value&&calc){setValue(dec(calc.value));setCalc(null)}
      else setValue(value.slice(0,-1))
      return
    }
    if(['+','−'].includes(k)){
      if(!value&&calc){setCalc({...calc,op:k});return}
      const n=calculate()
      if(n<0||n>999999999999)return say('请核对金额')
      setCalc({value:n,op:k});setValue('');return
    }
    if(k==='.'){if(!value.includes('.'))setValue((value||'0')+'.');return}
    if(value.includes('.')?value.split('.')[1].length>=2:value.length>=10)return
    setValue(value==='0'?k:value+k)
  }
  function save(){
    try{
      const item=validate({...entry,amount:calculate(),fee:cents(fee||0),coupon:cents(coupon||0)})
      if(move&&(!item.from||!item.to||item.from===item.to))throw Error('请选择两个不同的账户')
      if(!move&&!item.category.trim())throw Error('请选择分类')
      if(item.amount+item.coupon>999999999999)throw Error('金额超出范围')
      if(isEdit&&(item.origin==='qianji'||item.sent))item.edited=true
      const next=[item,...rows.filter(r=>r.id!==item.id)].sort(compare)
      commit({rows:next},isEdit?'账单已更新':'已记一笔',()=>{setDay(item.date.slice(0,10));done();change(0)})
    }catch(e){say(e.message)}
  }
  function start(field){choose(field);write('')}
  function select(v){
    if(mode==='分类')up({category:v,sub:''})
    else if(mode==='二级分类')up({sub:v})
    else if(mode==='转入账户')up({to:v})
    else up({from:v})
    choose('')
  }
  return <div className="entry" role="dialog" aria-label={isEdit?'修改账单':'记一笔'}>
    <div className="entryTop">
      <header><Circle icon={X} label="关闭" onClick={close}/>
        {['报销','还款','退款'].includes(type)?<strong>{type}</strong>:<Segment options={groups} value={type} onChange={switchType}/>}
        <Circle icon={CircleEllipsis} label="更多选项" onClick={()=>expand(true)}/></header>
      <div className="entryValue">
        <button className="selectedCat" onClick={()=>move?start('转出账户'):start('分类')}><Tile key={entry.category} size={43} record={entry}/><span>{move?type:label(entry)}</span></button>
        <div key={value+(calc?.op||'')} className={value.length+(calc?dec(calc.value).length:0)>8?'longNum':''}>{calc&&<small>{dec(calc.value)} {calc.op} </small>}<span>¥</span>{value||'0'}{!value.includes('.')&&<small>.00</small>}<i/></div>
      </div>
    </div>
    <div className="entrySheet">
      {!move?<div className="categoryGrid">
        {cats.slice(0,9).map(c=>{
          const [Icon,color]=iconFor(c)
          return <button key={c} className={entry.category===c?'chosen':''} style={{'--color':color}} onClick={()=>{if(entry.category===c)start('二级分类');else up({category:c,sub:''})}}>
            <span><Icon size={23} strokeWidth={2}/></span><b>{c}</b>
          </button>
        })}
        <button onClick={()=>start('分类')} style={{'--color':'#9a96a3'}}><span><CircleEllipsis size={23}/></span><b>更多</b></button>
      </div>:<div className="box moves"><Option icon={Wallet} label="转出账户" value={entry.from} onClick={()=>start('转出账户')}/><Option icon={Wallet} label="转入账户" value={entry.to||'请选择'} onClick={()=>start('转入账户')}/></div>}
      <div className="entryFields">
        <input className="note" placeholder="添加备注…" maxLength={500} value={entry.note} onChange={e=>up({note:e.target.value})}/>
        {!move&&<button onClick={()=>start('账户')}><Wallet size={16}/><span>{entry.from||'账户'}</span></button>}
        <label><CalendarDays size={16}/>{dayName(entry.date.slice(0,10))}
          <input type="datetime-local" aria-label="账单时间" min="1900-01-01T00:00" value={entry.date.slice(0,16).replace(' ','T')} onChange={e=>{if(e.target.value)up({date:dateTime(e.target.value)})}}/>
        </label>
      </div>
      <div className="keyboard" onPointerDown={e=>{if(e.target.closest('button')&&document.activeElement?.matches('input.note'))document.activeElement.blur()}}>{keys.map(k=><button aria-label={k} key={k} className={k==='完成'?'finish':isNaN(k)&&k!=='.'?'aux':''} onClick={()=>key(k)}>{k==='删除'?<Delete size={23}/>:k==='清空'?<b>清空</b>:k}</button>)}</div>
    </div>
    {mode&&<Modal title={mode} close={()=>choose('')}>
      <form className="quickInput" onSubmit={e=>{e.preventDefault();if(custom.trim())select(custom.trim())}}><input placeholder={'输入新'+mode} value={custom} maxLength={50} onChange={e=>write(e.target.value)}/><button disabled={!custom.trim()}>使用</button></form>
      <div className="box">{(mode==='分类'?cats:mode==='二级分类'?['',...subs]:accounts).map(c=><Option label={c||'不分二级'} key={c} onClick={()=>select(c)}/>)}</div>
      {mode==='分类'&&<p className="hint">再点一次当前分类，可设置二级分类。</p>}
    </Modal>}
    {more&&<Modal title="更多选项" close={()=>expand(false)} action={<button className="accent" onClick={()=>expand(false)}>完成</button>}>
      <div className="box">
        {!move&&<Option label="二级分类" value={entry.sub||'无'} onClick={()=>{expand(false);start('二级分类')}}/>}
        {type==='支出'&&<label className="field">优惠券<input inputMode="decimal" value={coupon} placeholder="0.00" onChange={e=>setCoupon(e.target.value)}/></label>}
        {move&&<label className="field">手续费<input inputMode="decimal" value={fee} placeholder="0.00" onChange={e=>setFee(e.target.value)}/></label>}
        <label className="field">标签<input value={entry.tags} placeholder="用 # 分隔" onChange={e=>up({tags:e.target.value})}/></label>
        <label className="field">账单标记<select value={entry.flag} onChange={e=>up({flag:e.target.value})}>{flags.map(f=><option key={f} value={f}>{f||'正常计入'}</option>)}</select></label>
      </div><p className="hint">{move?'请填写含手续费的转出总额。':'记账金额填写实际支付的金额，优惠单独记录。'}</p>
      {isEdit&&(entry.origin==='qianji'||entry.sent)&&<p className="hint">修改只影响本机，不能更新钱迹中已有的账单。</p>}
    </Modal>}
  </div>
}
export function Detail({data:r,rows,close,commit,show}){
  const [remove,ask]=useState(false)
  const links=rows.filter(x=>x.id===r.ref||x.ref===r.id)
  const hasRefund=links.some(l=>l.ref===r.id)
  const fields=[['时间',r.date],['类型',r.type],['分类',[r.category,r.sub].filter(Boolean).join(' / ')],[transfer(r)?'转出':'账户',r.from],['转入',r.to],['备注',r.note],['标签',r.tags],['标记',r.flag],['手续费',r.fee?fmt(r.fee):''],['优惠券',r.coupon?fmt(r.coupon):''],['来源',r.origin==='qianji'?'钱迹导入':r.sent?appName+' · 已回导':appName]]
  if(remove&&!hasRefund)return <Modal title="删除账单" close={()=>ask(false)}><p className="hint">确定从本机账本删除这笔记录？此操作不会影响钱迹。</p><div className="pair"><button className="secondary" onClick={()=>ask(false)}>取消</button><button className="primary red" onClick={()=>commit({rows:rows.filter(x=>x.id!==r.id)},'已删除')}>确认删除</button></div></Modal>
  return <Modal title="账单详情" close={close} action={<button className="accent" onClick={()=>show('edit',r)}>编辑</button>}>
    <div className="detailTitle"><Tile size={56} record={r}/><b>{label(r)}</b><Amount value={r.amount} sign={moneySign(r)}/></div>
    <div className="box">{fields.filter(([k,v])=>v).map(([k,v])=><div className="line" key={k}><span>{k}</span><b>{v}</b></div>)}
    {links.map(l=><Option key={l.id} label={l.id===r.ref?'原账单':'关联退款'} value={l.date.slice(0,10)+' · ¥'+fmt(l.amount)} onClick={()=>show('detail',l)}/>)}</div>
    {hasRefund?<p className="hint">该账单含有关联退款。请先处理关联退款，再删除原账单。</p>:
    <button className="secondary danger" onClick={()=>ask(true)}>删除账单</button>}
  </Modal>
}
