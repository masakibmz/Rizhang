// Only invoked with the explicit developer review environment and a throwaway book.
export async function exercise(){
  const wait=ms=>new Promise(done=>setTimeout(done,ms))
  const find=q=>document.querySelector(q)
  const buttons=q=>Array.from(document.querySelectorAll(q))
  const tap=async el=>{if(!el)throw Error('控件未找到');el.click();await wait(95)}
  const key=k=>tap(find('.keyboard [aria-label="'+k+'"]'))
  const button=name=>buttons('button').find(b=>b.textContent===name)
  const total=()=>Math.round(Number(find('.sumTop .amount').textContent.replace(/[^0-9.]/g,''))*100)
  const price=row=>row.querySelector('.price .amount').textContent.replace(/^[^0-9]+/,'').replaceAll(',','')
  const rowFor=val=>buttons('.drawer .row').find(row=>price(row)===val)
  const contains=val=>!!rowFor(val)
  const assert=(ok,msg)=>{if(!ok)throw Error(msg)}
  try{
    await wait(220)
    const start=total()
    const before=buttons('.drawer .row').map(price).join('|')
    await tap(find('.fab'))
    await key('7');await key('.');await key('6');await key('2');await key('完成')
    await wait(220)
    assert(total()===start+762&&contains('7.62'),'新增金额')
    await tap(rowFor('7.62'))
    await tap(button('编辑'))
    await key('清空');await key('8');await key('完成');await wait(180)
    assert(total()===start+800&&contains('8.00')&&!contains('7.62'),'编辑金额')
    const day=find('.ruler .now').ariaLabel||find('.ruler .now').getAttribute('aria-label')
    await tap(find('.ruler .now').previousElementSibling)
    assert(find('.ruler .now').getAttribute('aria-label')!==day&&!contains('8.00'),'切换日期')
    await tap(find('.ruler .now').nextElementSibling)
    assert(total()===start+800&&contains('8.00'),'切回日期')
    await tap(rowFor('8.00'))
    await tap(button('删除账单'));await tap(button('确认删除'));await wait(200)
    assert(total()===start&&!contains('8.00')&&buttons('.drawer .row').map(price).join('|')===before,'删除金额')
    find('.home').scrollTo({top:385,behavior:'smooth'})
    document.title='PASS'
  }catch(e){document.title='FAIL '+e.message}
  const badge=document.createElement('div')
  badge.style.cssText='position:fixed;top:120px;left:20px;z-index:200;background:#173b39;color:white;padding:14px;border-radius:15px'
  badge.textContent=document.title
  document.body.appendChild(badge)
}
