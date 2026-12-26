const accountKey='banmei.accounts.v1'
const accountTypes=[
 ['电子钱包','Wallet',0,['微信','支付宝','云闪付','京东金融']],
 ['储蓄卡','Landmark',1],['信用卡','CreditCard',2],
 ['现金','Banknote',3],['信用支付','Calendar',4,['花呗','京东白条','美团月付','微信分付']],
 ['存款','Coins',5],['投资','ChartNoAxesColumn',0,['蚂蚁财富','同花顺','雪球','东方财富','基金','股票']],
 ['储值卡','WalletCards',1,['交通卡','饭卡','礼品卡','会员储值']],
 ['借出','Plus',0],['借入','Minus',4],['其他','Ellipsis',2]
]
const bankNames=['招商银行','工商银行','建设银行','中国银行','农业银行','交通银行','邮储银行','平安银行','中信银行','民生银行','兴业银行','光大银行','浦发银行']
const cardPaint=['#11aa77','#2679ea','#292e40','#ff8540','#9262df','#238d9d']
const initialAccounts=[['微信',0,0,'微信'],['支付宝',0,1,'支付宝'],['银行卡',1,2,''],['现金',3,3,'']].map(([name,type,paint,issuer])=>({name,type,paint,issuer}))
let books=initialAccounts
try{
 const saved=JSON.parse(localStorage.getItem(accountKey))
 if(Array.isArray(saved)&&saved.length>=4&&saved.every(a=>typeof a.name==='string'&&accountTypes[a.type]&&cardPaint[a.paint]))books=saved
}catch{}
const accounts=books.map(a=>a.name)
// Rebuild from committed entries so undoing, deleting or reclassifying a
// transaction can never leave a stale default in a separate preferences store.
let accountHistory,manualAccounts=[]
function lastAccounts(){
 if(accountHistory?.rows===rows&&accountHistory.books===books)return accountHistory.byCategory
 const byCategory=new Map()
 for(const r of rows){
   if(r.t===2||!books[r.a])continue
   // Older user entries have a creation timestamp in their ID. Seed data
   // (d1, d2, ...) is not a personal preference.
   const when=r.accountUse??(/^n\d+$/.test(r.id)?Number(r.id.slice(1)):0)
   if(!when)continue
   const parent=idFor(r.t,r.c)
   const keys=r.sub?[parent,idFor(r.t,r.c,r.sub)]:[parent]
   for(const key of keys){
     const prior=byCategory.get(key)
     if(!prior||prior.when<when)byCategory.set(key,{when,account:r.a})
   }
 }
 accountHistory={rows,books,byCategory}
 return byCategory
}
function applyAccountDefault(d){
 if(d.id||d.t===2)return
 const recent=lastAccounts()
 d.a=manualAccounts[d.t]??recent.get(idFor(d.t,d.c,d.sub))?.account??recent.get(idFor(d.t,d.c))?.account??0
}
function markAccountUse(r,previous){
 if(r.t===2){delete r.accountUse;return}
 if(!previous||previous.t!==r.t||previous.a!==r.a||previous.c!==r.c||(previous.sub||'')!==(r.sub||'')){
   r.accountUse=Date.now()
 }
}
let bankMarks
function prepareBankMarks(){
 if(bankMarks)return
 bankMarks=bankNames.map(name=>{
   const image=new Image()
   image.fetchPriority='low';image.src=brandAssets.get(name)
   image.decode().catch(()=>{})
   return image
 })
}
function badgeFor(a){
 const t=accountTypes[a.type]
 return logoFor(issuerLogo(a))||`<span class="walletBadge" style="--paint:${cardPaint[a.paint]}">${icon(t[1])}</span>`
}
function accountRole(field){
 if(draft.repayment)return field==='b'?'还款至':'付款账户'
 return field==='b'?'转入账户':draft.t===2?'转出账户':draft.t===1?'收款账户':'支付账户'
}
function accountChip(field,index){
 const label=accountRole(field)
 if(!books[index])return btn('pickAccount/'+field,'选择账户'+icon('ChevronDown'),'select accountSelect link',label+'，选择账户')
 return btn('pickAccount/'+field,badgeFor(books[index])+`<span>${esc(accounts[index])}</span>`+icon('ChevronDown'),'select accountSelect',label+'，'+esc(accounts[index]))
}
function accountList(field){
 prepareBankMarks()
 const active=draft[field]
 panelPicker(accountRole(field),box=>{
    let ids=walletOrder()
    if(draft.repayment){
      const other=draft[field==='a'?'b':'a']
      const rank=i=>isCredit(books[i].type)===(field==='b')?0:1
      ids=ids.filter(i=>i!==other).sort((a,b)=>rank(a)-rank(b))
    }
    box.innerHTML=`${btn('new',icon('Plus')+'新建账户','addAccount')}<div class="sheetOptions">${ids.map(i=>btn('use/'+i,badgeFor(books[i])+`<span class="optionBody"><b>${esc(accounts[i])}</b><small>${accountTypes[books[i].type][0]}${draft.t===2&&draft[field==='a'?'b':'a']===i?' · 已选为另一端':''}</small></span><span class="balanceChoice">${pendingBalance(i)?'未填写':yuan(accountBalanceCents(i))}</span>`+(active===i?icon('Check'):''),'acctOption'+(active===i?' checked':''))).join('')}</div>`
    requestAnimationFrame(()=>{const el=box.querySelector('.checked');if(el&&el.offsetTop>box.clientHeight-50)box.scrollTop=el.offsetTop-60})
    return op=>{
       if(op==='new')editAccount(-1,field)
       if(op.startsWith('use/'))useAccount(field,+op.slice(4))
    }
 })
}
function useAccount(field,i){
 if(draft.t===2&&draft[field==='a'?'b':'a']===i){
    const other=field==='a'?'b':'a'
    draft[other]=draft[field]
 }
 draft[field]=i
 if(draft.t!==2&&field==='a')manualAccounts[draft.t]=i
 if(draft.t===2&&!draft.repayment&&field==='b')transferChosen=true
 dismissPicker();drawEditor(true)
}
function editAccount(index=-1,fromField=''){
 const existing=index>=0
 const original=books[index]
 const flow=existing?accountFlow(index):0
 const pending=existing&&pendingBalance(index)
 const funds={text:existing&&!pending?(accountBalanceCents(index)/100).toFixed(2):'',pending,touched:false}
 const initial=fromField==='b'&&draft.repayment?2:1
 const a=existing?{...original}:{name:'',type:initial,paint:initial,issuer:''}
 let typed=existing,busy=false,moreTypes=false
 if(a.auto===undefined)a.auto=true
 const title=existing?'编辑账户':'新建账户'
 function nameHint(){return a.issuer?([1,2,5].includes(a.type)?a.issuer+accountTypes[a.type][0]:a.issuer):accountTypes[a.type][0]}
 function save(){
    if(busy)return
    const name=a.name.trim()
    const input=$('#accountName')
    if(!name){input.focus({preventScroll:true});return toast('请输入账户名称')}
    if(books.some((b,i)=>i!==index&&b.name===name))return toast('已有同名账户，请换个名字')
    const next=books.slice(),i=existing?index:books.length
    const balance=parseBalance(funds.text)
    if(balance==null){$('#accountBalance').focus({preventScroll:true});return toast('请检查金额')}
    next[i]={...a,name,openingCents:balance-flow,needsBalance:pending&&!funds.touched}
    try{
      // Capture the sample rows on which this calibration was based.
      if(localStorage.getItem(key)===null)localStorage.setItem(key,JSON.stringify({rows,mode,hidden}))
      localStorage.setItem(accountKey,JSON.stringify(next))
    }catch{return toast('账户未保存，请检查浏览器存储')}
    busy=true
    const start=$('.miniPass').getBoundingClientRect()
    const canUpdate=existing&&walletCache?.books===books&&walletCache.rows===rows&&walletCache.hidden===hidden
    const previous=Array.from(document.querySelectorAll('.pocket .pass'),el=>el.getBoundingClientRect().top)
    books=next;accounts[i]=name
    if(canUpdate)walletCache.updateAccount(i)
    if(fromField){walletView(tab===3);useAccount(fromField,i)}
    else{
      dismissPicker()
      if(tab===3){
        if(!canUpdate)render()
        const panel=$('#walletPage')
        if(existing&&!canUpdate)walletCache.openAt(index)
        if(!existing){
          panel.scrollTop=panel.scrollHeight
          if(!reduce.matches)panel.querySelectorAll('.pass').forEach((card,n)=>{
            if(n<previous.length){
               const shift=(previous[n]-card.getBoundingClientRect().top)/scale
               if(Math.abs(shift)>1)anim(card,[{translate:'0 '+shift+'px'},{translate:'0 0'}],390)
            }
          })
        }
      }else walletView(false)
      if(view==='editor')drawEditor(true)
    }
    if(existing&&overlay.hidden===false)toast('修改已保存')
    if(!existing)revealAccount(i,fromField,start)
 }
 panelPicker(title,box=>{
    const bank=[1,2,5].includes(a.type)
    const options=bank?bankNames:accountTypes[a.type][3]||[]
    const shown=moreTypes||a.type>=5?accountTypes:accountTypes.slice(0,5)
    const toggle=a.type<5?btn('moreTypes',moreTypes?'收起':'更多类型'+icon('ChevronDown'),'link'):''
    box.classList.add('composeAccount')
    box.innerHTML=`<div class="passSettings"><div class="passIdentity"><span class="miniPass" aria-label="卡面预览" role="img"></span><div class="passInput"><input id="accountName" maxlength="22" placeholder="账户名称" aria-label="账户名称" autocomplete="off" value="${esc(a.name)}"><button class="usageToggle mini autoSwitch" type="button" role="switch" aria-label="自动配色" aria-checked="${a.auto}" data-act="adaptive"><span>自动配色</span><span class="toggleSlider"></span></button></div></div>
    ${a.auto?'':'<div class="paintList">'+cardPaint.map((color,i)=>btn('paint/'+i,`<span style="background:${color}">${i===a.paint?icon('Check'):''}</span>`,'',['翡翠绿','海蓝','黑金','珊瑚橙','紫罗兰','湖青'][i])).join('')+'</div>'}</div>
     ${balanceForm(a,funds)}
     <h3>账户类型</h3><div class="kindGrid">${shown.map(([name,mark],i)=>btn('type/'+i,icon(mark)+name,a.type===i?'active':'')).join('')}${toggle}</div>
     ${options.length?`<h3>${bank?'所属银行':'平台'}<small>选填</small></h3><div class="issuerGrid">${options.map((s,i)=>btn('issuer/'+i,(logoFor(s)||icon(accountTypes[a.type][1]))+s,s===a.issuer?'active':'')).join('')}</div>`:''}
    `
    box.classList.remove('enteringFunds')
    const fundKey=bindFunds(box,funds)
    const mini=box.querySelector(".miniPass");previewPass(mini,a)
    const input=box.querySelector('#accountName')
    input.oninput=()=>{
      const prev=brandAssets.get(issuerLogo(a))
      a.name=input.value;typed=!!a.name.trim()
      if(prev!==brandAssets.get(issuerLogo(a)))previewPass(mini,a)
    }
    input.onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing)save()}
    return op=>{
       if(op==='ok')return save()
       const [what,n]=op.split('/'),i=+n
       if(what==='fund')return fundKey(n)
       if(what==='type'){
          if(i!==a.type){a.issuer='';a.type=i;if(a.auto)a.paint=accountTypes[i][2]}
       }else if(what==='moreTypes')moreTypes=!moreTypes
       else if(what==='issuer')a.issuer=a.issuer===options[i]?'':options[i]
       else if(what==='adaptive'){a.auto=!a.auto;if(a.auto)a.paint=accountTypes[a.type][2]}
       else if(what==='paint'){a.auto=false;a.paint=i}
       else return
       if(!typed&&(what==='type'||what==='issuer'))a.name=nameHint()
       const top=box.scrollTop,previousColors=box.querySelector('.paintList')
       const next=box.renderAgain()
       next.scrollTop=top
       if(what==='moreTypes')revealPane(next.querySelector('.kindGrid'),8)
       if(what==='type')revealPane(next.querySelector('.issuerGrid'),12)
       if(what==='adaptive'&&!previousColors)revealPane(next.querySelector('.paintList'))
       if(what==='type'||what==='issuer'){
         const selected=next.querySelector('[data-act="'+op+'"]')
         if(selected)anim(selected,[{transform:'scale(.96)'},{transform:'none'}],225)
       }
       if(what!=='adaptive'&&what!=='moreTypes')anim(next.querySelector('.miniPass'),[{transform:'perspective(500px) rotateY(-12deg) scale(.975)'},{transform:'none'}],290)
    }
 },'保存',fromField?()=>accountList(fromField):null)
}
