'use strict';

const $=s=>document.querySelector(s), all=s=>[...document.querySelectorAll(s)]
const phone=$('#phone'),screenEl=$('#screen'),stage=$('#stage'),dayEl=$('#day'),monthEl=$('#month'),sheet=$('#sheet'),overlay=$('#overlay')
const reduce=matchMedia('(prefers-reduced-motion: reduce)'),systemDark=matchMedia('(prefers-color-scheme:dark)')
const icon=name=>`<svg class="i" aria-hidden="true"><use href="symbols.svg#${name}"/></svg>`
const btn=(action,content,cls='',label='')=>`<button data-act="${action}" class="${cls}"${label?` aria-label="${label}"`:''}>${content}</button>`
const obj=categoryIcon
const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))
const types=['支出','收入','转账','还款']
// A repayment has transfer accounting and its own label and draft.
const entryKind=r=>r.t===2&&r.repayment?3:r.t
const pad=n=>String(n).padStart(2,'0'),stamp=d=>[d.getFullYear(),pad(d.getMonth()+1),pad(d.getDate())].join('-')
const date=s=>new Date(s+'T12:00:00'),today=()=>stamp(new Date()),shift=(s,n)=>{const d=date(s); d.setDate(d.getDate()+n);return stamp(d)}
const prevMonth=(s,n)=>{const d=date(s);d.setDate(1);d.setMonth(d.getMonth()+n);return stamp(d)}
const ym=s=>s.slice(0,7),monthName=s=>Number(s.slice(5,7))+'月',dayName=s=>monthName(s)+Number(s.slice(8))+'日',full=s=>s.slice(0,4)+'年'+dayName(s)
const week=['日','一','二','三','四','五','六'],weekName=s=>'周'+week[date(s).getDay()]
const totals=rows=>rows.reduce((a,r)=>(a[r.t]+=r.n,a),[0,0,0])
const currentTime=()=>{const d=new Date();return pad(d.getHours())+':'+pad(d.getMinutes())}
let uid=0
function demo(){
 const result=[],d=today()
 function put(s,h,c,title,amount,a=0,t=0){result.push({id:'d'+(++uid),s,h,c,title,n:Math.round(amount*100),a,t,note:''})}
 put(d,'19:32',0,'晚餐',38,0)
 put(d,'17:45',7,'电影票',42.8,1)
 put(d,'14:16',1,'冰美式',18,0)
 put(d,'12:08',12,'收到红包',66,0,1)
 put(d,'08:52',2,'地铁',4,1)
 put(d,'08:25',5,'可颂面包',12,0)
 let x=34563
 const rand=n=>{x=(x*16807)%2147483647;return x%n}
 const items=[[0,'午餐'],[3,'日用品'],[4,'游戏'],[1,'拿铁'],[5,'面包'],[0,'晚饭'],[2,'公交车'],[8,'居家'],[1,'柠檬茶'],[3,'超市'],[7,'电影'],[11,'书店'],[15,'车票'],[9,'耳机'],[2,'打车'],[10,'礼物']]
 for(let i=1;i<212;i++){
    const s=shift(d,-i)
    if(s.endsWith('-10'))put(s,'09:12',6,'工资',8600,2,1)
    if(i%11===0)put(s,'12:19',12,'收到红包',60,0,1)
    for(let j=0,k=2+rand(5);j<k;j++){
      const [c,title]=items[rand(items.length)]
      put(s,pad(7+j*2+rand(2))+':'+pad(rand(60)),c,title,5+rand(c===1||c===2||c===5?17:64)+rand(5)*.2,rand(3))
    }
 }
 return result
}
const key='banmei.preview.v1'
let rows,hidden=false,mode='light'
try{const saved=JSON.parse(localStorage.getItem(key));if(saved?.rows){rows=saved.rows;hidden=saved.hidden;mode=saved.mode}}catch{}
const freshBook=!rows&&books===initialAccounts
rows??=demo()
initializeFunds(freshBook)
readFrequency(rows)
for(const r of rows){if(r.id==='d1'&&r.c===0&&r.title==='日式拉面'&&!r.note)r.title='晚餐';if(r.t===1&&r.c===13)r.c=46}
function persist(next=rows){
 try{
   localStorage.setItem(key,JSON.stringify({rows:next,hidden,mode}))
   rows=next
   return true
 }catch{toast('当前浏览器无法保留修改');return false}
}
function setTheme(){const dark=mode==='dark'||(mode==='auto'&&systemDark.matches);document.documentElement.classList.toggle('dark',dark);tintTheme()}
systemDark.addEventListener('change',setTheme)
const money=(n,short=false)=>hidden?'••••':(n/100).toLocaleString('en-US',{minimumFractionDigits:short?0:2,maximumFractionDigits:2})
const yuan=n=>hidden?'••••':'¥'+money(n)
const big=n=>{let [a,b]=money(n).split('.');return `<div class="big ${a.length>10?'huge':a.length>5?'tiny':a.length>3?'compact':''}"><i>¥</i>${a}<span class="cents">${b?'.'+b:''}</span></div>`}
const sign=r=>r.t===0?'−':r.t===1?'+':''
const amount=r=>`<span class="amt ${r.n>=10000000?'large':''} ${cashClass(r.t)}">${hidden?'':sign(r)}${money(r.n)}</span>`
let active=today(),tab=0,filter=-1,scale=1,monthView=ym(active),statsView=monthView,toastTimer
const sorted=rs=>rs.slice().sort((a,b)=>(b.s+b.h).localeCompare(a.s+a.h))
const forDay=d=>sorted(rows.filter(r=>r.s===d)),forMonth=m=>sorted(rows.filter(r=>ym(r.s)===m))
const find=id=>rows.find(r=>r.id===id)
const anim=(el,frames,ms=300,easing='cubic-bezier(.2,.8,.2,1)')=>el?.animate(frames,{duration:reduce.matches?1:ms,easing})
function fit(){scale=matchMedia('(min-width:560px) and (min-height:510px)').matches?Math.min(1,(innerHeight-46)/894,(innerWidth-46)/422):1;document.documentElement.style.setProperty('--fit',scale)}
function toast(msg){const t=$('#toast');t.textContent=msg;t.classList.add('show');clearTimeout(toastTimer);toastTimer=setTimeout(()=>t.classList.remove('show'),1700)}
function row(r,timeline=false){
 const names=esc(accounts[r.a])+(r.t===2?' → '+esc(accounts[r.b]):'')
 const meta=timeline?names+(r.t!==2&&r.note?' · '+esc(r.note):''):dayName(r.s)+' · '+r.h+' · '+names
 return btn('detail/'+r.id,(timeline?`<time>${r.h}</time>`:'')+recordIcon(r)+`<span class="rtext"><b>${esc(itemTitle(r))}</b><small>${meta}</small></span>`+amount(r),'row')
}
const list=(rs,timeline=false)=>`<div class="list${timeline?' timeline':''}">${rs.map(r=>row(r,timeline)).join('')}</div>`
const empty=(text,action='')=>`<div class="empty">${obj(14)}${text}${action}</div>`
const names=['账单','月历','报告','钱包']
$('nav').innerHTML=names.map((s,i)=>btn('tab/'+i,icon(['Rows3','CalendarDays','ChartNoAxesColumn','Wallet'][i])+s)).join('')
function headings(){
 const m=monthView+'-01'
 $('#title').innerHTML=tab===0?btn('calendar',dayName(active)+icon('ChevronDown'),'title')+`<small>${weekName(active)}</small>`+(active!==today()?btn('today','今天','link'):''):tab===1?btn('pickmonth',m.slice(0,4)+'年'+monthName(m)+icon('ChevronDown'),'title'):`<h1>${names[tab]}</h1>`
 $('nav').style.setProperty('--pos',tab)
 all('nav button').forEach((b,i)=>b.setAttribute('aria-current',String(tab===i)))
 if(tab>1)return
 recap(tab===1?forMonth(monthView):forDay(active))
}
function showDay(){
 const a=forDay(active).filter(r=>filter<0||entryKind(r)===filter)
 dayEl.innerHTML=`<div class="section"><h2>明细</h2><small>${a.length} 笔</small><div class="end">${btn('allRows','全部账单','filtered')}${btn('filter',(filter===-1?'筛选':types[filter])+icon('ListFilter'),filter>=0?'filtered':'','筛选明细')}</div></div>`+(a.length?list(a,true):'')
 linkRow()
}
function dayTotal(n){
 if(hidden)return '•••'
 if(n>=10000000000)return +(n/10000000000).toPrecision(2)+'亿'
 if(n>=1000000)return +(n/1000000).toPrecision(2)+'万'
 if(n>=100000)return String(Math.round(n/100))
 return money(n,true)
}
function showMonth(){
 const first=monthView+'-01',len=date(shift(prevMonth(first,1),-1)).getDate(),padDays=(date(first).getDay()+6)%7
 let cells='<span></span>'.repeat(padDays)
 const records=forMonth(monthView)
 for(let n=1;n<=len;n++){
    const d=monthView+'-'+pad(n),a=records.filter(r=>d===r.s),[out,inc]=totals(a)
    const sprites=Array.from(new Map(a.map(r=>[r.c+'-'+(r.sub||''),r])).values()).slice(0,2).map(recordIcon).join('')
    const net=out||inc,kind=out?'expense':inc?'income':'neutral'
    cells+=btn('day/'+d,`<span>${n}</span><span class="cluster">${sprites}</span><small class="${kind}">${a.length?(out?'':inc?'+':'')+dayTotal(net):''}</small>`,`cell ${d===active?'active':''} ${d===today()?'today':''} ${d>today()?'next':''}`,dayName(d)+' '+a.length+' 笔'+(a.length?' 支出 '+yuan(out)+' 收入 '+yuan(inc):''))
 }
 monthEl.style.setProperty('--weeks',Math.ceil((padDays+len)/7))
 monthEl.innerHTML=`<div class="monthnav">${btn('monthRows','本月明细 · '+records.length+' 笔'+icon('ChevronRight'),'link')}<div>${btn('month/-1',icon('ChevronLeft'),'','上个月')}${btn('today','今天','link')}${btn('month/1',icon('ChevronRight'),'','下个月')}</div></div><div class="week">${[...week.slice(1),week[0]].map(w=>`<span>${w}</span>`).join('')}</div><div class="grid">${cells}</div>`
}
function render(){
 setTheme();headings()
 $('#ledger').hidden=tab>1;$('#morePage').hidden=tab!==2
 if(tab<2){showDay();showMonth();rest()}
 const header=$('#app header'),panel=$('#morePage')
 if(tab===2){
   mountReport(panel)
   if(header.parentNode!==panel)panel.prepend(header)
 }else if(header.parentNode===panel)$('#app').prepend(header)
 walletView(tab===3)
}
function rest(){
 for(const [el,n] of [[dayEl,0],[monthEl,1]]){
    el.style.opacity=tab===n?1:0;el.style.pointerEvents=tab===n?'auto':'none';el.inert=tab!==n;el.style.transform=''
 }
 $('#flight').replaceChildren()
}

// One continuous day-to-month transition. Measure both endpoints in logical points.
let morph=null,frame=0,drag=null,pinch=null
function prepare(day=active){
 if(morph||tab>1)return
 if(tab===1){active=day;filter=-1;showDay();dayEl.scrollTop=0;all('.cell').forEach(el=>el.classList.toggle('active',el.dataset.act==='day/'+day))}
 else {monthView=ym(active);showMonth();monthEl.scrollTop=0}
 const cell=monthEl.querySelector('.active')
 if(!cell)return
 const bounds=stage.getBoundingClientRect()
 const point=rect=>[(rect.x+rect.width/2-bounds.left)/scale,(rect.y+rect.height/2-bounds.top)/scale]
 let [cx,cy]=point(cell.querySelector('.cluster').getBoundingClientRect())
 if(tab===0&&cy>stage.offsetHeight-105){monthEl.scrollTop+=cy-stage.offsetHeight+130;[cx,cy]=point(cell.querySelector('.cluster').getBoundingClientRect())}
 const layer=$('#flight'),icons=[]
 monthEl.style.transformOrigin=`${cx}px ${cy}px`
 dayEl.style.transformOrigin=`${cx}px ${cy}px`
 for(const el of dayEl.querySelectorAll('.obj')){
   const [x,y]=point(el.getBoundingClientRect())
   if(y<0||y>stage.offsetHeight)continue
   const copy=el.cloneNode(true)
   icons.push({copy,el,x,y,w:el.offsetWidth})
   layer.append(copy);el.style.visibility='hidden'
 }
 morph={cx,cy,icons,q:tab,was:tab}
}
const mix=(a,b,t)=>a+(b-a)*t,clamp=t=>Math.max(0,Math.min(1,t))
function paint(q){
 if(!morph)return
 morph.q=q
 const {cx,cy,icons}=morph
 dayEl.style.opacity=clamp(1-q*1.85);dayEl.style.transform=`scale(${1-.32*q})`
 monthEl.style.opacity=clamp((q-.24)*1.39);monthEl.style.transform=`scale(${1+(1-q)**2*.9})`
 icons.forEach(({copy,x,y,w},i)=>{
    const t=clamp(q*(1+i*.015)),s=mix(1,18/w,t)
    copy.style.transform=`translate3d(${mix(x,cx+(i?5:-4),t)-w*s*.5}px,${mix(y,cy,t)-w*s*.5}px,0) scale(${s})`
    copy.style.opacity=clamp((1-t)*5)
 })
}
function finish(port){
 if(!morph)return
 const {icons,was}=morph
 icons.forEach(o=>o.el.style.visibility='')
 morph=null;tab=port;rest();headings();linkRow()
 if(was!==tab){anim($('.recap'),[{opacity:.45,transform:'translateY(5px)'},{opacity:1,transform:'none'}],210);anim($('#title'),[{opacity:.4},{opacity:1}],230)}
}
function settle(dest){
 if(!morph)return
 const start=performance.now(),from=morph.q,dur=reduce.matches?0:Math.max(135,Math.abs(dest-from)*445)
 cancelAnimationFrame(frame)
 function tick(t){
    if(!morph)return
    const p=dur?clamp((t-start)/dur):1
    paint(mix(from,dest,1-(1-p)**3))
    if(p<1)frame=requestAnimationFrame(tick)
    else finish(dest)
 }
 frame=requestAnimationFrame(tick)
}
let navigation=0
function go(n,d){
 const request=++navigation
 if(morph)return
 if(n===3&&tab!==3){
   const deck=walletView(false)
   if(!deck.ready){
      deck.loaded.then(()=>{if(request===navigation&&overlay.hidden&&!pickerPanel)go(n,d)})
      return
   }
 }
 if(tab!==n&&n<2&&tab<2){prepare(d||active);settle(n);return}
 if(n===0){active=d||today();filter=-1;monthView=ym(active)}
 if(n===1)monthView=ym(active)
 if(n===2&&tab!==2)statsView=monthView
 tab=n;render()
 if(n===3)return
 const el=tab===0?dayEl:tab===1?monthEl:$('#morePage')
 el.scrollTop=0;anim(el,[{opacity:.85,transform:'translateY(6px)'},{opacity:1,transform:'none'}],240)
}
function change(n){
 let page=tab?monthEl:dayEl
 if(tab===0){active=shift(active,n);monthView=ym(active)}
 else if(tab===1){monthView=ym(prevMonth(monthView+'-01',n));active=monthView===ym(today())?today():monthView+'-01'}
 else if(tab===2){reportMonth(ym(prevMonth(statsView+'-01',n)));return}
 render();page.scrollTop=0
 anim(page,[{opacity:.88,transform:`translateX(${n*18}px)`},{opacity:1,transform:'none'}],280)
}
const led=$('#ledger')
const gap=ts=>Math.hypot(ts[0].clientX-ts[1].clientX,ts[0].clientY-ts[1].clientY)
function nearest(x,y){
 const cells=all('.cell')
 return cells.map(el=>{const r=el.getBoundingClientRect();return [el.dataset.act.slice(4),Math.hypot(r.x+r.width/2-x,r.y+r.height/2-y)]}).sort((a,b)=>a[1]-b[1])[0]?.[0]||active
}
led.addEventListener('touchstart',e=>{
 const t=e.touches
 if(t.length!==2||morph)return
 e.preventDefault();cancelDrag()
 const d=tab===1?nearest((t[0].clientX+t[1].clientX)/2,(t[0].clientY+t[1].clientY)/2):active
 prepare(d);pinch={distance:gap(t),start:tab}
},{passive:false})
led.addEventListener('touchmove',e=>{
 if(!pinch||e.touches.length!==2)return
 e.preventDefault();paint(clamp(pinch.start+(pinch.distance-gap(e.touches))/125))
},{passive:false})
for(const ev of ['touchend','touchcancel'])led.addEventListener(ev,e=>{
 if(!pinch||!morph||e.touches.length===2)return
 settle(ev==='touchcancel'?tab:Math.abs(morph.q-tab)>.35?1-tab:tab);pinch=null
})
for(const ev of ['gesturestart','gesturechange','gestureend'])led.addEventListener(ev,e=>e.preventDefault())
function cancelDrag(){if(drag)drag.el.style.transform='';drag=null}
led.addEventListener('pointerdown',e=>{
 if(e.button||morph||!e.isPrimary||e.target.closest('#summary'))return
 drag={sx:e.clientX,sy:e.clientY,el:tab?monthEl:dayEl,x:0}
})
let swallow=0
addEventListener('pointermove',e=>{
 if(!drag||pinch)return
 const dx=(e.clientX-drag.sx)/scale,dy=(e.clientY-drag.sy)/scale
 if(!drag.x&&Math.abs(dy)>Math.abs(dx)&&Math.abs(dy)>5)return cancelDrag()
 if(Math.abs(dx)>10||drag.x){drag.x=dx;drag.el.style.transform=`translateX(${dx*.62}px)`}
})
addEventListener('pointercancel',cancelDrag)
addEventListener('pointerup',()=>{
 if(!drag)return
 const {x,el}=drag;cancelDrag();if(!x)return
 swallow=performance.now()+180
 if(Math.abs(x)>57)change(x<0?1:-1)
 else anim(el,[{transform:`translateX(${x*.62}px)`},{transform:'none'}],180)
})
led.addEventListener('wheel',e=>{if(e.ctrlKey){e.preventDefault();const n=e.deltaY>0?1:0;if(tab!==n&&!morph)go(n,tab===1?nearest(e.clientX,e.clientY):active)}},{passive:false})
const accountRows=i=>sorted(rows.filter(r=>r.a===i||(r.t===2&&r.b===i)))

let view='',draft=null,lastFocus,originRow=null
const closeBtn=()=>btn('close',icon('X'),'round','关闭')
function show(id,title,html,right='',direct=false){
 if(id==='detail'&&originRow&&sheet.contains(originRow)&&!sharedDetail){
   presentRecord(originRow,title,html,right);return
 }
 const markup=`<div class="grip"></div><div class="sheetHead">${closeBtn()}<h2>${esc(title)}</h2><div>${right}</div></div><div class="body">${html}</div>`
 if(id==='editor'&&(view==='detail'||editorLayer)){
    if(editorLayer){editorLayer.finish();editorLayer.layer.innerHTML=markup}
    else openEditor(markup,title)
    view=id;return
 }
 const from=overlay.hidden?0:panelHeight($('.focusRecord')||sheet)
 cancelExit(overlay)
 if(sharedDetail)sharedDetail.clean()
 const was=overlay.hidden
 if(was)lastFocus=document.activeElement
 view=id;overlay.hidden=false;$('#app').inert=true
 sheet.className=id;sheet.setAttribute('aria-label',title)
 sheet.innerHTML=markup
 if(!direct){
   openSurface(overlay,sheet,from)
 }
}
function close(saved=false){
 if(lowFunds){lowFunds();return}
 if(pickerPanel){dismissPicker();return}
 if(choosing){exitCategories();return}
 if(editorLayer){
   if(!saved){editorLayer.back();return}
   const activeEditor=editorLayer
   activeEditor.finish()
   view=''
   leaveSurface(overlay,activeEditor.layer,()=>{
      activeEditor.clear()
      if(sharedDetail)sharedDetail.clean()
      view='';overlay.hidden=true;$('#app').inert=false
   })
   return
 }
 if(sharedDetail){sharedDetail.back();return}
 if(overlay.hidden)return
 view=''
 const done=()=>{if(view)return;overlay.hidden=true;$('#app').inert=false;lastFocus?.focus({preventScroll:true})}
 leaveSurface(overlay,sheet,done)
}
const choice=(a,s,on)=>btn(a,`<span>${s}</span>`+(on?icon('Check'):''),'option'+(on?' on':''))
const cashClass=t=>['expense','income','neutral'][t]||'neutral'
let greenOut=false
try{greenOut=localStorage.getItem('banmei.cashColors')==='greenOut'}catch{}
function setCashColors(swap,remember=true){
 greenOut=swap
 document.documentElement.dataset.out=swap?'green':'red'
 if(remember)try{localStorage.setItem('banmei.cashColors',swap?'greenOut':'redOut')}catch{toast('配色暂时无法保存')}
 for(const [i,el] of all('.colorChoice').entries())el.setAttribute('aria-pressed',String(+swap===i))
}
setCashColors(greenOut,false)
function colorChoice(swap){
 const red=swap?'mint':'coral',green=swap?'coral':'mint'
 return `<button class="colorChoice" aria-pressed="${greenOut===swap}" aria-label="${swap?'支出绿色，收入红色':'支出红色，收入绿色'}" data-act="colors/${+swap}"><span class="${red}">支出 <b>−100</b></span><span class="${green}">收入 <b>+100</b></span>${icon('Check')}</button>`
}
function prefs(direct=false){
 show('prefs','设置',`<div class="identity"><img src="icon.png" width="55" height="55" alt=""><div><h2>半枚</h2><div class="muted">示例账本 · ${rows.length} 笔</div></div></div><h3>外观</h3><div class="seg">${['浅色','深色','跟随系统'].map((v,i)=>btn('theme/'+i,v,['light','dark','auto'][i]===mode?'sel':'')).join('')}</div><details class="paletteOptions"><summary>主题色与收支配色</summary>${tintSettings()}<h3>收支颜色</h3><div class="cashColors">${colorChoice(false)}${colorChoice(true)}</div></details><div class="options">${usageSwitch()}${choice('hide','隐藏金额',hidden)}${btn('reset','重置示例账本','option danger')}</div><p class="caption">示例账本仅保存在此浏览器。</p>`,'',direct)
 sheet.querySelector('.colorTrack input').oninput=e=>{hue=+e.target.value;chooseTint(tints.length)}
}
function calendarPicker(){
 const y=Number(pickingYear)
 show('picker','选择月份',`<div class="monthnav">${btn('year/-1',icon('ChevronLeft'),'','上一年')}<strong>${y} 年</strong>${btn('year/1',icon('ChevronRight'),'','下一年')}</div><div class="pick">${Array.from({length:12},(_,i)=>btn('pick/'+pad(i+1),(i+1)+' 月',i+1===Number(monthView.slice(5))?'primary':'')).join('')}</div>`)
}
let pickingYear
function detail(id){
 const r=find(id)
 if(!r)return
 const fields=[['类型',types[entryKind(r)]],['分类',r.t===2?'':esc(cats[r.c]+(r.sub?' / '+r.sub:''))],['账户',esc(accounts[r.a]+(r.t===2?' 转 '+accounts[r.b]:''))],['时间',full(r.s)+' '+r.h],['备注',esc(r.note)]]
 show('detail','账单详情',`<div class="record">${recordIcon(r)}<h2>${esc(itemTitle(r))}</h2>${amount(r)}</div><div class="options">${fields.filter(p=>p[1]).map(([k,v])=>`<div class="option"><span class="muted">${k}</span><span>${v}</span></div>`).join('')}</div>${btn('remove/'+id,icon('Trash2')+'删除账单','danger wide')}`,btn('edit/'+id,'编辑','link'))
}
function search(browse=false){
 show('search',browse?'全部账单':'搜索账单',`<label class="searchbar">${icon('Search')}<input id="query" placeholder="分类、备注、账户或金额" type="search" aria-label="搜索内容" autocomplete="off"></label><div id="results"></div>`,'',true)
 openSearch(!browse)
}
function monthRows(month){
 const records=sorted(forMonth(month))
 show('results',monthName(month+'-01')+'明细',records.length?list(records):empty('本月暂无记录'))
}
let kindDrafts,transferChosen
function changeEntryKind(kind,recipient){
 const old=entryKind(draft)
 if(old===kind)return
 const {a,b,c,sub}=draft
 kindDrafts[old]={a,b,c,sub}
 draft.changed=true
 draft.t=kind===3?2:kind
 draft.repayment=kind===3
 if(kindDrafts[kind])Object.assign(draft,kindDrafts[kind])
 else{
   draft.c=[0,6,13,13][kind];draft.sub=''
   if(kind===3){
     const credit=walletOrder().filter(i=>isCredit(books[i].type))
     if(old===2&&transferChosen){
       draft.a=a;draft.b=b
     }else{
       const manual=manualAccounts[old]!==undefined
       draft.b=recipient??(manual&&credit.includes(a)?a:credit.length===1?credit[0]:-1)
       draft.a=(manual||old===2)&&!credit.includes(a)?a:-1
     }
   }else{
     if(!books[a])draft.a=0
     if(kind===2&&(!books[b]||draft.a===b))draft.b=(draft.a+1)%accounts.length
     applyAccountDefault(draft)
   }
 }
}
function entry(id,repay=false,recipient){
 kindDrafts=[]
 editorOrder=null;recordedPick="";manualAccounts=[]
 const r=find(id)
 transferChosen=r?.t===2&&!r.repayment
 draft=r?{...r,raw:(r.n/100).toFixed(2)}:{id:'',s:tab===0?active:today(),h:currentTime(),a:0,b:1,n:0,t:0,c:0,title:'',note:'',raw:''}
 applyAccountDefault(draft)
 if(repay)changeEntryKind(3,recipient)
 drawEditor()
}
function drawEditor(keep=false){
 const oldKind=keep?$('.editor .seg .sel')?.dataset.act:null
 const d=draft,kind=entryKind(d)
 show('editor',d.id?'编辑账单':'记一笔',`<div class="seg">${types.map((s,i)=>btn('kind/'+i,s,kind===i?'sel':'')).join('')}</div>
 <div class="readout">${currentLabel(d)}<span id="digits"></span></div>
 ${d.t===2?`<div class="transfer"><div>${d.repayment?'付款账户':'转出'}${accountChip('a',d.a)}</div>${icon('ChevronRight')}<div>${d.repayment?'还款至':'转入'}${accountChip('b',d.b)}</div>${d.repayment?'<small>仅记账，不实际扣款</small>':''}</div>`:`<div class="category">${categorySlots(d)}</div>`}
 <div class="entryMeta">${d.t===2?'':accountChip('a',d.a)}${btn('dateControl',icon('Calendar')+'<span>'+(d.s===today()?'今天':d.s===shift(today(),-1)?'昨天':d.s.slice(0,4)===today().slice(0,4)?dayName(d.s):d.s.replaceAll('-','/'))+'</span>','select','选择记账日期')}${btn('timeControl',icon('Clock')+d.h,'select clockChoice','选择时间')}</div>
 <input id="note" placeholder="添加备注…" value="${esc(d.note)}" maxlength="90" autocomplete="off" aria-label="备注">
 <div class="pad">${['1','2','3','back','4','5','6','clear','7','8','9','save','.','0','00'].map(k=>btn('key/'+k,k==='back'?icon('Delete'):k==='clear'?'清空':k==='save'?'完成':k,k==='save'?'primary save':k==='clear'?'clear':'',k==='back'?'删除一位':'')).join('')}</div>`,'',keep)
 $('#note').oninput=e=>d.note=e.target.value
 readout()
 $('.category')?.classList.toggle('incomeGrid',d.t===1)
 const editor=editorLayer?.layer||sheet
 editor.dataset.kind=d.t
 if(keep&&oldKind&&oldKind!=='kind/'+kind){
   const k=Number(oldKind.split('/')[1])
   const dir=Math.sign(kind-k)
   revealPane(editor.querySelector('.category,.transfer'),dir*20)
   revealPane(editor.querySelector('.entryMeta'),dir*8)
   anim(editor.querySelector('.readout .obj'),[{transform:'scale(.78)'},{transform:'none'}],215)
   const line=editor.querySelector('.seg')
   line.style.setProperty('--kind',k)
   void line.offsetWidth
 }
 editor.querySelector('.seg').style.setProperty('--kind',kind)
 if(!keep&&editorLayer)editorLayer.open()
}
function readout(){
 const raw=draft.raw
 $('#digits').innerHTML='<i>¥</i>'+ (raw||'0.00')
 $('#digits').className=(raw?cashClass(draft.t):'muted')+(raw.length>8?' small':'')
}
function breakdown(c,kind=0){
 const rs=forMonth(statsView).filter(r=>r.t===kind&&r.c===c)
 const sets=new Map()
 for(const r of rs){const name=itemTitle(r);if(!sets.has(name))sets.set(name,{r,n:0,count:0});const v=sets.get(name);v.n+=r.n;v.count++}
 const split=(sets.size>1||[16,17].includes(c))?'<h3>细项合计</h3><div class="options">'+Array.from(sets).sort((a,b)=>b[1].n-a[1].n).map(([label,g])=>btn('subset/'+c+'/'+encodeURIComponent(label),recordIcon(g.r)+'<span class="rtext"><b>'+esc(label)+'</b><small>'+g.count+' 笔</small></span><span class="amt '+cashClass(kind)+'">'+yuan(g.n)+'</span>','row')).join('')+'</div><h3>全部记录</h3>':''
 show('results',monthName(statsView+'-01')+' · '+cats[c],split+list(rs))
}
function keyTap(k){
 if(lowFunds||view!=='editor')return
 let d=draft,raw=d.raw
 if(k==='save'){
   const n=Math.round(Number(raw)*100)
   if(!n)return toast('请输入金额')
   if(d.repayment&&(!books[d.a]||!books[d.b]))return toast('请先选择付款账户和还款账户')
   if(d.t===2&&d.a===d.b)return toast('请选择两个不同的账户')
   const prev=find(d.id),id=d.id||'n'+Date.now()
   const title=d.t===2?types[entryKind(d)]:d.sub||(!d.changed&&prev&&prev.c===d.c&&prev.t===d.t?prev.title:cats[d.c])
   if(!checkFunds(prev,{...d,n}))return
   const r={...d,n,id,title};delete r.raw;delete r.changed;if(!r.repayment)delete r.repayment
   markAccountUse(r,prev)
   if(!persist(prev?rows.map(x=>x.id===id?r:x):[r,...rows]))return
   notePick(d,true);close(true)
   tab=0;monthView=ym(d.s);active=d.s;filter=-1;scope=active+'-'+(forDay(active).find(x=>x.t!==2)?.id||id);featured=id;render();dayEl.scrollTop=0
   const el=dayEl.querySelector('[data-act="detail/'+id+'"]')
   if(el){
      if(el.offsetTop+el.offsetHeight>dayEl.clientHeight-100)dayEl.scrollTop=el.offsetTop-95
      anim(el,[{opacity:0,transform:'translateY(26px)'},{opacity:1,transform:'none'}],420)
   }
   anim($('.feature .checkLeaf'),[{opacity:.5,transform:'scale(.95)'},{opacity:1,transform:'none'}],290);return
 }
 if(k==='back')raw=raw.slice(0,-1)
 else if(k==='clear')raw=''
 else if(k==='.')raw=raw.includes('.')?raw:(raw||'0')+'.'
 else raw=(raw+k).replace(/^0+(?=\d)/,'')
 if(/^\d{0,7}(\.\d{0,2})?$/.test(raw)){d.raw=raw;readout()}
}
function route(action){
 const [op,v]=action.split('/'),i=+v
 switch(op){
 case 'pickAccount':accountList(v);break
 case 'newAccount':editAccount();break
 case 'repay':entry(null,true,v===undefined?undefined:i);break
 case 'allRows':search(true);break
 case 'monthRows':monthRows(tab===2?statsView:monthView);break
 case 'editAccount':editAccount(i);break
 case 'dateControl':chooseDate();break
 case 'timeControl':chooseTime();break
 case 'tab':go(i);break
 case 'calendar':go(1);break
 case 'day':go(0,v);break
 case 'today':if(tab===1){active=today();monthView=ym(active);render();monthEl.scrollTop=0}else go(0);break
 case 'month':change(i);break
 case 'stats':reportMonth(v);break
 case 'reportMonth':reportPicker();break
 case 'reportKind':case 'chart':case 'column':case 'sectorBar':case 'focusCategory':case 'clearFocus':case 'focusDetails':reportAction(op,i,Number(action.split('/')[2]));break
 case 'pickmonth':pickingYear=monthView.slice(0,4);calendarPicker();break
 case 'year':pickingYear=Math.max(1900,Math.min(2099,+pickingYear+i));calendarPicker();break
 case 'pick':monthView=pickingYear+'-'+v;pickingYear=null;active=monthView===ym(today())?today():monthView+'-01';close();render();monthEl.scrollTop=0;break
 case 'prefs':prefs();break
 case 'usage':switchUsage();break
 case 'tint':chooseTint(i);break
 case 'colors':setCashColors(!!i);break
 case 'theme':{
   mode=['light','dark','auto'][i];persist();setTheme()
   sheet.querySelectorAll('.seg button').forEach((node,j)=>node.classList.toggle('sel',j===i))
   break
 }
 case 'hide':hidden=!hidden;persist();render();if(view==='prefs')prefs(true);break
 case 'reset':show('reset','重置示例账本',`<p class="caption">网页里的账单将恢复到初始状态。手机账本不受影响。</p>${btn('resetOK','确认重置','wide danger')}`);break
 case 'resetOK':if(!resetSampleFunds())return toast('重置失败');active=today();filter=-1;monthView=statsView=ym(active);tab=0;hidden=false;persist();close();render();dayEl.scrollTop=0;toast('已恢复示例账本');break
 case 'filter':if(v==null)show('filter','筛选明细',`<div class="options">${['全部',...types].map((s,j)=>choice('filter/'+(j-1),s,j-1===filter)).join('')}</div>`);else{filter=i;close();headings();showDay();dayEl.scrollTop=0}break
 case 'search':search();break
 case 'account':{const rs=accountRows(i);show('results',accounts[i],rs.length?list(rs):empty('还没有记录'));break}
 case 'bycat':breakdown(i,report?.kind||0);break
 case 'subset':{const rs=forMonth(statsView).filter(r=>r.t===(report?.kind||0)&&r.c===i)
   const label=decodeURIComponent(action.split('/').slice(2).join('/'))
   show('results',label,list(rs.filter(r=>itemTitle(r)===label)));break}
 case 'detail':if(tab===0&&originRow&&dayEl.contains(originRow))selectInWheel(v);detail(v);break
 case 'remove':show('confirm','删除这笔账单？',`<p class="caption">删除后，账户余额会同步更新。</p>${btn('delete/'+v,'确认删除','danger wide')}`,btn('detail/'+v,'取消','link'));break
 case 'delete':if(!checkFunds(find(v),null)||!persist(rows.filter(r=>r.id!==v)))return;close();render();toast('已删除');break
 case 'add':case 'edit':entry(v);break
 case 'kind':if(entryKind(draft)!==i){changeEntryKind(i);drawEditor(true)}break
 case 'cat':catTap(i);break
 case 'allCats':openCategories();break
 case 'chooseSub':openCategories(draft.c);break
 case 'key':keyTap(v);break
 case 'close':close();break
 }
}
screenEl.addEventListener('click',e=>{
 if(swallow>performance.now()||morph)return
 if(e.target===overlay)return close()
 const button=e.target.closest('[data-act]'),action=button?.dataset.act
 originRow=button?.classList.contains('row')?button:null
 if(action)route(action)
 originRow=null
})
document.addEventListener('keydown',e=>{
 if(lowFunds){if(e.key==='Escape')lowFunds();return}
 if(pickerPanel){if(e.key==='Escape')dismissPicker();return}
 if(choosing){if(e.key==='Escape')exitCategories();return}
 if(e.key==='Escape')return close()
 if(/INPUT|SELECT|TEXTAREA/.test(e.target.tagName)||e.ctrlKey||e.metaKey||morph)return
 if(view==='editor'&&/^(?:\d|\.|Backspace|Enter)$/.test(e.key)){e.preventDefault();keyTap(e.key==='Backspace'?'back':e.key==='Enter'?'save':e.key)}
 else if(!view){
   if(e.key==='+'||e.key==='n')entry()
   if(e.key==='c')go(tab===1?0:1,active)
   if(e.key==='/' ){e.preventDefault();search()}
   if(tab<3&&['ArrowLeft','ArrowRight'].includes(e.key))change(e.key==='ArrowLeft'?-1:1)
 }
})
let down=null
sheet.addEventListener('pointerdown',e=>{if(e.target.closest('button')||!e.target.closest('.grip,.sheetHead'))return;down=e.clientY;sheet.setPointerCapture(e.pointerId)})
sheet.addEventListener('pointermove',e=>{if(down!=null)sheet.style.transform=`translateY(${Math.max(0,(e.clientY-down)/scale)}px)`})
function releaseSheet(e){if(down==null)return;const d=(e.clientY-down)/scale;sheet.style.transform='';down=null;if(d>95)close();else anim(sheet,[{transform:`translateY(${Math.max(0,d)}px)`},{transform:'none'}],220)}
sheet.onpointerup=sheet.onpointercancel=releaseSheet
window.addEventListener('resize',fit)
const deepLinks=['#day','#month','#report','#wallet']
tab=Math.max(0,deepLinks.indexOf(location.hash))
fit();render()
window.addEventListener('hashchange',()=>{
   const n=deepLinks.indexOf(location.hash)
   if(n!==-1){close();go(n,active)}
})
