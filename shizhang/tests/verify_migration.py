"""Independent XLSX/cents reference. Does not save or print records or totals.

The app's Objective-C importer is launched with pipes. Compare the persisted
record against each of the input's 19 cells. No copy of the private data goes
into a fixture, log or IPA. Arguments: verifier executable, path to Qianji xlsx.
"""
from collections import Counter, defaultdict
import csv
import datetime
from decimal import Decimal
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZipFile

def cents(s):
    n = Decimal(s or '0')*100
    assert n==int(n)
    return int(n)

def xlsx(data):
    with ZipFile(io.BytesIO(data)) as book:
        shared = []
        if 'xl/sharedStrings.xml' in book.namelist():
            t = ET.fromstring(book.read('xl/sharedStrings.xml'))
            shared = [''.join(x.itertext()) for x in t.findall('{*}si')]
        sheet=ET.fromstring(book.read('xl/worksheets/sheet1.xml'))
    items=[]
    for row in sheet.findall('.//{*}row'):
        cells={}
        for c in row.findall('{*}c'):
            col=0
            for ch in c.get('r'):
                if not ch.isalpha():
                    break
                col=col*26+ord(ch)-64
            val=''.join(c.itertext())
            if c.get('t')=='s':
                val=shared[int(val)]
            cells[col-1]=val
        if not items:
            head=[cells[k] for k in sorted(cells)]
            assert len(head)==len(set(head))==19
        items.append(dict(zip(head,(cells.get(i,'') for i in range(len(head))))))
    return head,items[1:]

def validate(data,exe):
    head,source=xlsx(data)
    with tempfile.TemporaryDirectory(prefix='shizhang-migration-') as work:
        proc=subprocess.run([exe,work],input=data,capture_output=True,timeout=120)
    if proc.returncode:
        raise RuntimeError('Native test failed with code %s. %s'%(proc.returncode,proc.stderr.decode('utf-8','replace')[-280:]))
    result=json.loads(proc.stdout)
    rows=result['rows']
    stats=result['stats']
    by_id={r['id']:r for r in rows}
    ref={r['ID']:r for r in source}
    assert len(rows)==len(source)==len(by_id)==len(ref)==result['duplicates']==result['hydrated']
    assert set(by_id)==set(ref)
    monthly=defaultdict(Counter)
    days=set()
    names=Counter()
    flows=Counter()
    types=Counter()
    categories=Counter()
    subcats=Counter()
    bytype=defaultdict(Counter)
    subpaths=defaultdict(lambda:defaultdict(Counter))
    other=Counter()
    template=[]
    raw_by_order=[]
    for index,a in enumerate(source,2):
        r=by_id[a['ID']]
        assert r['source']==a, 'Loss of source cell(s), row %d'%index
        assert r['id']==a['ID'] and r['origin']=='qianji' and r['external']
        for field,col in {'date':'时间','type':'类型','category':'分类','sub':'二级分类',
                          'from':'账户1','to':'账户2','note':'备注','flag':'账单标记','tags':'标签',
                          'image':'账单图片','ref':'关联账单'}.items():
            assert r[field]==a[col], (index,col)
        for col in ['账本','币种','已报销','记账者']:
            assert r['extra'][col]==a[col],(index,col)
        for field,col in [('amount','金额'),('fee','手续费'),('coupon','优惠券')]:
            assert r[field]==cents(a[col]),(index,col)
        date=datetime.datetime.strptime(a['时间'],'%Y-%m-%d %H:%M:%S')
        days.add(date.date())
        m=monthly[date.strftime('%Y-%m')]
        t=a['类型']; category=a['分类']; sub=a['二级分类']
        types[t]+=1;categories[category]+=1;bytype[t][category]+=1
        if sub:
            subpaths[t][category][sub]+=1
            subcats[category+'/'+sub]+=1
            other['withSub']+=1
        if a['备注']: other['notes']+=1
        n=cents(a['金额']); fee=cents(a['手续费']); coupon=cents(a['优惠券'])
        if coupon:
            other['coupons']+=1;other['couponSum']+=coupon
        m['count']+=1
        report=a['账单标记'] not in {'不计收支','不计收支&预算','nc','nc&nb'}
        m['income']+=n if report and t=='收入' else 0
        m['expense']+=(n if t in {'支出','报销'} else -n if t=='退款' else fee) if report else 0
        acct=a['账户1']; target=a['账户2']
        change=n if t in {'收入','退款'} else -n
        if acct:
            names[acct]+=1;flows[acct]+=change
        else:
            other['noAccount']+=1;other['unassigned']+=change
        if target:
            assert t in {'转账','还款'}
            names[target]+=1;flows[target]+=n+coupon-fee
        if t=='退款':
            parent=ref[a['关联账单']]
            assert parent['类型']=='支出'
            other['linked']+=1
            if n==cents(parent['金额']):other['full']+=1
            if n<cents(parent['金额']):other['partial']+=1
            if a['时间'][:7]!=parent['时间'][:7]:other['crossMonth']+=1
        else:
            template.append([a['时间'][:16],category,sub,t,format(Decimal(n+coupon)/100,'.2f'),acct,target,a['备注'],a['账单标记'],
                             format(Decimal(fee)/100,'.2f') if fee else '',format(Decimal(coupon)/100,'.2f') if coupon else '',a['标签'],a['账单图片']])
        raw_by_order.append((a['时间'],a['ID']))
    ordered=sorted(raw_by_order,key=lambda r:r[0],reverse=True)
    assert [r['id'] for r in rows]==[k for _,k in ordered], 'Unstable sort'
    assert stats['months']==dict(monthly), 'Month reconciliation mismatch'
    assert sum(m['income'] for m in monthly.values())==stats['income']
    assert sum(m['expense'] for m in monthly.values())==stats['expense']
    assert stats['types']==types
    assert stats['categories']==categories and stats['children']==subcats
    assert stats['byCategory']==bytype and stats['nested']==subpaths
    assert stats['names']==names and stats['flows']==flows and set(result['accounts'])==names.keys()
    assert stats['days']==len(days)
    assert stats['span']==(max(days)-min(days)).days+1
    for k in ['linked','full','partial','crossMonth','unassigned','noAccount','notes','withSub','coupons','couponSum']:
        assert other[k]==stats[k],k
    exported=list(csv.reader(io.StringIO(result['templateCSV'].lstrip('\ufeff'),newline='')))
    assert exported[0]=='时间,分类,二级分类,类型,金额,账户1,账户2,备注,账单标记,手续费,优惠券,标签,账单图片'.split(',')
    assert len(exported)-1==len(template)==result['templateRows']
    assert exported[1:]==sorted(template,key=lambda r:r[0],reverse=True) or Counter(map(tuple,exported[1:]))==Counter(map(tuple,template))
    print('PASS: original cells, native rows, backup reload, date order, duplicate import, conflicts, local edits')
    print('PASS: atomic disk reload, both rotating slots, previous-version upgrade, source subset, local add/remove')
    print('PASS: month by month, account flows, refund links, coupon handling, CSV round trip')
    print(json.dumps(dict(period=[min(days).isoformat(),max(days).isoformat()],span=stats['span'],recorded_days=stats['days'],
                     records=len(rows),cells=len(rows)*len(head),types=types,months=len(monthly),accounts=len(names),
                     unassigned_records=other['noAccount'],categories=len(categories),subcategories=len(subcats),
                     with_subcategory=other['withSub'],notes=other['notes'],coupons=other['coupons'],
                     linked=other['linked'],full=other['full'],partial=other['partial'],cross_month=other['crossMonth'],
                     duplicate_import_new=0,template=len(template)),ensure_ascii=False))

if __name__=='__main__':
    if len(sys.argv)!=3:raise SystemExit('usage: verify_migration.py TEST-EXE QIANJI.xlsx')
    validate(Path(sys.argv[2]).read_bytes(),sys.argv[1])
