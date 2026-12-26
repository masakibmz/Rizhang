#pragma once
// An earmark is an ordinary transfer plus an explicit custody direction.
// The existing ledger already subtracts it once from the spendable balance.
// The index below reconstructs where the money physically remains.
static NSInteger reserveChange(NSDictionary *row){
    if(!EQ(row[@"type"],@"转账")||![row[@"savingsFlow"] isKindOfClass:[NSNumber class]])return 0;
    long dir=N(row[@"savingsFlow"]);
    return dir==1?CENTS(row):dir==-1?-CENTS(row):0;
}
static NSString *reserveOrigin(NSDictionary *r){return r[reserveChange(r)>0?@"from":@"to"];}
static NSString *reserveDestination(NSDictionary *r){return r[reserveChange(r)>0?@"to":@"from"];}
static NSDictionary *savingsIndex(void){
    static NSArray *source;
    static NSDictionary *index;
    if(source==ROWS&&index)return index;
    NSMutableDictionary *at=[NSMutableDictionary new],*inside=[NSMutableDictionary new],*pairs=[NSMutableDictionary new];
    for(NSDictionary *r in ROWS){
        NSInteger amount=reserveChange(r);if(!amount)continue;
        NSString *a=reserveOrigin(r),*b=reserveDestination(r);
        if(!a.length||!b.length||EQ(a,b))continue;
        addCount(at,a,amount);addCount(inside,b,amount);
        addCount(bucket(pairs,b),a,amount);
    }
    index=@{@"at":at,@"in":inside,@"pairs":pairs};source=ROWS;
    return index;
}
static NSInteger legacySavedAt(NSString *key){return key.length?N(savingsIndex()[@"at"][key]):0;}
static NSInteger savedAt(NSString *key){return legacySavedAt(key)+goalHeld(key);}
static NSInteger savedIn(NSString *key){return key.length?N(savingsIndex()[@"in"][key]):0;}
static NSInteger savedPair(NSString *key,NSString *goal){return key.length&&goal.length?N(savingsIndex()[@"pairs"][goal][key]):0;}
static NSInteger actualFunds(NSString *key){return currentFunds(key)+savedAt(key)-savedIn(key);}
static NSInteger payableFunds(NSString *key){return currentFunds(key)-savedIn(key);}
static NSString *paymentText(NSString *key){
    if(savedIn(key)>0)return F(@"可支付 %@",money(payableFunds(key)));
    return fundText(key);
}
static NSInteger payableChange(NSDictionary *row,NSString *key){
    if(!row)return 0;
    NSInteger n=reserveChange(row);
    return balanceChange(row,key)-(n&&EQ(key,reserveDestination(row))?n:0);
}
static BOOL everydayAccount(NSString *name){
    long kind=accountKind(name);
    return name.length&&!creditType(kind)&&!savingsType(kind);
}
static NSInteger savingsDirection(NSDictionary *row){
    if(!EQ(row[@"type"],@"转账"))return 0;
    NSString *from=row[@"from"],*to=row[@"to"];
    if(!from.length||!to.length)return 0;
    if(everydayAccount(from)&&savingsType(accountKind(to)))return 1;
    if(savingsType(accountKind(from))&&everydayAccount(to))return -1;
    return 0;
}
static NSInteger savingsFlow(NSDictionary *row,BOOL physical){
    if(physical)return 0;
    NSInteger dir=savingsDirection(row);
    if(dir==-1&&!savedPair(row[@"to"],row[@"from"])&&reserveChange(row)>=0)return 0;
    return dir;
}
static NSString *savingsConflict(NSDictionary *before,NSDictionary *after){
    NSInteger old=reserveChange(before),next=reserveChange(after);
    if(next&&(N(after[@"fee"])||N(after[@"coupon"])))return @"原账户留存不含手续费或优惠，请选择实际转账。";
    if(next&&(next>0?1:-1)!=savingsDirection(after))return @"请核对存款账户和转出账户。";
    BOOL same=old&&next&&EQ(reserveOrigin(before),reserveOrigin(after))&&EQ(reserveDestination(before),reserveDestination(after));
    if(old>0&&savedPair(reserveOrigin(before),reserveDestination(before))-old+(same?next:0)<0)
        return @"这笔存款已有取回记录，请先核对关联的取回金额。";
    if(next<0&&savedPair(reserveOrigin(after),reserveDestination(after))+next-(same?old:0)<0)
        return @"取回金额不能超过该账户在此处的留存。";
    return nil;
}
static NSArray *savingsOptions(BOOL destinations){
    NSMutableArray *result=[NSMutableArray new];
    for(NSString *key in accounts()){
        long type=accountKind(key);
        if(!creditType(type)&&savingsType(type)==destinations)[result addObject:key];
    }
    return result;
}
static NSInteger savingsTotal(NSDictionary *parts){
    NSInteger total=0;for(NSString *source in parts)total+=N(parts[source]);return total;
}
static NSString *depositError(NSString *target,NSDictionary *parts,BOOL withdrawal,BOOL physical){
    if(![savingsOptions(YES) containsObject:target])return @"请选择存款账户。";
    if(!parts.count)return @"请至少填写一个金额。";
    NSArray *eligible=savingsOptions(NO);
    for(NSString *source in parts){
        if(![eligible containsObject:source]||EQ(source,target))return @"账户已变化，请重新选择。";
        if(![parts[source] isKindOfClass:[NSNumber class]]||N(parts[source])<=0||N(parts[source])>999999999999L)
            return @"请核对转账金额。";
        if(!withdrawal){
            if(!knownAccount(source))return F(@"请先在钱包填写「%@」的余额。",accountDisplay(source));
            if(payableFunds(source)<N(parts[source]))return F(@"「%@」可支配余额不足，现有 %@。",accountDisplay(source),paymentText(source));
        }else if(!physical&&savedPair(source,target)<N(parts[source])){
            return F(@"「%@」在这笔存款中最多可取回 %@。",accountDisplay(source),money(savedPair(source,target)));
        }
    }
    if(withdrawal&&physical&&savingsTotal(parts)>payableFunds(target))return @"实际存款不足。留在原账户里的部分请用「释放留存」取回。";
    return nil;
}
static BOOL depositSavings(NSString *target,NSDictionary *parts,BOOL withdrawal,BOOL physical,NSString *date,NSString **error){
    *error=depositError(target,parts,withdrawal,physical);
    if(*error)return NO;
    if(date.length!=19||!toDate(date)){*error=@"请核对转账日期。";return NO;}
    NSMutableArray *rows=[NSMutableArray new];
    NSMutableDictionary *bases=[Book[@"balances"] mutableCopy];
    NSString *category=categoriesFor(@"转账").firstObject?:@"";
    for(NSString *key in savingsOptions(NO)){
        if(!parts[key])continue;
        NSMutableDictionary *r=newRow();
        r[@"type"]=@"转账";r[@"category"]=category;r[@"amount"]=parts[key];
        r[@"date"]=date;r[@"from"]=withdrawal?target:key;r[@"to"]=withdrawal?key:target;
        if(!physical)r[@"savingsFlow"]=@(withdrawal?-1:1);
        NSString *recipient=r[@"to"];
        if(!bases[recipient])bases[recipient]=@(-netFor(recipient));
        [rows addObject:[r copy]];
    }
    if(rows.count!=parts.count){*error=@"转账账户已变化，请重新核对。";return NO;}
    [rows addObjectsFromArray:ROWS];
    if(commit(@{@"rows":sortedRows(rows),@"balances":bases}))return YES;
    *error=ReadError?:@"未能保存这组转账，请检查可用存储空间。";return NO;
}
