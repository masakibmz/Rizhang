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
static __weak NSArray *savingsRows;
static NSDictionary *cachedSavings;
static NSDictionary *buildSavingsIndex(NSArray *rows){
    NSMutableDictionary *at=[NSMutableDictionary new],*inside=[NSMutableDictionary new],*pairs=[NSMutableDictionary new];
    for(NSDictionary *r in rows){
        NSInteger amount=reserveChange(r);if(!amount)continue;
        NSString *a=reserveOrigin(r),*b=reserveDestination(r);
        if(!a.length||!b.length||EQ(a,b))continue;
        addCount(at,a,amount);addCount(inside,b,amount);
        addCount(bucket(pairs,b),a,amount);
    }
    return @{@"at":at,@"in":inside,@"pairs":pairs};
}
static NSDictionary *savingsIndex(void){
    if(!cachedSavings||savingsRows!=ROWS||!ROWS){
        savingsRows=ROWS;cachedSavings=buildSavingsIndex(ROWS);
    }
    return cachedSavings;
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
static NSString *savingsInputText(NSString *digits,BOOL reveal){
    if(Hidden&&!reveal)return moneyWithPrivacy(0,YES);
    return digits.length?F(@"¥%@",digits):@"¥0.00";
}
static NSString *savingsFillTitle(NSInteger cap,BOOL reveal){
    return Hidden&&!reveal?@"全部":F(@"全部（%@）",moneyWithPrivacy(cap,NO));
}
// Editing an existing draft replaces that source's amount. Only a real
// withdrawal shares one ceiling with other rows in the same draft.
static NSInteger savingsPartLimit(NSString *key,NSString *goal,NSString *target,BOOL take,BOOL physical,NSDictionary *parts){
    if(!key.length||accountRemoved(key)||!everydayAccount(key))return 0;
    NSInteger cap;
    if(!take)cap=knownAccount(key)?payableFunds(key):0;
    else if(goal.length)cap=goalPair(goal,key);
    else if(!physical)cap=savedPair(key,target);
    else cap=payableFunds(target)-(savingsTotal(parts)-N(parts[key]));
    return cap>0?cap:0;
}
// Only earmarks have an independent maximum per row. Real transfers share
// the same deposit balance and must be allocated to a chosen account.
static NSMutableDictionary *allSavingsParts(NSArray *sources,NSString *goal,NSString *target){
    NSMutableDictionary *parts=[NSMutableDictionary new];
    for(NSString *key in sources){
        NSInteger cap=savingsPartLimit(key,goal,target,YES,NO,parts);
        if(cap>0&&cap<=999999999999L)parts[key]=@(cap);
    }
    return parts;
}
static NSString *savingsPartError(NSString *key,NSInteger amount,NSString *goal,NSString *target,BOOL take,BOOL physical,NSDictionary *parts){
    if(amount<0||amount>999999999999L)return @"请输入有效金额，最多保留两位小数。";
    if(!amount)return nil; // Clearing a field removes it from the draft.
    if(accountRemoved(key))return @"请先在设置中恢复该账户。";
    if(!everydayAccount(key))return @"请选择日常账户。";
    if(!take&&!knownAccount(key))return F(@"请先填写「%@」的余额。",accountDisplay(key));
    NSInteger cap=savingsPartLimit(key,goal,target,take,physical,parts);
    if(amount<=cap)return nil;
    if(Hidden)return take?@"超出可取回金额。":@"超出该账户的可支配余额。";
    return F(@"%@，最多可%@ %@。",take?@"超出可取回金额":@"可支配余额不足",take?@"取回":@"存入",money(cap));
}
static BOOL setSavingsPart(NSMutableDictionary *parts,NSString *key,NSString *input,NSString *goal,NSString *target,BOOL take,BOOL physical,NSString **error){
    NSInteger amount=input.length?parseAmount(input):0;
    *error=savingsPartError(key,amount,goal,target,take,physical,parts);
    if(*error)return NO;
    if(amount)[parts setObject:@(amount) forKeyedSubscript:key];
    else [parts removeObjectForKey:key];
    return YES;
}
static NSString *depositError(NSString *target,NSDictionary *parts,BOOL withdrawal,BOOL physical){
    if(![savingsOptions(YES) containsObject:target])return @"请选择存款账户。";
    if(!parts.count)return @"请至少填写一个金额。";
    NSArray *eligible=savingsOptions(NO);
    for(NSString *source in parts){
        if(![eligible containsObject:source]||EQ(source,target))return @"账户已变化，请重新选择。";
        if(![parts[source] isKindOfClass:[NSNumber class]]||N(parts[source])<=0||N(parts[source])>999999999999L)
            return @"请核对转账金额。";
        NSString *failure=savingsPartError(source,N(parts[source]),nil,target,withdrawal,physical,parts);
        if(failure)return F(@"「%@」%@",accountDisplay(source),failure);
    }
    return nil;
}
static NSDictionary *savingsTransfer(NSString *target,NSString *key,NSInteger amount,BOOL withdrawal,BOOL physical,NSString *date){
    NSMutableDictionary *r=newRow();
    r[@"type"]=@"转账";r[@"category"]=categoriesFor(@"转账").firstObject?:@"";r[@"amount"]=@(amount);
    r[@"date"]=date;r[@"from"]=withdrawal?target:key;r[@"to"]=withdrawal?key:target;
    if(!physical)r[@"savingsFlow"]=@(withdrawal?-1:1);
    return [r copy];
}
static BOOL depositSavings(NSString *target,NSDictionary *parts,BOOL withdrawal,BOOL physical,NSString *date,NSString **error){
    *error=depositError(target,parts,withdrawal,physical);
    if(*error)return NO;
    if(date.length!=19||!toDate(date)){*error=@"请核对转账日期。";return NO;}
    NSMutableArray *rows=[NSMutableArray new];
    NSMutableDictionary *bases=[Book[@"balances"] mutableCopy];
    for(NSString *key in savingsOptions(NO)){
        if(!parts[key])continue;
        NSDictionary *r=savingsTransfer(target,key,N(parts[key]),withdrawal,physical,date);
        NSString *recipient=r[@"to"];
        if(!bases[recipient])bases[recipient]=@(-netFor(recipient));
        [rows addObject:r];
    }
    if(rows.count!=parts.count){*error=@"转账账户已变化，请重新核对。";return NO;}
    [rows addObjectsFromArray:ROWS];
    if(commit(@{@"rows":sortedRows(rows),@"balances":bases}))return YES;
    *error=ReadError?:@"未能保存这组转账，请检查可用存储空间。";return NO;
}
