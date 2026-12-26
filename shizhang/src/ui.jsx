import React,{useState,useRef} from 'react'
import {Utensils, Coffee, CarFront, ShoppingBag,House, HeartPulse,Ticket, Wallet, Shirt, Smartphone, TrainFront, Soup, Gift, CircleEllipsis, GraduationCap,Plane, ArrowLeftRight, CircleDollarSign, Banknote, Dumbbell, Heart, PawPrint, Fuel, CreditCard, Store, BookOpen, Wine, ReceiptText, Clock3, X, ChevronRight, Landmark, HandCoins, RotateCcw, Film, Sandwich, CakeSlice, Apple, Sparkles, Music, BadgeCent, Boxes, CupSoda, Bike, Baby, Gamepad2, PiggyBank, Album} from 'lucide-react'
import {fmt,localDate,dec,shift,totals,byDay,transfer} from './ledger'
const mapping=[
 [/退款/,RotateCcw,'#1eb793'],[/还款/,CreditCard,'#635fc5'],[/转账/,ArrowLeftRight,'#5984e8'],
 [/咖啡|茶饮/,Coffee,'#b37850'],[/水果|生鲜/,Apple,'#73ba59'],[/酒/,Wine,'#c86688'],[/甜|烘焙/,CakeSlice,'#e77ba5'],
 [/餐|吃|伙食|饭|饮食|美食|外卖|食堂/,Utensils,'#fa762e'],[/零食/,Sandwich,'#ea9741'],[/饮料|奶茶/,CupSoda,'#d8914b'],
 [/地铁|公交|火车|高铁/,TrainFront,'#409de1'],[/单车/,Bike,'#1da893'],[/加油/,Fuel,'#4164bc'],[/交通|车|出行/,CarFront,'#4388ec'],
 [/衣|装|鞋|饰/,Shirt,'#936eea'],[/购|网购|日用|百货/,ShoppingBag,'#e5668c'],[/超市/,Store,'#f28963'],
 [/房|居|租|家庭|水电|物业/,House,'#e59a26'],[/手机|数码|话费|通讯/,Smartphone,'#6579de'],[/医院|医疗|药|健康/,HeartPulse,'#e85e68'],
 [/健身|运动/,Dumbbell,'#54b9ad'],[/旅行|旅游|机票/,Plane,'#33a6d8'],[/学习|教育/,GraduationCap,'#5664ae'],[/书/,BookOpen,'#638ee5'],
 [/礼|人情|红包/,Gift,'#ef5c50'],[/恋爱|爱人/,Heart,'#e46d94'],[/宠物|猫|狗/,PawPrint,'#ca8b48'],[/孩子|宝宝/,Baby,'#b775bf'],
 [/电影/,Film,'#7e76db'],[/娱乐|游戏/,Gamepad2,'#8874ef'],[/音乐/,Music,'#ef7386'],[/美容|美妆/,Sparkles,'#e78cb4'],
 [/工资|薪水/,Banknote,'#1ab28e'],[/奖金|兼职|副业/,HandCoins,'#248e8d'],[/投资|理财|利息/,PiggyBank,'#5aa2c6'],[/报销/,ReceiptText,'#3f9aab'],
 [/收入/,CircleDollarSign,'#1fac85']
]
export function iconFor(r){
  const value=typeof r==='string'?r:[r.type,r.sub,r.category].join(' ')
  const pair=mapping.find(([re])=>re.test(value))
  return pair?[pair[1],pair[2]]:[Boxes,'#85859b']
}
export function Tile({record,size=42,large=false}){
  const [Icon,color]=iconFor(record)
  return <span className={'tile'+(large?' large':'')} style={{'--color':color,'--size':size+'px'}}><Icon size={size*.55} strokeWidth={2.25}/></span>
}
export function Amount({value,sign='',hide=false}){
  const [whole,frac]=fmt(Math.abs(value)).split('.')
  return <span className="amount">{hide?'••••':<>{sign||(value<0?'−':'')}<i>¥</i>{whole}<small>.{frac}</small></>}</span>
}
export const label=r=>transfer(r)||r.type==='退款'?r.type:r.sub||r.category||r.type
export function moneySign(r){
  return ['收入','退款'].includes(r.type)?'+':transfer(r)?'':'−'
}
export const weekdays='日一二三四五六'
export const shortDate=d=>Number(d.slice(5,7))+'月'+Number(d.slice(8,10))+'日'
export const dayName=d=>d===localDate()?'今天':d===shift(localDate(),-1)?'昨天':d===shift(localDate(),1)?'明天':shortDate(d)
export const week=d=>'星期'+weekdays[new Date(d.slice(0,10)+'T12:00:00').getDay()]
export function Circle({icon:Icon,label,onClick,extra='',size=20}){
  const symbol=({'搜索':'magnifyingglass','设置':'gearshape','关闭':'xmark','更多选项':'ellipsis','上个月':'chevron.left','下个月':'chevron.right','返回':'chevron.left'})[label]
  return <button data-glass={symbol?'icon':undefined} data-symbol={symbol} data-size={size} className={'circle '+extra} aria-label={label} title={label} onClick={onClick}><Icon size={size} strokeWidth={1.95}/></button>
}
export function Modal({title,close,children,wide='',action}){
  const start=useRef()
  return <div className="mask" onClick={e=>{if(e.target===e.currentTarget)close()}}>
    <section role="dialog" aria-modal="true" aria-label={title} className={'modal '+wide}>
      <header onTouchStart={e=>start.current=e.touches[0].clientY} onTouchEnd={e=>{if(e.changedTouches[0].clientY-start.current>60)close()}}>
        <span className="grip"/><Circle icon={X} label="关闭" onClick={close}/><strong data-glass="title">{title}</strong><div className="modalAction" data-glass={action?'action':undefined}>{action}</div>
      </header><div className="modalbody">{children}</div>
    </section>
  </div>
}
export function Option({icon:Icon,label,value,onClick,color}){
  return <button className="option" onClick={onClick}>
    {Icon&&<span className="optionicon" style={{background:color||'var(--orange)'}}><Icon size={18}/></span>}<span>{label}</span><span className="muted">{value}</span><ChevronRight size={16} className="muted"/>
  </button>
}
export function Segment({options,value,onChange}){
  return <div className="segment" data-glass="segment">{options.map((o,i)=><button key={i} className={value===(o.value??o)?'selected':''} onClick={()=>onChange(o.value??o)}>{o.name??o}</button>)}</div>
}
export function Row({r,open,hide}){
  const detail=transfer(r)?[r.from,r.to].filter(Boolean).join(' → '):r.from
  return <button className="row" onClick={()=>open(r)}><Tile record={r}/>
    <span className="rowinfo"><b>{label(r)}{r.note&&<em>{r.note}</em>}</b><small>{[r.date.slice(11,16),detail,r.flag].filter(Boolean).join(' · ')}</small></span>
    <span className={'price '+(moneySign(r)==='+'?'green':transfer(r)?'muted':'')}><Amount value={r.amount} sign={moneySign(r)} hide={hide}/></span>
  </button>
}
export function Records({rows,open,hide=false,empty='还没有账单',groups=true}){
  const [limit,more]=useState(40)
  const visible=rows.slice(0,limit)
  if(!rows.length)return <div className="empty"><ReceiptText size={30}/><span>{empty}</span></div>
  const grouped=groups?byDay(rows):null
  const list=groups?byDay(visible):new Map([['all',visible]])
  return <>{Array.from(list,([date,items])=><React.Fragment key={date}>
    {groups&&<div className="headline"><b>{date.slice(0,4)!==localDate().slice(0,4)?date.slice(0,4)+'年':''}{dayName(date)} <small>{week(date)}</small></b><small>{grouped.get(date).length} 笔</small></div>}
    <div className="box rows">{items.map(r=><Row key={r.id} r={r} open={open} hide={hide}/>)}</div>
  </React.Fragment>)}
  {rows.length>limit&&<button className="more" onClick={()=>more(limit+60)}>查看更多 · 剩余 {rows.length-limit} 笔</button>}</>
}
