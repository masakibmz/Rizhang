#pragma once
// A catalog is computed from the ledger, never compiled from a person's records.
// Do not merge similarly spelled accounts. A missing account stays missing.
static void addCount(NSMutableDictionary *map, NSString *key, NSInteger delta) {
    if(key.length)map[key]=@(N(map[key])+delta);
}
static NSMutableDictionary *bucket(NSMutableDictionary *map,NSString *key){
    NSMutableDictionary *v=map[key];
    if(!v){ v=[NSMutableDictionary new];map[key]=v; }
    return v;
}
static NSArray *rankedNames(NSDictionary *freq){
    return [freq.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        NSInteger x=N(freq[a]),y=N(freq[b]);return x==y?[a compare:b]:x>y?-1:1;
    }];
}
static NSInteger civilDay(NSString *date){
    NSInteger y=N(prefix(date,4)),m=N(piece(date,5,2)),d=N(piece(date,8,2));
    if(m<1||m>12||y<1)return 0;
    int offset[]={0,31,59,90,120,151,181,212,243,273,304,334};
    BOOL leap=(y%4==0&&y%100!=0)||y%400==0;
    y--;return y*365+y/4-y/100+y/400+offset[m-1]+d+(m>2&&leap);
}
// Keep references to the original rows in their existing order. Only the
// live catalogue needs this index, never an import preview or a backup.
static void indexAccount(NSMutableDictionary *groups,NSString *key,NSDictionary *row){
    if(!key.length)return;
    NSMutableArray *list=groups[key];
    if(!list){list=[NSMutableArray new];groups[key]=list;}
    [list addObject:row];
}
static NSDictionary *profileRows(NSArray *rows){
    NSMutableDictionary *names=[NSMutableDictionary new],*months=[NSMutableDictionary new],*days=[NSMutableDictionary new];
    NSMutableDictionary *byType=[NSMutableDictionary new],*byCategory=[NSMutableDictionary new],*nested=[NSMutableDictionary new];
    NSMutableDictionary *cats=[NSMutableDictionary new],*children=[NSMutableDictionary new],*books=[NSMutableDictionary new];
    NSMutableDictionary *income=[NSMutableDictionary new],*expenses=[NSMutableDictionary new],*flows=[NSMutableDictionary new];
    NSMutableDictionary *index=[NSMutableDictionary new],*refunds=[NSMutableDictionary new],*currencies=[NSMutableDictionary new];
    NSString *first=nil,*last=nil;
    NSInteger imports=0,coupons=0,couponSum=0,noAccount=0,withSub=0,notes=0,unassigned=0;
    for(NSDictionary *r in rows){
        NSString *date=r[@"date"],*day=prefix(date,10),*ym=prefix(date,7),*kind=r[@"type"];
        NSString *c=r[@"category"],*sub=r[@"sub"],*from=r[@"from"],*to=r[@"to"];
        if(!first||[date compare:first]<0)first=date;
        if(!last||[date compare:last]>0)last=date;
        index[r[@"id"]]=r;
        if(EQ(r[@"origin"],@"qianji"))imports++;
        addCount(days,day,1);addCount(byType,kind,1);
        addCount(books,text(r[@"extra"][@"账本"]),1);
        addCount(currencies,text(r[@"extra"][@"币种"]),1);
        addCount(cats,c,1);
        if(c.length){
            addCount(bucket(byCategory,kind),c,1);
            if(sub.length){
                addCount(bucket(bucket(nested,kind),c),sub,1);
                addCount(children,F(@"%@/%@",c,sub),1);
            }
        }
        addCount(names,from,1);
        if(to.length&&!EQ(to,from))addCount(names,to,1);
        addCount(flows,from,balanceChange(r,from));
        if(to.length&&!EQ(to,from))addCount(flows,to,balanceChange(r,to));
        if(!from.length){noAccount++;unassigned+=balanceChange(r,@"");}
        if(sub.length)withSub++;
        if(text(r[@"note"]).length)notes++;
        if(N(r[@"coupon"])){coupons++;couponSum+=N(r[@"coupon"]);}
        if(EQ(kind,@"退款")&&text(r[@"ref"]).length){
            NSMutableArray *links=refunds[r[@"ref"]];
            if(!links){links=[NSMutableArray new];refunds[r[@"ref"]]=links;}
            [links addObject:r];
        }
        NSMutableDictionary *month=bucket(months,ym);
        addCount(month,@"count",1);addCount(month,@"expense",spending(r,NO));
        addCount(month,@"income",EQ(kind,@"收入")&&![r[@"flag"] containsString:@"收支"]?CENTS(r):0);
        if(EQ(kind,@"支出"))addCount(expenses,c,CENTS(r));
        if(EQ(kind,@"收入"))addCount(income,c,CENTS(r));
    }
    NSInteger linked=0,full=0,partial=0,crossMonth=0;
    for(NSString *key in refunds){
        NSDictionary *parent=index[key];if(!parent||!EQ(parent[@"type"],@"支出"))continue;
        for(NSDictionary *r in refunds[key]){
            linked++;
            if(CENTS(r)==CENTS(parent))full++;else if(CENTS(r)<CENTS(parent))partial++;
            if(!EQ(prefix(r[@"date"],7),prefix(parent[@"date"],7)))crossMonth++;
        }
    }
    return @{@"imported":@(imports),@"count":@(rows.count),@"first":first?:@"",@"last":last?:@"",
        @"span":@(first?civilDay(last)-civilDay(first)+1:0),@"days":@(days.count),@"months":months,
        @"types":byType,@"names":names,@"flows":flows,@"unassigned":@(unassigned),
        @"books":books,@"currencies":currencies,@"noAccount":@(noAccount),
        @"categories":cats,@"children":children,@"byCategory":byCategory,@"nested":nested,
        @"incomeCategories":income,@"expenseCategories":expenses,@"withSub":@(withSub),@"notes":@(notes),
        @"refunded":refunds,@"byId":index,@"linked":@(linked),@"full":@(full),@"partial":@(partial),
        @"crossMonth":@(crossMonth),@"coupons":@(coupons),@"couponSum":@(couponSum)};
}
// Only publish completed snapshots on the main thread. The builders take
// their data explicitly so a cold ledger can be prepared away from scrolling.
static NSDictionary *cachedCatalog,*cachedAccounts;
static __weak NSArray *catalogRows,*accountRows;
static NSDictionary *catalog(void){
    if(!cachedCatalog||!ROWS||catalogRows!=ROWS){catalogRows=ROWS;cachedCatalog=profileRows(ROWS);}
    return cachedCatalog;
}
// The wallet needs balances and ordered histories, not category rankings,
// monthly aggregates or the complete refund graph. Construct those only
// in catalog() when a caller actually needs them.
static NSDictionary *buildAccountIndex(NSArray *rows){
    NSMutableDictionary *groups=[NSMutableDictionary new],*flows=[NSMutableDictionary new],*names=[NSMutableDictionary new];
    BOOL imported=NO;
    for(NSDictionary *r in rows){
        NSString *a=r[@"from"],*b=r[@"to"];
        if(!imported&&EQ(r[@"origin"],@"qianji"))imported=YES;
        if(a.length){
            indexAccount(groups,a,r);
            addCount(flows,a,balanceChange(r,a));
        }
        if(b.length&&!EQ(a,b)){
            indexAccount(groups,b,r);
            addCount(flows,b,balanceChange(r,b));
        }
    }
    for(NSString *key in groups)names[key]=@([(NSArray *)groups[key] count]);
    return @{@"groups":groups,@"names":names,@"flows":flows,@"imported":@(imported)};
}
static NSDictionary *accountIndex(void){
    if(!cachedAccounts||!ROWS||accountRows!=ROWS){accountRows=ROWS;cachedAccounts=buildAccountIndex(ROWS);}
    return cachedAccounts;
}
static NSArray *rowsForAccount(NSString *key){
    if(!key.length)return [NSArray array];
    return accountIndex()[@"groups"][key]?:[NSArray array];
}
static NSArray *removedAccounts(void){
    return [Book[@"removedAccounts"] isKindOfClass:[NSArray class]]?Book[@"removedAccounts"]:[NSArray array];
}
// A historical row (or one of the four built-in cards) can infer a key
// even after the wallet entry is gone. Never infer a live account from it.
static NSDictionary *purgedAccounts(void){return Book[@"purgedAccounts"]?:[NSDictionary new];}
static BOOL accountRemoved(NSString *name){
    return name.length&&([removedAccounts() containsObject:name]||purgedAccounts()[name]);
}
static NSArray *unavailableAccountKeys(void){
    if(!purgedAccounts().count)return removedAccounts();
    NSMutableArray *keys=[removedAccounts() mutableCopy];
    [keys addObjectsFromArray:purgedAccounts().allKeys];return keys;
}
static NSArray *orderedAccountKeys(void){
    NSDictionary *index=accountIndex();
    NSMutableArray *names=[rankedNames(index[@"names"]) mutableCopy];
    if(!names.count||!N(index[@"imported"])){
        for(NSString *a in @[@"微信支付",@"支付宝",@"招商银行",@"现金"])if(![names containsObject:a])[names addObject:a];
    }
    if([Book[@"wallet"] isKindOfClass:[NSDictionary class]])for(NSString *n in Book[@"wallet"])if(text(n).length&&![names containsObject:n])[names addObject:n];
    NSString *preferred=text(Book[@"account"]);
    if(!preferred.length)for(NSDictionary *r in ROWS)if(text(r[@"from"]).length&&!accountRemoved(r[@"from"])){preferred=r[@"from"];break;}
    for(NSString *key in removedAccounts())if(text(key).length&&![names containsObject:key])[names addObject:key];
    if(preferred.length&&([names containsObject:preferred]||!N(index[@"imported"]))){[names removeObject:preferred];[names insertObject:preferred atIndex:0];}
    for(NSString *key in purgedAccounts())[names removeObject:key];
    if([Book[@"cardOrder"] isKindOfClass:[NSArray class]]){
        NSMutableArray *p=[NSMutableArray new];
        for(NSString *n in Book[@"cardOrder"])if([names containsObject:n]&&![p containsObject:n])[p addObject:n];
        for(NSString *n in names)if(![p containsObject:n])[p addObject:n];
        return p;
    }
    return names;
}
static __weak NSDictionary *accountListBook;
static NSArray *allKeysCache,*visibleKeysCache;
static NSArray *accountList(BOOL includeRemoved){
    // Unlike the row index, account order and visibility can change on a
    // preferences-only write. Key the two lists to the entire book.
    if(!allKeysCache||accountListBook!=Book||!Book){
        allKeysCache=[orderedAccountKeys() copy];visibleKeysCache=allKeysCache;
        if(removedAccounts().count){
            NSMutableArray *kept=[NSMutableArray new];
            for(NSString *key in allKeysCache)if(!accountRemoved(key))[kept addObject:key];
            visibleKeysCache=[kept copy];
        }
        accountListBook=Book;
    }
    return includeRemoved?allKeysCache:visibleKeysCache;
}
static NSArray *allAccountKeys(void){return accountList(YES);}
static NSArray *accounts(void){return accountList(NO);}
static NSArray *categoriesFor(NSString *kind){
    return rankedNames(catalog()[@"byCategory"][kind]?:[NSDictionary new]);
}
static NSArray *subcategoriesFor(NSString *kind,NSString *parent){
    if(!parent.length)return [NSArray array];
    return rankedNames(catalog()[@"nested"][kind][parent]?:[NSDictionary new]);
}
static NSString *bookTitle(void){
    NSString *name=bookMetadata(BookIndex,ActiveBookID)[@"name"];
    if(name.length)return name;
    NSDictionary *names=catalog()[@"books"];
    return names.count==1?names.allKeys.firstObject:@"本机账本";
}
static NSArray *matchingRecords(NSArray *rows,NSString *key,NSString *value){
    NSMutableArray *result=[NSMutableArray new];
    for(NSDictionary *r in rows)if(EQ(r[key],value))[result addObject:r];
    return result;
}
static NSInteger refundedAmount(NSDictionary *r){
    NSInteger n=0;
    for(NSDictionary *link in catalog()[@"refunded"][r[@"id"]])n+=CENTS(link);
    return n;
}
