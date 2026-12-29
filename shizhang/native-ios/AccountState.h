#pragma once
// Keep the original key, opening balance and all historic movements.
// Tombstones also cover suggestions derived from imports and default cards.
static NSString *restoredTitle(NSString *key);
static BOOL setAccountRemoved(NSString *key,BOOL remove){
    if(!key.length||accountRemoved(key)==remove||![allAccountKeys() containsObject:key])return NO;
    NSMutableArray *removed=[removedAccounts() mutableCopy];
    if(remove)[removed addObject:key];else [removed removeObject:key];
    NSMutableDictionary *patch=[NSMutableDictionary new];patch[@"removedAccounts"]=removed;
    if(remove&&savingPlans().count)patch[@"savingPlans"]=pauseAccountPlans(key);
    if(remove&&EQ(Book[@"account"],key))patch[@"account"]=@"";
    // A derived account can lose its final transaction before restoration.
    if(!remove){
        NSMutableDictionary *wallet=[dictOrEmpty(Book[@"wallet"]) mutableCopy];
        NSMutableDictionary *spec=[accountInfo(key) mutableCopy];
        NSString *label=restoredTitle(key);
        if(!EQ(label,accountDisplay(key)))spec[@"label"]=label;
        wallet[key]=spec;patch[@"wallet"]=wallet;
    }
    return commit(patch);
}
static long budgetSpent(NSArray *rows){
    long total=0;
    for(NSDictionary *r in rows)total+=spending(r,YES);
    return total;
}
// Undo only the exact row transaction we just published. An intervening
// write invalidates the token. Revisions continue forwards on disk.
static BOOL undoSavedEntry(NSDictionary *before,NSDictionary *after){
    if(!before||!after||after!=Book||N(before[@"revision"])+1!=N(after[@"revision"]))return NO;
    // Removing an account never touches rows. Restore the preference, plan
    // state and membership in the same revision-guarded undo transaction.
    if(![arrayOrEmpty(before[@"removedAccounts"]) isEqual:arrayOrEmpty(after[@"removedAccounts"])])
        return commit(@{@"removedAccounts":arrayOrEmpty(before[@"removedAccounts"]),
            @"account":text(before[@"account"]),@"savingPlans":arrayOrEmpty(before[@"savingPlans"])});
    if([arrayOrEmpty(after[@"trash"]) count]==[arrayOrEmpty(before[@"trash"]) count]+1)
        return commit(@{@"rows":before[@"rows"],@"trash":arrayOrEmpty(before[@"trash"])});
    if(after[@"savingJournal"]!=before[@"savingJournal"]){
        NSMutableDictionary *patch=[@{@"savingJournal":arrayOrEmpty(before[@"savingJournal"]),
                                        @"savingPlans":arrayOrEmpty(before[@"savingPlans"])} mutableCopy];
        if(after[@"rows"]!=before[@"rows"]){
            patch[@"rows"]=before[@"rows"];patch[@"balances"]=before[@"balances"];
        }
        return commit(patch);
    }
    return commit(@{@"rows":before[@"rows"],@"balances":before[@"balances"]});
}
static long lastDayOfMonth(long year,long month){
    int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(month<1||month>12)return 0;
    return days[month]+(month==2&&year%4==0&&(year%100!=0||year%400==0));
}
static NSString *monthDate(NSString *date,long delta,long day){
    long m=N(prefix(date,4))*12+N(piece(date,5,2))-1+delta;
    long y=m/12,mo=m%12+1,last=lastDayOfMonth(y,mo);
    if(y<1||!last||day<1||day>31)return @"";
    return F(@"%04ld-%02ld-%02ld",y,mo,day>last?last:day);
}
static NSString *upcomingDueDate(NSString *date,long day){
    NSString *due=monthDate(date,0,day);
    return civilDay(due)<civilDay(date)?monthDate(date,1,day):due;
}
#import "CreditCycle.h"
static __weak NSArray *paymentRows;
static NSMutableDictionary *paymentTotals;
static NSInteger outstandingCredit(NSString *key,NSDictionary *bill){
    if(automaticCredit(bill)){
        if(!bill[@"remaining"])bill=creditStatement(key);
        return N(bill[@"remaining"]);
    }
    NSInteger value=N(bill[@"amount"]);NSString *cycle=text(bill[@"id"]);
    if(!cycle.length||!value||!key.length)return value;
    // A manual bill only accepts explicitly linked payments. Reuse the
    // posted paymentTotals while browsing cards and preflighting a repayment.
    if(!paymentTotals||paymentRows!=ROWS){paymentRows=ROWS;paymentTotals=[NSMutableDictionary new];}
    if(!paymentTotals[key]){
        NSMutableDictionary *byID=[NSMutableDictionary new];
        for(NSDictionary *r in rowsForAccount(key)){
            NSString *uid=text(r[@"statementID"]);
            if(!uid.length||!EQ(r[@"type"],@"还款")||!EQ(r[@"to"],key))continue;
            NSInteger arrived=balanceChange(r,key);
            if(arrived>0)addCount(byID,uid,arrived);
        }
        paymentTotals[key]=byID;
    }
    NSInteger paid=N(paymentTotals[key][cycle]);
    return paid<value?value-paid:0;
}
static void linkPayment(NSMutableDictionary *row,NSDictionary *previous){
    if(!EQ(row[@"type"],@"还款")){
        [row removeObjectForKey:@"statementID"];return;
    }
    NSString *key=text(row[@"to"]),*date=prefix(text(row[@"date"]),10);
    BOOL same=EQ(previous[@"type"],@"还款")&&EQ(previous[@"to"],key);
    NSDictionary *raw=key.length&&creditType(accountKind(key))?dictOrEmpty(accountInfo(key)[@"statement"]):nil;
    if(automaticRule(raw)){
        // Never consume a repayment previously assigned to a manual bill.
        if(same&&manualPaymentLink(previous)&&text(raw[@"automaticSince"]).length){
            if(EQ(previous[@"statementID"],raw[@"id"])&&[date compare:text(raw[@"since"])]<0)
                [row removeObjectForKey:@"statementID"];
            else row[@"statementID"]=previous[@"statementID"];
            return;
        }
        [row removeObjectForKey:@"statementID"];
        if(!validWalletDay(date)||[date compare:text(raw[@"automaticSince"])]<0)return;
        NSDictionary *bill=previous?buildCreditStatement(key,raw,date,previous[@"id"],rowsForAccount(key)):creditStatementOn(key,date);
        row[@"statementID"]=N(bill[@"remaining"])?bill[@"id"]:creditCycleID(bill[@"unbilledEnd"]);
        return;
    }
    if(same&&EQ(previous[@"date"],row[@"date"]))return;
    [row removeObjectForKey:@"statementID"];
    if(!text(raw[@"id"]).length||!N(raw[@"amount"])||[date compare:text(raw[@"since"])]<0)return;
    if(same&&EQ(previous[@"origin"],@"qianji")&&!text(previous[@"statementID"]).length)return;
    row[@"statementID"]=raw[@"id"];
}
static NSString *creditDueCaption(NSDictionary *bill,NSString *date){
    NSString *due=text(bill[@"due"]);if(!validWalletDay(due))return @"未设置还款日";
    long left=civilDay(due)-civilDay(date);
    if(left<0)return F(@"已过还款日 %ld 天",-left);
    if(!left)return @"今天还款";
    if(left==1)return @"明天还款";
    return left<=3?F(@"%ld 天后还款",left):F(@"%@月%@日还款",piece(due,5,2),piece(due,8,2));
}
static NSString *creditReminderDate(NSString *due,long advance){
    if(due.length!=10||!EQ(monthDate(due,0,N(piece(due,8,2))),due))return @"";
    long day=N(piece(due,8,2))-advance;
    if(day>0)return monthDate(due,0,day);
    NSString *end=monthDate(due,-1,31);
    return monthDate(end,0,N(piece(end,8,2))+day);
}
static BOOL creditReminderNeeded(NSString *key,NSDictionary *bill){
    return !accountRemoved(key)&&N(bill[@"notify"])&&text(bill[@"id"]).length&&
        text(bill[@"due"]).length==10&&outstandingCredit(key,bill)>0;
}
// Build future due dates once per refresh. Unbilled spending can close
// while the application is suspended, before another launch is possible.
static NSArray *creditReminderDates(NSString *key,NSString *date){
    NSDictionary *bill=creditStatementOn(key,date);
    if(accountRemoved(key)||!N(bill[@"notify"]))return [NSArray array];
    if(!automaticCredit(bill)){
        if(creditReminderNeeded(key,bill)&&validWalletDay(bill[@"due"])&&[bill[@"due"] compare:date]>=0)
            return @[bill[@"due"]];
        return [NSArray array];
    }
    NSMutableArray *dates=[NSMutableArray new];
    for(NSDictionary *cycle in bill[@"cycles"]){
        NSString *due=cycle[@"due"];
        if([due compare:date]<0)break;
        if(N(cycle[@"remaining"])&&![dates containsObject:due])[dates addObject:due];
    }
    if(N(bill[@"unbilled"])){
        NSString *due=creditCycleDue(bill[@"unbilledEnd"],N(bill[@"dueDay"]));
        if(validWalletDay(due)&&![dates containsObject:due])[dates addObject:due];
    }
    return dates;
}
