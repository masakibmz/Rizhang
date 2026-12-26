// Amounts are integer cents. The adjustment is separate from the transaction log.
function movement(r,i){
 if(!r)return 0
 if(r.t===2)return (r.b===i?r.n:0)-(r.a===i?r.n:0)
 return r.a===i?(r.t===1?r.n:-r.n):0
}
function accountFlow(i,items=rows){return items.reduce((sum,r)=>sum+movement(r,i),0)}
function accountBalanceCents(i){return books[i].openingCents+accountFlow(i)}
function pendingBalance(i){return books[i].needsBalance&&accountBalanceCents(i)===0}
const sampleBalances=[168250,236800,3186000,50000]
function initializeFunds(fresh){
 const sample=sampleBalances
 let changed=false
 const next=books.map((a,i)=>{
   const flow=accountFlow(i)
   if(Number.isSafeInteger(a.openingCents)&&a.openingCents+flow>=0)return a
   changed=true
   const seeded=fresh&&i<4
   // No balance information in the previous version. Don't turn old net
   // movement into spendable money or assume an unreported overdraft.
   return {...a,openingCents:(seeded?sample[i]:0)-flow,needsBalance:!seeded}
 })
 if(changed){
   books=next
   try{localStorage.setItem(accountKey,JSON.stringify(books))}catch{}
 }
}
function resetSampleFunds(){
 const current=books.map((_,i)=>accountBalanceCents(i))
 const fresh=demo()
 const next=books.map((a,i)=>({...a,openingCents:(sampleBalances[i]??current[i])-accountFlow(i,fresh),needsBalance:i<4?false:a.needsBalance}))
 try{localStorage.setItem(accountKey,JSON.stringify(next))}catch{return false}
 books=next;rows=fresh;return true
}
function parseBalance(text){
 const normalized=text.normalize('NFKC').trim().replace(/^[¥￥]\s*/,'')
 if(!normalized)return 0
 if(!/^(?:(?:\d{1,3}(?:,\d{3})+|\d+)(?:\.\d{0,2})?|\.\d{1,2})$/.test(normalized))return null
 const [major,minor='']=normalized.replaceAll(',','').split('.')
 const cents=Number(major)*100+Number(minor.padEnd(2,'0'))
 return Number.isSafeInteger(cents)&&cents<=99999999999?cents:null
}
const isCredit=t=>t===2||t===4
function balancePrompt(t){return isCredit(t)?'可用额度':'当前余额'}
function balanceForm(a,form){
 const hint=isCredit(a.type)?'额度不计入余额合计':!form.pending?'修改余额不计入收支':''
 return `<section class="funds"><label class="fundLine" for="accountBalance"><span>${balancePrompt(a.type)}</span><span class="amountField"><i aria-hidden="true">¥</i><input id="accountBalance" class="${hidden?'maskedBalance':''}" aria-label="${balancePrompt(a.type)}" type="text" inputmode="none" autocomplete="off" placeholder="${form.pending?'未填写':'0.00'}" maxlength="18" value="${esc(form.text)}" /></span>${icon('Pencil')}</label><div id="balanceHint" class="balanceHint">${hint}</div></section>
 <div class="pad fundPad" hidden>${['1','2','3','back','4','5','6','clear','7','8','9','done','.','0','00'].map(k=>btn('fund/'+k,k==='back'?icon('Delete'):k==='clear'?'清空':k==='done'?'完成':k,k==='done'?'primary save':k==='clear'?'clear':'',k==='back'?'删除一位':'')).join('')}</div>`
}
function bindFunds(box,form){
 const input=box.querySelector('#accountBalance'),pad=box.querySelector('.fundPad')
 const hint=box.querySelector('#balanceHint'),tip=hint.textContent
 const size=()=>{
    input.style.setProperty('--digits',Math.max(4.15,(input.value||input.placeholder).length+.35)+'ch')
    input.parentElement.classList.toggle('unfilled',form.pending&&!input.value)
    input.classList.toggle('longAmount',input.value.length>10)
 }
 size()
 function change(){
   size()
   form.text=input.value;form.touched=true
   const invalid=parseBalance(form.text)==null
   hint.classList.toggle('invalid',invalid)
   input.setAttribute('aria-invalid',String(invalid))
   hint.textContent=invalid?'请输入有效金额，最多两位小数':tip
 }
 function open(){
   if(!pad.hidden&&!folds.has(pad))return
   box.scrollTop=0;box.classList.add('enteringFunds');foldPanel(pad,true)
   input.select()
 }
 function finish(){
   const n=parseBalance(form.text)
   if(n==null){input.focus({preventScroll:true});return}
   if(form.touched)input.value=form.text=(n/100).toFixed(2)
   size();foldPanel(pad,false);box.classList.remove('enteringFunds');input.blur()
 }
 input.oninput=change
 input.onfocus=open
 input.onkeydown=e=>{
   if(e.key==='Enter'&&!e.isComposing){e.preventDefault();finish()}
 }
 let selectOnClick=false
 input.onpointerdown=()=>{selectOnClick=pad.hidden}
 input.onclick=()=>{open();if(selectOnClick)input.select();selectOnClick=false}
 box.querySelector('#accountName').addEventListener('focus',finish)
 pad.onpointerdown=e=>e.preventDefault()
 return key=>{
   if(key==='done')return finish()
   const allSelected=input.selectionStart===0&&input.selectionEnd===input.value.length
   let text=allSelected?'':input.value.replaceAll(',','')
   if(key==='clear')text=''
   else if(key==='back')text=text.slice(0,-1)
   else if(key==='.')text=text.includes('.')?text:(text||'0')+'.'
   else text=(text+key).replace(/^0+(?=\d)/,'')
   if(parseBalance(text)!=null||key==='back'){
     input.value=text;input.setSelectionRange(text.length,text.length);change()
   }
 }
}
let lowFunds=null
function checkFunds(before,after){
 const touched=new Set()
 for(const r of [after,before])if(r){touched.add(r.a);if(r.t===2)touched.add(r.b)}
 for(const i of touched){
    const cost=movement(before,i)-movement(after,i)
    if(cost<=0)continue
    const saved=accountBalanceCents(i)
    if(cost>saved){
       explainShortfall(i,saved,cost,!!before,after)
       return false
    }
 }
 return true
}
function explainShortfall(i,saved,cost,editing,after){
 if(lowFunds)return
 const modal=document.createElement('div'),prior=document.activeElement
 const canSwap=after&&after.a===i&&after.t!==1
 const unset=pendingBalance(i)
 const name=esc(accounts[i])
 modal.className='fundShade'
 const what=isCredit(books[i].type)?'额度':'余额'
 const headline=unset?what+'未填写':(isCredit(books[i].type)?'可用额度不足':'余额不足')
 const message=(editing?(after?'需补扣 ':'删除后需扣 '):'本次 ')+yuan(cost)+(unset?'':'，可用 '+yuan(saved))
 modal.innerHTML=`<section role="alertdialog" aria-modal="true" aria-labelledby="fundTitle" aria-describedby="fundMessage" class="fundAlert">
 <div class="fundBank">${badgeFor(books[i])}<span>${name}</span></div>
 <h2 id="fundTitle">${headline}</h2><p id="fundMessage">${message}</p>
 ${canSwap?btn('swapAccount','更换账户','primary wide'):''}
 <div class="fundActions">
 ${btn('stay','取消','fundStay')}
 ${btn('adjust',(unset?'填写':'修改')+what,'link')}</div></section>`
 screenEl.append(modal)
 overlay.inert=true
 const panel=modal.querySelector('.fundAlert')
 const leave=()=>{
   lowFunds=null;overlay.inert=false;modal.style.pointerEvents='none'
   leaveSurface(modal,panel,()=>modal.remove(),true)
   if(prior?.isConnected&&prior.tagName==='BUTTON')prior.focus({preventScroll:true})
 }
 lowFunds=leave
 modal.onclick=e=>{
    e.stopPropagation()
    const what=e.target.closest('button')?.dataset.act
    if(!what&&e.target!==modal)return
    leave()
    if(what==='swapAccount')accountList('a')
    if(what==='adjust')editAccount(i)
 }
 modal.onkeydown=e=>{
   if(e.key==='Tab'){
     const buttons=Array.from(modal.querySelectorAll('button'))
     const j=buttons.indexOf(document.activeElement)
     buttons[(j+buttons.length+(e.shiftKey?-1:1))%buttons.length].focus()
     e.preventDefault()
   }
 }
 panel.querySelector('.fundStay').focus({preventScroll:true})
 anim(modal,[{opacity:0},{opacity:1}],170)
 anim(panel,[{transform:'scale(.93) translateY(8px)'},{transform:'none'}],285)
}
