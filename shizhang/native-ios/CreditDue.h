#pragma once
// A payment can span several periods. History still contains its original
// transaction just once, with fee, coupon, import identity and photo links.
static __weak NSArray *cardPaymentRows;
static NSMutableDictionary *cardPaymentCache;
static NSArray *cardPayments(NSString *key){
    if(!key.length)return [NSArray array];
    if(!cardPaymentCache||cardPaymentRows!=ROWS){cardPaymentRows=ROWS;cardPaymentCache=[NSMutableDictionary new];}
    if(!cardPaymentCache[key]){
        NSMutableArray *list=[NSMutableArray new];
        for(NSDictionary *r in rowsForAccount(key))
            if(EQ(r[@"to"],key)&&EQ(r[@"type"],@"还款"))[list addObject:r];
        cardPaymentCache[key]=creditNewestFirst(list);
    }
    return cardPaymentCache[key];
}
static NSDictionary *creditPromptBill(NSString *key,NSString *date){
    NSDictionary *bill=creditStatementOn(key,date);
    if(!automaticCredit(bill))return bill;
    // A short month can close a new statement on the previous due date.
    // Never default the prompt to money that is not due yet.
    NSMutableDictionary *result=[bill mutableCopy];
    result[@"remaining"]=@(N(bill[@"overdue"])+N(bill[@"dueToday"]));
    return result;
}
static BOOL paymentOnDay(NSString *key,NSString *day){
    for(NSDictionary *r in rowsFor(day))
        if(EQ(r[@"type"],@"还款")&&EQ(r[@"to"],key))return YES;
    return NO;
}
static BOOL creditDueOn(NSString *key,NSString *day){
    if(!key.length||accountRemoved(key)||!day.length)return NO;
    NSDictionary *bill=creditStatementOn(key,day);
    if(automaticCredit(bill))return N(bill[@"dueToday"])>0;
    if(!EQ(text(bill[@"due"]),day))return NO;
    if(bill[@"amount"])return outstandingCredit(key,bill)>0;
    // A date alone is a reminder. A payment already recorded that day
    // needs no duplicate prompt, but does not prove full settlement.
    return !paymentOnDay(key,day);
}
static NSArray *todayCreditKeys(NSString *day){
    // Most launches have no bills due. Do not build any transaction
    // indexes in that case.
    BOOL possible=NO;
    NSDictionary *wallet=dictOrEmpty(Book[@"wallet"]);
    for(NSString *key in wallet){
        NSDictionary *raw=dictOrEmpty(dictOrEmpty(wallet[key])[@"statement"]);
        if(EQ(text(raw[@"due"]),day)||(automaticRule(raw)&&EQ(monthDate(day,0,N(raw[@"dueDay"])),day))){
            possible=YES;break;
        }
    }
    if(!possible)return [NSArray array];
    NSMutableArray *keys=[NSMutableArray new];
    for(NSString *key in accounts())if(creditDueOn(key,day))[keys addObject:key];
    return keys;
}
static BOOL shouldPresentCredit(NSString *day,NSInteger lastDay){
    return day.length==10&&civilDay(day)>0&&civilDay(day)!=lastDay&&todayCreditKeys(day).count;
}
static NSString *duePaymentProblemOn(NSString *key,NSString *from,NSInteger amount,NSString *day){
    if(!from.length||EQ(key,from)||accountRemoved(from)||creditType(accountKind(from))||![accounts() containsObject:from])
        return @"请选择可用的付款账户。";
    if(amount<=0||amount>999999999999L)return @"请填写正确的还款金额。";
    NSDictionary *bill=creditPromptBill(key,day);
    if(bill[@"amount"]&&amount>outstandingCredit(key,bill))return @"金额超过本期剩余应还，请核对本期账单。";
    if(!knownAccount(from))return @"付款账户尚未填写余额，请先在钱包中核对，或换一个账户。";
    long available=payableFunds(from);
    if(available<amount)return Hidden?@"可支付余额不足，请更换付款账户或修改金额。":
        F(@"可支付 %@，还差 %@。请更换付款账户或修改金额。",money(available),money(amount-(available>0?available:0)));
    return nil;
}
static NSString *duePaymentProblem(NSString *key,NSString *from,NSInteger amount){
    return duePaymentProblemOn(key,from,amount,today());
}
// The explicit confirmation action is the only caller that may write.
// Re-check the date, book identity, outstanding balance and protected funds
// at that moment. Concurrent changes and double taps never post a second row.
static NSString *postDuePayment(NSDictionary *expected,NSString *due,NSString *key,NSString *from,NSInteger amount,NSString *now,NSString **savedID){
    if(savedID)*savedID=nil;
    if(ReadError)return ReadError;
    if(expected!=Book||!validLedgerStamp(now)||!EQ(due,prefix(now,10))||!creditDueOn(key,due))
        return @"账单或日期已变化，请在钱包中重新核对。";
    NSString *problem=duePaymentProblemOn(key,from,amount,due);
    if(problem)return problem;
    NSMutableDictionary *row=newRow();
    prepareRepayment(row,key,from);
    row[@"date"]=now;row[@"amount"]=@(amount);
    row[@"accountUse"]=@(N(Book[@"revision"])+1);
    linkPayment(row,nil);
    NSDictionary *bill=creditPromptBill(key,due);
    if(bill[@"amount"]&&(!text(bill[@"id"]).length||!EQ(row[@"statementID"],bill[@"id"])))
        return @"本期账单需要重新确认，请先核对本期应还。";
    if(shortfall(nil,row))return @"可支付余额不足，请更换付款账户。";
    if(!saveRow(row,NO))return ReadError?:@"还款未保存，请稍后再试。";
    if(savedID)*savedID=row[@"id"];
    return nil;
}
