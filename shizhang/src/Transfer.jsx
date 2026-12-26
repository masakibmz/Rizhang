import React,{useRef,useState} from 'react'
import {appName} from '../capacitor.config.json'
import {readSheet} from 'read-excel-file/browser'
import {ArrowDownToLine,ArrowUpFromLine,Archive,RotateCcw,File,Check} from 'lucide-react'
import {Modal,Option,Segment,Amount} from './ui'
import {preview,readCSV,exportPlan,toTemplate,refundList,checkBook,now,localDate,compare,totals} from './ledger'
import {sendFile} from './data'
export default function Transfer({close,rows,book,commit,say,done,setDay,demo}){
  const input=useRef()
  const [state,set]=useState(null),[busy,wait]=useState(false),[scope,scopeTo]=useState('new'),[sent,mark]=useState(false)
  const plan=exportPlan(rows,scope)
  const stamp=now().replace(/[-: ]/g,'')
  async function share(prefix,text,suffix='.csv'){
    try{return await sendFile(prefix+'-'+stamp+suffix,text)}
    catch(e){say(String(e.message||e));return false}
  }
  async function read(file){
    if(!file)return
    wait(true)
    try{
      if(file.size>25000000)throw Error('请分批导入小于 25 MB 的账单')
      if(/\.json$/i.test(file.name)){
        const restore=checkBook(JSON.parse(await file.text()))
        set({restore});return
      }
      const sheet=/\.xlsx$/i.test(file.name)?await readSheet(file,{trim:false}):readCSV(await file.arrayBuffer())
      set(preview(sheet,rows,file.name))
    }catch(e){say('读取失败 · '+String(e.message||e).slice(0,90))}
    finally{wait(false)}
  }
  async function save(){
    const updated=[...state.records,...rows].sort(compare)
    await commit({rows:updated,history:[{name:state.name,date:now(),count:state.records.length},...book.history]},'已导入 '+state.records.length+' 笔',()=>{setDay(updated[0].date.slice(0,10));done()})
  }
  if(state?.restore)return <Modal title="恢复备份" close={close}><p>备份包含 {state.restore.rows.length} 笔账单。</p>
    {rows.length>0?<p className="hint">测试版只在空账本中恢复备份，防止覆盖现有数据。</p>:<button className="primary" onClick={()=>commit({...state.restore,rows:state.restore.rows.sort(compare)},'恢复成功')}>恢复到本机</button>}</Modal>
  if(state?.records){
    const t=totals(state.records)
    return <Modal title="确认导入" close={close}>
      <div className="box">{[['表格总数',state.total],['可导入',state.records.length],['已存在',state.duplicates],['ID 冲突',state.conflicts],['异常行',state.errors.length],['未匹配关联',state.broken]].map(([k,v])=><div key={k} className="line"><span>{k}</span><b>{v} 笔</b></div>)}
        <div className="line"><span>净支出</span><Amount value={t.expense}/></div><div className="line"><span>收入</span><Amount value={t.income}/></div></div>
      <p className="hint">{state.original?'按钱迹导出的实际金额读取。':'按钱迹模板读取，金额扣除优惠券后入账。'} 已存在、冲突和异常的行将跳过。</p>
      {state.errors.slice(0,8).map(e=><p key={e.line} className="hint">第 {e.line} 行 · {e.reason}</p>)}
      <button className="primary" disabled={!state.records.length} onClick={save}>导入 {state.records.length} 笔</button></Modal>
  }
  if(state==='export')return <Modal title="导回钱迹" close={close}>
    <Segment value={scope} onChange={s=>{scopeTo(s);mark(false)}} options={[{name:'未回导',value:'new'},{name:'本机新增',value:'local'},{name:'全部',value:'all'}]}/>
    <div className="headline"><b>可导出 {plan.ready.length} 笔</b></div>
    <p className="hint">{scope==='new'?'只包含在'+appName+'新记、尚未标为已回导的账单。':'包含可能已在钱迹中的账单，重复导入可能造成重复记账。'}</p>
    <p className="hint">在钱迹的「设置 → 账单导入 → Excel/CSV 文件导入」选择「模板导入」。时间保留到分钟，已在钱迹的账单无法通过模板修改。</p>
    {!!plan.skipped.length&&<><p className="hint danger">{plan.skipped.length} 笔退款无法回导，已排除。请在钱迹中核对原记录。</p><button className="secondary" onClick={()=>share('退款核对清单',refundList(plan.skipped))}>另存退款核对清单</button></>}
    {!!plan.risky&&<p className="hint">含 {plan.risky} 笔还款或报销，请先试导，确认当前钱迹版本支持。</p>}
    {!!plan.tags&&<p className="hint">标签需要钱迹会员支持。</p>}
    <button className="primary" disabled={!plan.ready.length} onClick={async()=>{if(await share(appName+'-钱迹模板',toTemplate(plan.ready)))mark(true)}}>导出钱迹 CSV</button>
    {sent&&scope==='new'&&<><p className="hint">在钱迹核对成功后再标记，下次将跳过这批账单。</p><button className="secondary" onClick={()=>{const ids=new Set(plan.ready.map(r=>r.id));commit({rows:rows.map(r=>ids.has(r.id)?{...r,sent:now()}:r)},'已标记')}}>已在钱迹核对，标记已回导</button></>}
  </Modal>
  return <Modal title="账单导入与导出" close={close}>
    <input hidden ref={input} type="file" accept=".csv,.xlsx,.json" onChange={e=>{read(e.target.files[0]);e.target.value=''}}/>
    <div className="box"><Option icon={ArrowDownToLine} label={busy?'正在读取…':'从钱迹导入'} value="Excel / CSV" onClick={()=>!busy&&input.current.click()}/><Option icon={ArrowUpFromLine} color="#5485cf" label="导回钱迹" value={plan.ready.length+' 笔未回导'} onClick={()=>set('export')}/></div>
    <div className="headline"><b>本机备份</b></div>
    <div className="box"><Option icon={Archive} label="完整备份" value={rows.length+' 笔'} color="#29a286" onClick={()=>share(appName+'备份',JSON.stringify(book),'.json')}/><Option icon={RotateCcw} color="#837aca" label="恢复空账本" value="JSON" onClick={()=>!busy&&input.current.click()}/></div>
    <p className="hint">{demo?'这是临时演示账本，刷新即重置，请勿导入真实数据。':'备份包含全部明细和退款关联，文件为明文。请保存到受保护的位置。'}</p>
    {!!book.history.length&&<><div className="headline"><b>导入记录</b></div><div className="box">{book.history.map((h,i)=><div key={i} className="line"><small>{h.date}</small><b>{h.count} 笔</b></div>)}</div></>}
  </Modal>
}

