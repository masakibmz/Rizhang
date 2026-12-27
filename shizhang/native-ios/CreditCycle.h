#pragma once
static NSInteger reserveChange(NSDictionary *row);
// A cycle closes on the stated day (inclusive). Both monthly anchors are
// clamped independently, so a February adjustment never drifts into March.
static BOOL recurringRule(NSDictionary *bill){
    return [bill isKindOfClass:[NSDictionary class]]&&walletNumber(bill[@"automatic"],1,1)&&
        walletNumber(bill[@"day"],1,31)&&walletNumber(bill[@"dueDay"],1,31);
}
static BOOL automaticRule(NSDictionary *bill){
    if(!recurringRule(bill))return NO;
    // A previous manually confirmed total needs a deliberate cutover.
    if(bill[@"automaticSince"]||bill[@"amount"])return validWalletDay(bill[@"automaticSince"]);
    return YES;
}
static BOOL automaticCredit(NSDictionary *bill){
    if(!recurringRule(bill))return NO;
    if(bill[@"asOf"])return validWalletDay(bill[@"asOf"])&&[bill[@"cycles"] isKindOfClass:[NSArray class]]&&
        [bill[@"remaining"] isKindOfClass:[NSNumber class]];
    return automaticRule(bill);
}
static NSString *creditCycleEnd(NSString *date,NSInteger day){
    date=prefix(text(date),10);
    if(!validWalletDay(date)||day<1||day>31)return @"";
    NSString *end=monthDate(date,0,day);
    return [date compare:end]<=0?end:monthDate(date,1,day);
}
static NSString *creditCycleDue(NSString *end,NSInteger dueDay){
    end=prefix(text(end),10);
    if(!validWalletDay(end)||dueDay<1||dueDay>31)return @"";
    NSString *due=monthDate(end,0,dueDay);
    return [due compare:end]>0?due:monthDate(end,1,dueDay);
}
static NSString *creditCycleStart(NSString *end,NSInteger day){
    NSString *prior=monthDate(end,-1,day);
    NSInteger d=N(piece(prior,8,2));
    return d==lastDayOfMonth(N(prefix(prior,4)),N(piece(prior,5,2)))?monthDate(end,0,1):monthDate(prior,0,d+1);
}
// IDs are scoped to the payment's destination account. The day is only
// a durable hint; edits, imports, undo and soft deletion replay the ledger.
static NSString *creditCycleID(NSString *end){return F(@"auto:%@",end);}
static BOOL manualPaymentLink(NSDictionary *row){
    NSString *link=text(row[@"statementID"]);
    return link.length&&![link hasPrefix:@"auto:"];
}
static NSArray *creditNewestFirst(NSArray *rows){
    NSString *last=nil;
    for(NSDictionary *row in rows){
        NSString *date=row[@"date"];
        if(last&&[last compare:date]<0)return sortedRows(rows);
        last=date;
    }
    return rows;
}
static NSArray *creditReversed(NSArray *list){
    NSMutableArray *output=[NSMutableArray new];
    for(NSUInteger i=list.count;i>0;i--)[output addObject:list[i-1]];
    return output;
}

@interface RZCreditCycle:NSObject{
 @public NSString *end;
    NSInteger remaining,paid;
    NSMutableArray *rows,*payments;
    NSMutableDictionary *applied;
    NSDictionary *manual;
}
@end
@implementation RZCreditCycle @end

static RZCreditCycle *newCreditCycle(NSString *end){
    RZCreditCycle *c=[RZCreditCycle new];
    c->end=end;c->rows=[NSMutableArray new];c->payments=[NSMutableArray new];c->applied=[NSMutableDictionary new];
    return c;
}
static NSDictionary *cycleRecord(RZCreditCycle *c,NSDictionary *bill){
    NSString *start=creditCycleStart(c->end,N(bill[@"day"]));
    NSString *since=text(bill[@"automaticSince"]);
    if([since compare:start]>0&&[since compare:c->end]<=0)start=since;
    NSString *due=creditCycleDue(c->end,N(bill[@"dueDay"])),*identifier=creditCycleID(c->end);
    if(c->manual){
        start=text(c->manual[@"since"]);due=text(c->manual[@"due"]);
        identifier=F(@"auto:manual:%@",c->manual[@"id"]);
    }
    return @{@"id":identifier,@"start":start,@"end":c->end,@"manual":@(c->manual!=nil),
             @"due":due,@"amount":@(c->remaining+c->paid),
             @"remaining":@(c->remaining),@"paid":@(c->paid),@"rows":creditReversed(c->rows),
             @"payments":creditReversed(c->payments),@"applied":c->applied};
}
static NSInteger applyCredit(RZCreditCycle *c,NSInteger available,NSDictionary *payment){
    if(!c||!available||!c->remaining)return available;
    NSInteger used=c->remaining<available?c->remaining:available;
    c->remaining-=used;
    if(payment){
        c->paid+=used;
        [c->payments addObject:payment];c->applied[payment[@"id"]]=@(used);
    }
    return available-used;
}
// Only actual account movements enter a cycle. Opening balances, credit
// limits, manual balance corrections and other metadata never become rows.
// Consume each credit exactly once. A tagged refund first reduces its own
// period. Other credits settle the oldest remaining principal first.
static NSDictionary *buildCreditStatement(NSString *key,NSDictionary *bill,NSString *asOf,NSString *exclude,NSArray *history){
    NSInteger day=N(bill[@"day"]);
    NSString *since=text(bill[@"automaticSince"]),*close=monthDate(asOf,0,day);
    if([close compare:asOf]>0)close=monthDate(asOf,-1,day);
    NSString *next=monthDate(close,1,day);
    history=creditNewestFirst(history);
    NSMutableArray *periods=[NSMutableArray new];
    NSMutableDictionary *origins=[NSMutableDictionary new],*prior=[NSMutableDictionary new];
    for(NSString *uid in arrayOrEmpty(bill[@"priorDayRows"]))if(text(uid).length)prior[uid]=@YES;
    NSInteger surplus=0;
    NSUInteger first=0;
    RZCreditCycle *active=nil;
    NSString *checkedDate=nil;BOOL validDate=NO;
    // If a payment on the old manual bill is edited or deleted after
    // cutover, its principal must reappear. Never offset the same payment
    // against the automatically computed periods.
    if(N(bill[@"amount"])>0&&text(bill[@"id"]).length&&since.length&&[asOf compare:text(bill[@"since"])]>=0){
        RZCreditCycle *legacy=newCreditCycle(since);
        legacy->manual=bill;legacy->remaining=N(bill[@"amount"]);
        for(NSUInteger i=history.count;i>0;i--){
            NSDictionary *row=history[i-1];
            if(!EQ(row[@"statementID"],bill[@"id"])||!EQ(row[@"type"],@"还款")||!EQ(row[@"to"],key)||
                (exclude&&EQ(row[@"id"],exclude))||[prefix(row[@"date"],10) compare:asOf]>0)continue;
            NSInteger arrived=balanceChange(row,key);
            if(arrived>0)applyCredit(legacy,arrived,row);
        }
        [periods addObject:legacy];
    }
    for(NSUInteger i=history.count;i>0;i--)@autoreleasepool{
        NSDictionary *row=history[i-1];
        if(exclude&&EQ(row[@"id"],exclude))continue;
        NSString *date=prefix(row[@"date"],10);
        if([date compare:asOf]>0)break;
        if([date compare:since]<0||reserveChange(row))continue;
        // Reclassifying an ordinary account must not convert earlier
        // movements on the same day into credit purchases. Imported copies
        // can retain the old identity in localID.
        if(prior.count&&EQ(date,since)&&(prior[row[@"id"]]||prior[text(row[@"localID"])]))continue;
        if(!EQ(date,checkedDate)){
            checkedDate=date;validDate=validWalletDay(date);
        }
        if(!validDate)continue;
        BOOL repayment=EQ(row[@"type"],@"还款")&&EQ(row[@"to"],key);
        if(repayment&&since.length&&manualPaymentLink(row))continue;
        NSInteger movement=balanceChange(row,key);
        if(!movement)continue;
        if(!active||[date compare:active->end]>0){
            active=newCreditCycle(creditCycleEnd(date,day));[periods addObject:active];
        }
        if(!repayment)[active->rows addObject:row];
        if(movement<0){
            NSInteger charge=-movement,advance=surplus<charge?surplus:charge;
            surplus-=advance;active->remaining+=charge-advance;
            if(EQ(row[@"type"],@"支出")){
                origins[row[@"id"]]=active;
                if(text(row[@"localID"]).length)origins[row[@"localID"]]=active;
            }
            continue;
        }
        if(EQ(row[@"type"],@"退款")&&text(row[@"ref"]).length)
            movement=applyCredit(origins[row[@"ref"]],movement,nil);
        while(movement&&first<periods.count){
            RZCreditCycle *c=periods[first];
            movement=applyCredit(c,movement,repayment?row:nil);
            // A later charge can still enter the open period.
            if(c->remaining||c==active)break;
            first++;
        }
        surplus+=movement;
    }
    RZCreditCycle *open=nil,*current=nil;
    NSMutableArray *closed=[NSMutableArray new];
    for(RZCreditCycle *c in periods){
        if(c->manual){[closed addObject:cycleRecord(c,bill)];continue;}
        if([c->end compare:close]>0){open=c;continue;}
        if(EQ(c->end,close))current=c;
        if(c->rows.count||c->payments.count||c==current)[closed addObject:cycleRecord(c,bill)];
    }
    if(!current){
        current=newCreditCycle(close);
        if([since compare:close]<=0)[closed addObject:cycleRecord(current,bill)];
    }
    if(!open)open=newCreditCycle(next);
    NSDictionary *currentBill=EQ(closed.lastObject[@"id"],creditCycleID(close))?closed.lastObject:cycleRecord(current,bill);
    NSInteger total=0,overdue=0,todayDue=0;
    NSDictionary *oldest=nil;
    for(NSDictionary *period in closed){
        NSInteger rest=N(period[@"remaining"]);if(!rest)continue;
        if(!oldest)oldest=period;
        total+=rest;
        NSInteger order=[period[@"due"] compare:asOf];
        if(order<0&&[period[@"due"] length])overdue+=rest;
        if(!order)todayDue+=rest;
    }
    NSDictionary *due=oldest?:currentBill;
    return @{@"automatic":@YES,@"day":bill[@"day"],@"dueDay":bill[@"dueDay"],@"notify":@(N(bill[@"notify"])!=0),
             @"start":currentBill[@"start"],@"end":close,@"currentDue":currentBill[@"due"],
             @"id":due[@"id"],@"due":due[@"due"],@"amount":@(total+current->paid),@"paid":@(current->paid),
             @"remaining":@(total),@"carry":@(total-current->remaining),@"overdue":@(overdue),
             @"dueToday":@(todayDue),@"unbilled":@(open->remaining),@"surplus":@(surplus),
             @"rows":currentBill[@"rows"],@"payments":currentBill[@"payments"],@"applied":currentBill[@"applied"],
             @"unbilledRows":creditReversed(open->rows),@"unbilledEnd":next,
             @"cycles":creditReversed(closed),@"asOf":asOf};
}
// Cache lifetime follows rows, rule and local day, not unrelated preferences.
// Only main-thread callers own this cache. Background builders are pure.
static __weak NSArray *creditRowsSource;
static NSMutableDictionary *creditCache,*creditRules;
static void resetCreditCache(void){
    if(!creditCache||creditRowsSource!=ROWS){
        creditRowsSource=ROWS;creditCache=[NSMutableDictionary new];creditRules=[NSMutableDictionary new];
    }
}
static NSDictionary *cachedCredit(NSString *key,NSDictionary *rule,NSString *date){
    resetCreditCache();
    NSDictionary *cached=creditCache[key];
    return EQ(cached[@"asOf"],date)&&[creditRules[key] isEqual:rule]?cached:nil;
}
static void storeCredit(NSString *key,NSDictionary *rule,NSDictionary *computed){
    resetCreditCache();
    creditRules[key]=[rule copy];creditCache[key]=computed;
}
static NSDictionary *creditStatementOn(NSString *key,NSString *date){
    if(!key.length||!creditType(accountKind(key)))return nil;
    NSDictionary *raw=dictOrEmpty(accountInfo(key)[@"statement"]);
    if(!automaticRule(raw))return raw;
    if(!validWalletDay(date))return nil;
    NSDictionary *result=cachedCredit(key,raw,date);
    if(!result){
        result=buildCreditStatement(key,raw,date,nil,rowsForAccount(key));
        storeCredit(key,raw,result);
    }
    return result;
}
static NSDictionary *creditStatement(NSString *key){return creditStatementOn(key,today());}
