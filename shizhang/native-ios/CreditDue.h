#pragma once
// A statement has an explicit calendar date. Neither a monthly day setting
// nor the card's entire outstanding balance is a new statement.
static NSArray *cardPayments(NSString *key){
    NSMutableArray *list=[NSMutableArray new];
    for(NSDictionary *r in rowsForAccount(key))
        if(EQ(r[@"to"],key)&&EQ(r[@"type"],@"还款"))[list addObject:r];
    return list;
}
static BOOL paymentOnDay(NSString *key,NSString *day){
    for(NSDictionary *r in rowsFor(day))
        if(EQ(r[@"type"],@"还款")&&EQ(r[@"to"],key))return YES;
    return NO;
}
static BOOL creditDueOn(NSString *key,NSString *day){
    if(!key.length||accountRemoved(key)||!day.length)return NO;
    NSDictionary *bill=creditStatement(key);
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
        if(EQ(text(dictOrEmpty(dictOrEmpty(wallet[key])[@"statement"])[@"due"]),day)){possible=YES;break;}
    }
    if(!possible)return [NSArray array];
    NSMutableArray *keys=[NSMutableArray new];
    for(NSString *key in accounts())if(creditDueOn(key,day))[keys addObject:key];
    return keys;
}
static BOOL shouldPresentCredit(NSString *day,NSInteger lastDay){
    return day.length==10&&civilDay(day)>0&&civilDay(day)!=lastDay&&todayCreditKeys(day).count;
}
static NSString *duePaymentProblem(NSString *key,NSString *from,NSInteger amount){
    if(!from.length||EQ(key,from)||accountRemoved(from)||creditType(accountKind(from))||![accounts() containsObject:from])
        return @"请选择可用的付款账户。";
    if(amount<=0||amount>999999999999L)return @"请填写正确的还款金额。";
    NSDictionary *bill=creditStatement(key);
    if(bill[@"amount"]&&amount>outstandingCredit(key,bill))return @"金额超过本期剩余应还，请核对本期账单。";
    if(!knownAccount(from))return @"付款账户尚未填写余额，请先在钱包中核对，或换一个账户。";
    long available=payableFunds(from);
    if(available<amount)return Hidden?@"可支付余额不足，请更换付款账户或修改金额。":
        F(@"可支付 %@，还差 %@。请更换付款账户或修改金额。",money(available),money(amount-(available>0?available:0)));
    return nil;
}
// The explicit confirmation action is the only caller that may write.
// Re-check the date, book identity, outstanding balance and protected funds
// at that moment. Concurrent changes and double taps never post a second row.
static NSString *postDuePayment(NSDictionary *expected,NSString *due,NSString *key,NSString *from,NSInteger amount,NSString *now,NSString **savedID){
    if(savedID)*savedID=nil;
    if(ReadError)return ReadError;
    if(expected!=Book||now.length!=19||!EQ(due,prefix(now,10))||!creditDueOn(key,due))
        return @"账单或日期已变化，请在钱包中重新核对。";
    NSString *problem=duePaymentProblem(key,from,amount);
    if(problem)return problem;
    NSMutableDictionary *row=newRow();
    prepareRepayment(row,key,from);
    row[@"date"]=now;row[@"amount"]=@(amount);
    row[@"accountUse"]=@(N(Book[@"revision"])+1);
    linkPayment(row,nil);
    NSDictionary *bill=creditStatement(key);
    if(bill[@"amount"]&&(!text(bill[@"id"]).length||!EQ(row[@"statementID"],bill[@"id"])))
        return @"本期账单需要重新确认，请先核对本期应还。";
    if(shortfall(nil,row))return @"可支付余额不足，请更换付款账户。";
    if(!saveRow(row,NO))return ReadError?:@"还款未保存，请稍后再试。";
    if(savedID)*savedID=row[@"id"];
    return nil;
}
