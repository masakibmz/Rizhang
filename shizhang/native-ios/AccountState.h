#pragma once
// Keep the original key, opening balance and all historic movements.
// Tombstones also cover suggestions derived from imports and default cards.
static BOOL setAccountRemoved(NSString *key,BOOL remove){
    if(!key.length||accountRemoved(key)==remove||![allAccountKeys() containsObject:key])return NO;
    NSMutableArray *removed=[removedAccounts() mutableCopy];
    if(remove)[removed addObject:key];else [removed removeObject:key];
    NSMutableDictionary *patch=[NSMutableDictionary new];patch[@"removedAccounts"]=removed;
    if(remove&&savingPlans().count)patch[@"savingPlans"]=pauseAccountPlans(key);
    if(remove&&EQ(Book[@"account"],key))patch[@"account"]=@"";
    // A derived account can lose its final transaction before restoration.
    if(!remove&&!dictOrEmpty(Book[@"wallet"])[key]){
        NSMutableDictionary *wallet=[dictOrEmpty(Book[@"wallet"]) mutableCopy];
        wallet[key]=accountInfo(key);patch[@"wallet"]=wallet;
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
    if(after[@"savingJournal"]!=before[@"savingJournal"]){
        return commit(@{@"savingJournal":arrayOrEmpty(before[@"savingJournal"]),@"savingPlans":arrayOrEmpty(before[@"savingPlans"])});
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
static NSDictionary *creditStatement(NSString *key){
    if(!key.length||!creditType(accountKind(key)))return nil;
    return dictOrEmpty(accountInfo(key)[@"statement"]);
}
static long outstandingCredit(NSString *key,NSDictionary *bill){
    long value=N(bill[@"amount"]);NSString *cycle=text(bill[@"id"]);
    if(!cycle.length||!value)return value;
    for(NSDictionary *r in rowsForAccount(key))if(EQ(r[@"type"],@"还款")&&EQ(r[@"to"],key)&&EQ(r[@"statementID"],cycle)){
        value-=balanceChange(r,key);
        if(value<=0)return 0;
    }
    return value;
}
static void linkPayment(NSMutableDictionary *row,NSDictionary *previous){
    if(!EQ(row[@"type"],@"还款")){
        [row removeObjectForKey:@"statementID"];return;
    }
    NSString *key=row[@"to"];
    if(EQ(previous[@"type"],@"还款")&&EQ(previous[@"to"],key))return;
    [row removeObjectForKey:@"statementID"];
    NSDictionary *bill=creditStatement(key);
    if(!text(bill[@"id"]).length||!N(bill[@"amount"]))return;
    if([prefix(row[@"date"],10) compare:text(bill[@"since"])]<0)return;
    row[@"statementID"]=bill[@"id"];
}
static NSString *creditDueCaption(NSDictionary *bill,NSString *date){
    NSString *due=text(bill[@"due"]);if(!due.length)return @"未设置还款日";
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
