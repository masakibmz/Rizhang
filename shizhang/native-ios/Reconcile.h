#pragma once
// Corrections are part of the opening balance, never ordinary transactions.
// A deposit account can contain earmarks still held in another account.
typedef struct {
    BOOL known,credit;
    NSInteger before,after,delta,base;
} RZBalanceCheck;
static NSArray *adjustmentsForAccount(NSString *key){
    NSMutableArray *items=[NSMutableArray new];
    NSArray *history=arrayOrEmpty(Book[@"adjustments"]);
    for(NSUInteger i=history.count;i>0;i--){
        NSDictionary *entry=history[i-1];
        if(EQ(entry[@"account"],key))[items addObject:entry];
    }
    return items;
}
static NSString *checkActualBalance(NSDictionary *snapshot,NSString *key,NSString *input,BOOL surplus,RZBalanceCheck *check){
    *check=(RZBalanceCheck){0};
    if(!snapshot||snapshot!=Book)return @"账本已更新，请重新核对。";
    if(!key.length||accountRemoved(key)||![accounts() containsObject:key])return @"账户已变化，请返回钱包。";
    NSInteger amount=parseAmount(text(input));
    if(amount<0)return @"请输入有效金额，最多保留两位小数。";
    BOOL credit=creditType(accountKind(key)),known=knownAccount(key);
    if(!credit&&surplus)return @"请重新核对账户类型。";
    NSInteger held=savedAt(key),inside=savedIn(key);
    if(held<0||inside<0||(credit&&(held||inside)))return @"留存记录需要核对，请先检查存钱明细。";
    if(!credit&&amount<held)return @"实际余额不能低于已留存金额，请先取回留存。";
    NSInteger before=known?actualFunds(key):0,after=credit&&!surplus?-amount:amount;
    NSInteger delta,base;
    // actual = base + net + legacySavedAt - savedIn. A goal reservation
    // reduces spending power but leaves physical cash in its original account.
    if(__builtin_sub_overflow(after,before,&delta)||__builtin_sub_overflow(after,netFor(key),&base)||
       __builtin_sub_overflow(base,legacySavedAt(key),&base)||__builtin_add_overflow(base,inside,&base))
        return @"余额超出可核对范围。";
    *check=(RZBalanceCheck){known,credit,before,after,delta,base};
    if(known&&!delta)return @"账实相符，无需校准。";
    return nil;
}
static NSArray *historyWithAdjustment(NSDictionary *snapshot,NSString *key,NSString *date,RZBalanceCheck check){
    NSDictionary *entry=@{@"id":[[NSUUID UUID] UUIDString],@"date":date,@"account":key,
        @"known":@(check.known),@"credit":@(check.credit),@"before":@(check.before),
        @"after":@(check.after),@"delta":@(check.delta)};
    return [arrayOrEmpty(snapshot[@"adjustments"]) arrayByAddingObject:entry];
}
static NSString *postAdjustment(NSDictionary *snapshot,NSString *key,NSString *input,BOOL surplus,NSString *date){
    RZBalanceCheck check;
    NSString *issue=checkActualBalance(snapshot,key,input,surplus,&check);
    if(issue)return issue;
    if(!validLedgerStamp(date))return @"请核对校准时间。";
    NSString *field=check.credit?@"debtBases":@"balances";
    NSMutableDictionary *bases=[dictOrEmpty(snapshot[field]) mutableCopy];
    bases[key]=@(check.base);
    NSArray *history=historyWithAdjustment(snapshot,key,date,check);
    NSMutableDictionary *patch=[@{field:bases,@"adjustments":history} mutableCopy];
    // An imported account may otherwise disappear when its last row is removed.
    if(!dictOrEmpty(snapshot[@"wallet"])[key]){
        NSMutableDictionary *wallet=[dictOrEmpty(snapshot[@"wallet"]) mutableCopy];
        wallet[key]=accountInfo(key);patch[@"wallet"]=wallet;
    }
    return commit(patch)?nil:ReadError?:@"校准未保存，请检查本机存储空间。";
}
