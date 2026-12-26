import Papa from 'papaparse'

export const headers = '时间 分类 二级分类 类型 金额 账户1 账户2 备注 账单标记 手续费 优惠券 标签 账单图片'.split(' ')
export const kinds = ['支出','收入','转账','还款','报销','退款']
export const flags = ['','不计收支','不计预算','不计收支&预算']
export const pad = n => String(n).padStart(2,'0')
export const transfer = r => ['转账','还款'].includes(r.type)
export const localDate = (d=new Date()) => d.getFullYear()+'-'+pad(d.getMonth()+1)+'-'+pad(d.getDate())
export const now = (d=new Date()) => localDate(d)+' '+[d.getHours(),d.getMinutes(),d.getSeconds()].map(pad).join(':')
export const shift = (day, delta) => {
  const d = new Date(day+'T12:00:00')
  d.setDate(d.getDate()+delta)
  return localDate(d)
}
export const monthShift = (ym,delta) => localDate(new Date(+ym.slice(0,4),+ym.slice(5,7)-1+delta,1)).slice(0,7)
export const uid = () => Array.from(crypto.getRandomValues(new Uint8Array(16)),n=>n.toString(16).padStart(2,'0')).join('')
const text = v => v == null ? '' : String(v)
const clean = v => text(v).trim()
export const compare = (a,b) => b.date.localeCompare(a.date)
export const fmt = c => (c/100).toLocaleString('en-US',{maximumFractionDigits:2,minimumFractionDigits:2})
export const dec = c => (c/100).toFixed(2)

export function cents(value) {
  const s=clean(value).replace(/^[¥￥]\s*/,'')
  if(!/^(?:\d+|\d{1,3}(?:,\d{3})+)(?:\.\d{1,2}0*)?$/.test(s)) throw Error('金额须为非负数字，最多两位小数')
  const [whole,fraction='']=s.replaceAll(',','').split('.')
  const n=Number(whole)*100+Number((fraction+'00').slice(0,2))
  if(!Number.isSafeInteger(n) || n>999999999999) throw Error('金额超出范围')
  return n
}
export function dateTime(input) {
  if(input instanceof Date) input=input.toISOString().slice(0,19)
  const m=clean(input).match(/^(\d{4})[-/](\d{1,2})[-/](\d{1,2})(?:[ T]+(\d{1,2}):(\d{1,2})(?::(\d{1,2}))?)?$/)
  if(!m) throw Error('时间格式不正确')
  const [,year,month,day,h='0',min='0',sec='0']=m
  if(+year<1900 || +month<1 || +month>12 || +day<1 || +day>new Date(+year,+month,0).getDate() || +h>23 || +min>59 || +sec>59) throw Error('日期或时间无效')
  return year+'-'+pad(month)+'-'+pad(day)+' '+[h,min,sec].map(pad).join(':')
}
export function blankRecord(type='支出') {
  return {id:uid(),origin:'local',date:now(),type,amount:0,category:'',sub:'',from:'',to:'',note:'',flag:'',fee:0,coupon:0,tags:'',image:'',ref:''}
}
export function validate(r){
  if(!kinds.includes(r.type)) throw Error('不支持的类型 '+r.type)
  if(!flags.includes(r.flag)) throw Error('不支持的账单标记 '+r.flag)
  if(!Number.isSafeInteger(r.amount)||r.amount<0||(!r.amount&&!r.coupon)) throw Error('请填写金额')
  if(r.fee && (!transfer(r)||r.fee>r.amount+r.coupon)) throw Error('请核对手续费和账单类型')
  if(r.coupon && ['收入','退款'].includes(r.type)) throw Error('请核对优惠券和账单类型')
  if(r.date!==dateTime(r.date)) throw Error('请核对账单时间')
  return r
}
export function flow(r, budget=false) {
  if(budget ? r.flag.includes('预算') : r.flag.includes('收支')) return {income:0,expense:0}
  if(transfer(r)) return {income:0,expense:r.fee}
  if(r.type==='收入') return {income:r.amount,expense:0}
  return {income:0,expense:r.type==='退款'?-r.amount:r.amount}
}
export function totals(list, budget=false) {
  let income=0, expense=0
  for(const r of list){const f=flow(r,budget);income+=f.income;expense+=f.expense}
  return {income,expense,net:income-expense}
}
export function readCSV(input) {
  let s=input
  if(typeof input!=='string'){
    try{s=new TextDecoder('utf-8',{fatal:true}).decode(input)}
    catch{s=new TextDecoder('gb18030',{fatal:true}).decode(input)}
  }
  const parsed=Papa.parse(s.replace(/^\uFEFF/,'').replace(/\r\r\n/g,'\r\n'),{skipEmptyLines:'greedy',delimitersToGuess:[',','\t',';']})
  if(parsed.errors.some(e=>e.type==='Quotes')) throw Error('CSV 引号不完整，请重新从钱迹导出')
  return parsed.data
}
function parseRow(raw,original,batch){
  let {类型:type, 币种:currency, 账单标记:flag}=raw
  type=clean(type)
  if(type==='信用卡还款') type='还款'
  currency=clean(currency)
  if(currency && !['CNY','人民币','RMB','¥','￥'].includes(currency.toUpperCase())) throw Error('非人民币账单 '+currency)
  flag=clean(flag)
  flag=new Map([['nc',flags[1]],['nb',flags[2]],['nc&nb',flags[3]],['不计收支和预算',flags[3]]]).get(flag)??flag
  const coupon=cents(clean(raw.优惠券)||0), fee=cents(clean(raw.手续费)||0)
  // 原始导出表的金额是实付值。V10 模板则收录优惠前的总额。
  const amount=cents(raw.金额)-(original?0:coupon)
  const id=clean(raw.ID)
  if(typeof raw.ID==='number'&&!Number.isSafeInteger(raw.ID)) throw Error('ID 已被表格软件截断，请使用原始文件')
  const extra=Object.fromEntries(Object.entries(raw).filter(([k])=>!headers.includes(k)&&k!=='ID'&&k!=='关联账单'))
  return validate({id:id||uid(),external:!!id,origin:'qianji',batch,extra,
    date:dateTime(raw.时间),category:text(raw.分类),sub:text(raw.二级分类),type,amount,from:text(raw.账户1),to:text(raw.账户2),
    note:text(raw.备注),flag,fee,coupon,tags:text(raw.标签),image:text(raw.账单图片),ref:clean(raw.关联账单)})
}
export function columns(r) {
  return [r.date.slice(0,16),r.category,r.sub,r.type,dec(r.amount+r.coupon),r.from,r.to,r.note,r.flag,r.fee?dec(r.fee):'',r.coupon?dec(r.coupon):'',r.tags,r.image]
}
const keyOf = r=>JSON.stringify(columns(r))
export function preview(data, existing=[], name='钱迹账单') {
  const idx=data.findIndex(row=>['时间','类型','金额'].every(k=>row.map(clean).includes(k)))
  if(idx<0) throw Error('未找到时间、类型和金额列，请选择钱迹导出的 Excel 或 CSV')
  const head=data[idx].map(clean)
  if(new Set(head.filter(Boolean)).size!==head.filter(Boolean).length) throw Error('表头含有重复列')
  const original=head.some(s=>['ID','币种','账本','记账者','关联账单','已报销'].includes(s))
  const batch=uid(), ids=new Map(existing.map(r=>[r.id,r])), counts=new Map()
  for(const r of existing) {const k=keyOf(r);counts.set(k,(counts.get(k)||0)+1)}
  const result={records:[],errors:[],duplicates:0,conflicts:0,batch,name,original,total:0,broken:0}
  for(let i=idx+1;i<data.length;i++){
    const row=data[i]
    if(!row.some(clean)) continue
    result.total++
    try {
      if(row.some((v,j)=>!head[j]&&clean(v))) throw Error('存在没有列名的数据，请核对分隔符')
      const raw=Object.fromEntries(head.map((h,j)=>[h,row[j]??'']))
      const r=parseRow(raw,original,batch)
      if(ids.has(r.id)){
        const old=ids.get(r.id)
        if(keyOf(old)!==keyOf(r)||old.date!==r.date||old.ref!==r.ref) result.conflicts++
        else result.duplicates++
        continue
      }
      // 有原始 ID 的两笔交易即使同分钟同金额也要分别保留。
      const key=keyOf(r)
      if(!r.external&&counts.get(key)>0){
        counts.set(key,counts.get(key)-1);result.duplicates++;continue
      }
      result.records.push(r)
      ids.set(r.id,r)
    } catch(e) {result.errors.push({line:i+1,reason:e.message})}
  }
  if(!result.total) throw Error('表格没有账单')
  result.records.sort(compare)
  result.broken=result.records.filter(r=>r.ref&&!ids.has(r.ref)).length
  return result
}
export const eligible = r=>r.type!=='退款'
export const unsent = r=>r.origin==='local'&&!r.sent
export function exportPlan(rows,scope='new',start='',end=''){
  const list=rows.filter(r=>(scope==='all'||(scope==='local'?r.origin==='local':unsent(r)))&&
    (!start||r.date.slice(0,10)>=start)&&(!end||r.date.slice(0,10)<=end))
  return {list,ready:list.filter(eligible),skipped:list.filter(r=>!eligible(r)),
    risky:list.filter(r=>['报销','还款'].includes(r.type)).length,tags:list.filter(r=>r.tags).length}
}
function csv(table) {
  // 按钱迹原模板保留文本字段。对可能被电子表格执行的单元格单独提示。
  return '\uFEFF'+Papa.unparse(table,{newline:'\r\n'})+'\r\n'
}
export function toTemplate(list){
  if(!list.length) throw Error('没有可导出的账单')
  if(list.some(r=>!eligible(r))) throw Error('钱迹模板无法导入关联退款')
  return csv([headers,...list.map(columns)])
}
export function refundList(list){
  return csv([['时间','退款金额','原账单 ID','分类','二级分类','账户','备注'],...list.map(r=>[r.date,dec(r.amount),r.ref,r.category,r.sub,r.from,r.note])])
}
export const emptyBook = ()=>({format:'shizhang-v1',revision:0,rows:[],history:[],budget:0,theme:'auto',account:'',balances:{}})
export function checkBook(book) {
  if(book?.format!=='shizhang-v1'||!Array.isArray(book.rows)||!Array.isArray(book.history)||!Number.isSafeInteger(book.revision)
    || !Number.isSafeInteger(book.budget)||book.budget<0||!book.balances||typeof book.account!=='string'||!['auto','light','dark'].includes(book.theme)) throw Error('备份格式无效')
  const ids=new Set()
  for(const r of book.rows){
    if(!r?.id||ids.has(r.id)||!['qianji','local'].includes(r.origin)
      ||['id','ref','date','category','sub','from','to','note','tags','image'].some(k=>typeof r[k]!=='string')
      ||[r.fee,r.coupon,r.amount].some(c=>!Number.isSafeInteger(c)||c<0)) throw Error('备份账单损坏或重复')
    validate(r)
    ids.add(r.id)
  }
  if(book.history.some(h=>typeof h.name!=='string'||typeof h.date!=='string'||!Number.isInteger(h.count))||
    Object.values(book.balances).some(v=>!Number.isSafeInteger(v))) throw Error('备份设置损坏')
  return book
}
export function accountChange(r,name) {
  let n=0
  if(r.from===name) n+=['收入','退款'].includes(r.type)?r.amount:-r.amount
  if(transfer(r)&&r.to===name) n+=r.amount+r.coupon-r.fee
  return n
}
export const byDay=rows=>rows.reduce((map,r)=>{
  const key=r.date.slice(0,10)
  if(!map.has(key)) map.set(key,[])
  map.get(key).push(r)
  return map
},new Map())

